#!/usr/bin/env python3
"""
Sweep runner v1 for network browser compatibility yardstick.

Drives the running browser via desktop request/state files, records per-site
observable signals, and emits schema-aligned results + summary.

Designed for deliberate, reproducible baseline runs (small curated lists).
No interactive/login flows. Network-dependent.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path


def iso_now() -> str:
    return datetime.now(timezone.utc).replace(microsecond=0).isoformat()


def read_text(path: Path) -> str:
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except Exception:
        return ""


def sha256_text(s: str) -> str:
    return hashlib.sha256(s.encode("utf-8", errors="replace")).hexdigest()


def safe_mkdir(p: Path) -> None:
    p.mkdir(parents=True, exist_ok=True)


def detect_house_root(arg: str | None) -> Path:
    if arg:
        return Path(arg).resolve()
    # script lives in .../44.xyz.01.00/&.hq-apps/network/tests/compat/
    return Path(__file__).resolve().parents[4]


def desktop_paths(house: Path) -> dict[str, Path]:
    d = house / "#.desktop"
    return {
        "desktop": d,
        "request": d / "network_browser_request.txt",
        "status": d / "network_browser_status.state.txt",
        "page": d / "network_browser_page.state.txt",
        "ui": d / "network-browser-hq_ui.txt",
        "console": d / "network_browser_console.txt",
    }


def parse_page_state(text: str) -> dict[str, object]:
    out: dict[str, object] = {"url": None, "title": None, "content_lines": 0}
    for line in text.splitlines():
        if line.startswith("URL|") and out["url"] is None:
            out["url"] = line.split("|", 1)[1]
        elif line.startswith("TITLE|") and out["title"] is None:
            out["title"] = line.split("|", 1)[1]
    # rough content signal: count projected content-ish rows (exclude empty)
    out["content_lines"] = sum(1 for l in text.splitlines() if l.strip())
    return out


def urls_match(requested: str | None, observed: str | None) -> bool:
    if not requested or not observed:
        return False
    if requested == observed:
        return True
    rr = requested.rstrip("/")
    oo = observed.rstrip("/")
    if rr == oo:
        return True
    # allow simple trailing-slash / scheme-normalized comparisons
    if requested.endswith("/") and oo == requested[:-1]:
        return True
    if observed.endswith("/") and rr == observed[:-1]:
        return True
    return False


def parse_ui_status(text: str) -> str | None:
    for line in text.splitlines():
        if line.startswith("status="):
            return line.split("=", 1)[1]
    return None


def console_delta(before: str, after: str) -> str:
    if after.startswith(before):
        return after[len(before):]
    # fallback if rotated/truncated unexpectedly
    return after


_ERR_PATTERNS = [
    re.compile(r"\bTypeError\b"),
    re.compile(r"\bReferenceError\b"),
    re.compile(r"\bSyntaxError\b"),
    re.compile(r"\bRangeError\b"),
    re.compile(r"^ERROR\|", re.M),
    re.compile(r"\bUncaught\b"),
]


def summarize_console(delta: str, sample_limit: int = 5, sample_chars: int = 240) -> tuple[int, list[str]]:
    lines = [l for l in delta.splitlines() if l.strip()]
    err_lines = []
    for l in lines:
        if any(p.search(l) for p in _ERR_PATTERNS):
            if "Error parsing client-env" in l:
                continue
            err_lines.append(l)
    samples = [l[:sample_chars] for l in err_lines[:sample_limit]]
    return len(err_lines), samples


def wait_for_load(
    paths: dict[str, Path],
    target_url: str | None,
    prev_url: str | None,
    timeout_s: float,
    poll_s: float = 0.5,
) -> tuple[bool, float, bool]:
    """Wait for navigation to settle.

    Returns (ok, waited_ms, saw_progress) where ok means ready state observed for
    the target URL (or a URL different from prev_url when target matching is
    ambiguous). saw_progress is true if loading/fetch activity or a URL change
    away from prev_url was observed.
    """
    start = time.time()
    saw_progress = False
    while time.time() - start < timeout_s:
        st = read_text(paths["status"]).strip()
        ui_status = (parse_ui_status(read_text(paths["ui"])) or "").strip()
        page = parse_page_state(read_text(paths["page"]))
        page_url = page.get("url") if isinstance(page.get("url"), str) else None
        combined = f"{st}\n{ui_status}".lower()

        if "loading" in combined or "fetch" in combined or "script" in combined:
            saw_progress = True
        if prev_url and page_url and page_url != prev_url:
            saw_progress = True
        if target_url and page_url and urls_match(target_url, page_url):
            saw_progress = True

        ready = (st == "ready") or ("status: ready" in combined)
        target_match = urls_match(target_url, page_url) if target_url else (page_url != prev_url if prev_url else bool(page_url))
        if ready and target_match:
            return True, (time.time() - start) * 1000.0, saw_progress

        # terminal non-ready states: only accept once we've seen navigation progress
        # for this request, to avoid misclassifying stale previous-page errors.
        if ("error" in combined or "stopped" in combined) and saw_progress and target_match:
            return False, (time.time() - start) * 1000.0, saw_progress
        time.sleep(poll_s)
    return False, (time.time() - start) * 1000.0, saw_progress


def git_head(repo_root: Path) -> str | None:
    try:
        out = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=str(repo_root), stderr=subprocess.DEVNULL, text=True)
        return out.strip() or None
    except Exception:
        return None


def git_branch(repo_root: Path) -> str | None:
    try:
        out = subprocess.check_output(["git", "rev-parse", "--abbrev-ref", "HEAD"], cwd=str(repo_root), stderr=subprocess.DEVNULL, text=True)
        return out.strip() or None
    except Exception:
        return None


def browser_pid(house: Path) -> str | None:
    script = house / "&.hq-apps/network/tests/browser_pid.sh"
    if not script.exists():
        return None
    try:
        out = subprocess.check_output(["bash", str(script), "--house", str(house)], cwd=str(house), stderr=subprocess.DEVNULL, text=True)
        pid = out.strip().splitlines()[-1].strip() if out.strip() else ""
        return pid or None
    except Exception:
        return None


def write_artifacts(site_dir: Path, paths: dict[str, Path]) -> dict[str, str]:
    artifacts: dict[str, str] = {}
    for key, name in [("page", "page.state.txt"), ("ui", "network-browser-hq_ui.txt"), ("status", "network_browser_status.state.txt"), ("console", "network_browser_console.txt")]:
        src = paths[key]
        txt = read_text(src)
        dst = site_dir / name
        try:
            dst.write_text(txt, encoding="utf-8", errors="replace")
            artifacts[f"{key}_path"] = str(dst)
            artifacts[f"{key}_hash"] = sha256_text(txt)
        except Exception:
            pass
    return artifacts


def main() -> int:
    ap = argparse.ArgumentParser(description="Network browser compat sweep v1")
    ap.add_argument("--site-list", default=str(Path(__file__).with_name("sites_v1.json")))
    ap.add_argument("--house", help="House root (default: inferred from script location)")
    ap.add_argument("--output-dir", default="/tmp/opencode/nb-compat")
    ap.add_argument("--timeout", type=float, default=45.0, help="Per-site load timeout seconds")
    ap.add_argument("--settle", type=float, default=2.0, help="Seconds to wait after ready before capture")
    ap.add_argument("--limit", type=int, default=0, help="Limit number of sites (0 = all)")
    ap.add_argument("--ids", help="Comma-separated site ids to run (smoke runs)")
    ap.add_argument("--label", default="", help="Optional run label")
    ap.add_argument("--stop-before-go", action="store_true", help="Send stop: before each go: request (useful for stuck sessions)")
    args = ap.parse_args()

    house = detect_house_root(args.house)
    paths = desktop_paths(house)
    site_list_path = Path(args.site_list).resolve()
    if not site_list_path.exists():
        print(f"ERROR: site list not found: {site_list_path}", file=sys.stderr)
        return 2
    site_list = json.loads(site_list_path.read_text(encoding="utf-8"))
    sites = site_list.get("sites", [])
    if args.ids:
        want = {s.strip() for s in args.ids.split(",") if s.strip()}
        sites = [s for s in sites if s.get("id") in want]
    if args.limit and args.limit > 0:
        sites = sites[: args.limit]

    # infer repo root for git metadata
    repo_root = house.parents[1] if len(house.parents) >= 2 else house
    run_id = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    out_root = Path(args.output_dir).resolve() / f"sweep_v1_{run_id}"
    safe_mkdir(out_root)

    # preflight
    if not paths["request"].parent.exists():
        print(f"ERROR: desktop dir missing: {paths['request'].parent}", file=sys.stderr)
        return 2
    pid = browser_pid(house)
    if not pid:
        print("WARN: browser_pid.sh did not find a live renderer for this house; sweep may fail/timeout", file=sys.stderr)

    run = {
        "schema_version": 1,
        "suite": site_list.get("name", "sites_v1"),
        "site_list_file": str(site_list_path),
        "site_list_version": site_list.get("version"),
        "started_at": iso_now(),
        "finished_at": None,
        "git_head": git_head(repo_root),
        "git_branch": git_branch(repo_root),
        "house": str(house),
        "browser_pid": pid,
        "runner": str(Path(__file__).name),
        "label": args.label or None,
        "timeout_s": args.timeout,
        "settle_s": args.settle,
        "stop_before_go": bool(args.stop_before_go),
        "notes": [],
    }

    results = []
    for idx, site in enumerate(sites, 1):
        sid = site.get("id") or f"site_{idx}"
        url = site.get("url")
        name = site.get("name", sid)
        category = site.get("category")
        site_dir = out_root / f"{idx:02d}_{sid}"
        safe_mkdir(site_dir)
        print(f"[{idx}/{len(sites)}] {sid} {url}")
        entry = {
            "id": sid,
            "name": name,
            "url": url,
            "category": category,
            "status": "error",
            "error_kind": None,
            "final_url": None,
            "page_status": None,
            "title": None,
            "duration_ms": 0,
            "wait_ms": None,
            "content_count": None,
            "console_error_count": None,
            "console_error_samples": [],
            "notes": [],
            "artifacts": {},
        }
        t0 = time.time()
        try:
            prev_page = parse_page_state(read_text(paths["page"]))
            prev_url = prev_page.get("url") if isinstance(prev_page.get("url"), str) else None
            console_before = read_text(paths["console"])
            # send navigation request (stop first can help recover from stuck loads)
            if args.stop_before_go:
                paths["request"].write_text("stop:\n", encoding="utf-8")
                time.sleep(0.4)
            paths["request"].write_text(f"go:{url}\n", encoding="utf-8")
            # grace period for request pickup/state transition
            time.sleep(0.5)
            ok, wait_ms, saw_progress = wait_for_load(paths, url, prev_url, args.timeout)
            entry["wait_ms"] = round(wait_ms, 1)
            if not saw_progress:
                entry["notes"].append("no navigation progress observed")
            if args.settle > 0:
                time.sleep(args.settle)
            page_text = read_text(paths["page"])
            ui_text = read_text(paths["ui"])
            status_text = read_text(paths["status"]).strip()
            console_after = read_text(paths["console"])
            parsed = parse_page_state(page_text)
            ui_status = parse_ui_status(ui_text)
            cdelta = console_delta(console_before, console_after)
            cerr_count, cerr_samples = summarize_console(cdelta)
            final_url = parsed.get("url") if isinstance(parsed.get("url"), str) else None
            entry["page_status"] = status_text or ui_status
            entry["final_url"] = final_url
            entry["title"] = parsed.get("title")
            entry["content_count"] = parsed.get("content_lines")
            entry["console_error_count"] = cerr_count
            entry["console_error_samples"] = cerr_samples
            entry["artifacts"] = write_artifacts(site_dir, paths)

            ready = (status_text == "ready") or bool(ui_status and "ready" in ui_status.lower())
            target_match = urls_match(url, final_url)
            if ok and ready and target_match:
                entry["status"] = "loaded"
            elif ok and ready and not target_match:
                # navigated/ready but final URL differs (redirect or mismatch)
                entry["status"] = "loaded"
                entry["notes"].append("final URL differs from requested URL")
            elif "timeout" in f"{status_text} {ui_status}".lower() or (not ok and wait_ms >= args.timeout * 1000 * 0.95):
                entry["status"] = "timeout"
                entry["error_kind"] = "load_timeout"
            else:
                if "error" in f"{status_text} {ui_status}".lower():
                    entry["error_kind"] = "navigation_error"
                entry["status"] = "error"
            # heuristic note: bot/challenge hints
            blob = (page_text + "\n" + ui_text).lower()
            if any(k in blob for k in ["captcha", "verify you are human", "cloudflare", "access denied", "unusual traffic", "robot"]):
                entry["notes"].append("possible bot-gate/challenge text observed")
            if entry["content_count"] is not None and entry["content_count"] < 5:
                entry["notes"].append("low content signal")
        except Exception as e:
            entry["status"] = "error"
            entry["error_kind"] = "runner_exception"
            entry["notes"].append(f"exception: {e}")
        entry["duration_ms"] = round((time.time() - t0) * 1000.0, 1)
        # write per-site result snapshot
        try:
            (site_dir / "result.json").write_text(json.dumps(entry, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        except Exception:
            pass
        results.append(entry)

    run["finished_at"] = iso_now()
    summary = {
        "total": len(results),
        "loaded": sum(1 for r in results if r["status"] == "loaded"),
        "timeout": sum(1 for r in results if r["status"] == "timeout"),
        "error": sum(1 for r in results if r["status"] == "error"),
        "skipped": sum(1 for r in results if r["status"] == "skipped"),
        "with_console_errors": sum(1 for r in results if (r.get("console_error_count") or 0) > 0),
        "duration_ms_total": round(sum(r.get("duration_ms") or 0 for r in results), 1),
        "limitations": "Measures observable load/status/content/console signals only; not full correctness, interactivity, or visual fidelity. Results are network- and environment-dependent.",
    }

    out = {"run": run, "summary": summary, "results": results}
    (out_root / "results.json").write_text(json.dumps(out, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    # markdown summary
    lines = []
    lines.append(f"# Sweep v1 results — {run_id}\n")
    lines.append(f"- Suite: `{run['suite']}` (v{run.get('site_list_version')})")
    lines.append(f"- HEAD: `{run.get('git_head')}` ({run.get('git_branch')})")
    lines.append(f"- House: `{run.get('house')}`")
    lines.append(f"- Browser PID: `{run.get('browser_pid')}`")
    lines.append(f"- Started: {run.get('started_at')}  Finished: {run.get('finished_at')}")
    lines.append(f"- Sites: {summary['total']}  Loaded: {summary['loaded']}  Timeout: {summary['timeout']}  Error: {summary['error']}  Skipped: {summary['skipped']}")
    lines.append(f"- Sites with console error samples: {summary['with_console_errors']}")
    lines.append(f"- Total duration: {summary['duration_ms_total']} ms\n")
    lines.append("| # | id | status | duration_ms | content | console_err | final_url/title | notes |")
    lines.append("|---|---|---|---:|---:|---:|---|---|")
    for i, r in enumerate(results, 1):
        ft = (r.get("title") or r.get("final_url") or "")
        ft = ft.replace("|", "/").replace("\n", " ")[:80]
        notes = "; ".join(r.get("notes") or []).replace("|", "/")[:80]
        lines.append(f"| {i} | {r.get('id')} | {r.get('status')} | {int(r.get('duration_ms') or 0)} | {r.get('content_count') or 0} | {r.get('console_error_count') or 0} | {ft} | {notes} |")
    lines.append("")
    lines.append(f"_Limitations: {summary['limitations']}_\n")
    (out_root / "summary.md").write_text("\n".join(lines), encoding="utf-8")

    print(f"\nWrote: {out_root / 'results.json'}")
    print(f"Wrote: {out_root / 'summary.md'}")
    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
