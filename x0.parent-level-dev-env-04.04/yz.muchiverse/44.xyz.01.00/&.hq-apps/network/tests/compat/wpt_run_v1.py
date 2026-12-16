#!/usr/bin/env python3
"""
WPT seed runner v1 for network browser compatibility yardstick.

Serves a local WPT root over HTTP, runs curated seed tests via the live
browser relay/state files, captures observable evidence, and emits
machine-readable pass/fail/timeout/skip/unknown results.

Detection is heuristic (console/page-state signals), so "unknown" means no
clear harness result signal was observed. This is a signal harness, not a
full WPT runner.
"""

from __future__ import annotations

import argparse
import functools
import hashlib
import http.server
import json
import re
import socket
import socketserver
import subprocess
import sys
import threading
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
    out["content_lines"] = sum(1 for l in text.splitlines() if l.strip())
    return out


def parse_ui_status(text: str) -> str | None:
    for line in text.splitlines():
        if line.startswith("status="):
            return line.split("=", 1)[1]
    return None


def urls_match(requested: str | None, observed: str | None) -> bool:
    if not requested or not observed:
        return False
    if requested == observed:
        return True
    return requested.rstrip("/") == observed.rstrip("/")


def console_delta(before: str, after: str) -> str:
    if after.startswith(before):
        return after[len(before):]
    return after


def wait_for_load(paths: dict[str, Path], target_url: str | None, prev_url: str | None, timeout_s: float, poll_s: float = 0.5):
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
        if ("error" in combined or "stopped" in combined) and saw_progress and target_match:
            return False, (time.time() - start) * 1000.0, saw_progress
        time.sleep(poll_s)
    return False, (time.time() - start) * 1000.0, saw_progress


def git_head(cwd: Path) -> str | None:
    try:
        out = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=str(cwd), stderr=subprocess.DEVNULL, text=True)
        return out.strip() or None
    except Exception:
        return None


def git_branch(cwd: Path) -> str | None:
    try:
        out = subprocess.check_output(["git", "rev-parse", "--abbrev-ref", "HEAD"], cwd=str(cwd), stderr=subprocess.DEVNULL, text=True)
        return out.strip() or None
    except Exception:
        return None


def detect_repo_root(start: Path) -> Path:
    try:
        out = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], cwd=str(start), stderr=subprocess.DEVNULL, text=True)
        p = out.strip()
        if p:
            return Path(p).resolve()
    except Exception:
        pass
    # fallback: walk up looking for .git or wpt-import
    cur = start.resolve()
    for _ in range(10):
        if (cur / ".git").exists() or (cur / "wpt-import").exists():
            return cur
        if cur.parent == cur:
            break
        cur = cur.parent
    return start.resolve()


def pick_port() -> int:
    s = socket.socket()
    s.bind(("127.0.0.1", 0))
    port = s.getsockname()[1]
    s.close()
    return port


def start_wpt_server(wpt_root: Path, port: int):
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(wpt_root))
    class QuietTCPServer(socketserver.TCPServer):
        allow_reuse_address = True
    httpd = QuietTCPServer(("127.0.0.1", port), handler)
    t = threading.Thread(target=httpd.serve_forever, daemon=True)
    t.start()
    return httpd


_FAIL_RE = re.compile(r"\b(?:FAIL|Fail|fail)\b|^ERROR\|", re.M)
_PASS_RE = re.compile(r"\b(?:PASS|Pass|pass)\b")
_TIMEOUT_RE = re.compile(r"\b(?:TIMEOUT|Timeout|timeout)\b")
_NOTRUN_RE = re.compile(r"\b(?:NOTRUN|Notrun|notrun)\b")
_ERR_RE = re.compile(
    r"\bUncaught\b|\bTypeError\b|\bReferenceError\b|\bSyntaxError\b|\bRangeError\b|"
    r"Harness status:\s*(?:Error|Timeout)|assert(?:_equals|_true|_false|_throws|ion)?\b.*(?:expected|but got)"
)
_HARNESS_OK_RE = re.compile(r"Harness status:\s*OK")


def infer_result(loaded_ok: bool, timed_out: bool, console_text: str, page_text: str):
    blob = console_text + "\n" + page_text
    fails = len(_FAIL_RE.findall(blob))
    passes = len(_PASS_RE.findall(blob))
    timeouts = len(_TIMEOUT_RE.findall(blob))
    notruns = len(_NOTRUN_RE.findall(blob))
    errs = len(_ERR_RE.findall(blob))
    harness_ok = bool(_HARNESS_OK_RE.search(blob))
    # ignore benign parse noise if present
    benign_err = blob.count("Error parsing client-env")
    if errs >= benign_err:
        errs -= benign_err
    signal = {
        "pass_tokens": passes,
        "fail_tokens": fails,
        "timeout_tokens": timeouts,
        "notrun_tokens": notruns,
        "error_tokens": errs,
        "harness_ok": harness_ok,
    }
    # extract a few interesting lines
    samples = []
    for line in (console_text + "\n" + page_text).splitlines():
        if re.search(r"\bPASS\b|\bPass\b|\bFAIL\b|\bFail\b|\bTIMEOUT\b|\bTimeout\b|\bNOTRUN\b|Harness status|Uncaught|TypeError|ReferenceError|SyntaxError|assert|TEST DONE|Found \d+ tests", line):
            if "Error parsing client-env" in line:
                continue
            samples.append(line[:240])
        if len(samples) >= 10:
            break
    if timed_out and not loaded_ok:
        return "timeout", "load_timeout", signal, samples
    if not loaded_ok:
        return "error", "navigation_error", signal, samples
    if errs > 0 or fails > 0 or timeouts > 0:
        kind = "test_failure"
        if errs > 0 and fails == 0 and timeouts == 0:
            kind = "runtime_error"
        if timeouts > 0 and fails == 0 and errs == 0:
            kind = "test_timeout"
        return "fail", kind, signal, samples
    if (passes > 0 or harness_ok) and fails == 0 and errs == 0 and timeouts == 0:
        return "pass", None, signal, samples
    return "unknown", "no_clear_signal", signal, samples


def fetch_dom_log_signal(paths: dict[str, Path], wait_s: float = 2.5) -> str:
    """Best-effort: ask the browser for WPT harness #log summary via eval.
    Returns extracted text (may include WPTLOG summary) or empty string."""
    try:
        req = paths["request"]
        con = paths["console"]
        before = read_text(con)
        expr = (
            "eval:(function(){"
            "var l=document.getElementById('log');"
            "if(!l)return 'WPTLOG no-log';"
            "var t=l.textContent||'';"
            "var m=t.match(/Found\\s+(\\d+)\\s+tests[\\s\\S]*?(\\d+)\\s+Pass[\\s\\S]*?(\\d+)\\s+Fail/);"
            "if(m)return 'WPTLOG Found '+m[1]+' tests '+m[2]+' Pass '+m[3]+' Fail';"
            "var p=(t.match(/\\bPass\\b/g)||[]).length;"
            "var f=(t.match(/\\bFail\\b/g)||[]).length;"
            "if(p||f)return 'WPTLOG Pass '+p+' Fail '+f;"
            "return t.slice(0,300).replace(/\\s+/g,' ');"
            "})()\n"
        )
        req.write_text(expr, encoding="utf-8")
        time.sleep(wait_s)
        after = read_text(con)
        delta = console_delta(before, after)
        # Extract eval result lines (=> ...)
        out = []
        for line in delta.splitlines():
            if line.startswith("=>"):
                out.append(line[2:])
            elif "WPTLOG" in line:
                out.append(line)
        return "\n".join(out).strip()
    except Exception:
        return ""


def write_artifacts(test_dir: Path, paths: dict[str, Path], extra: dict | None = None) -> dict[str, str]:
    artifacts: dict[str, str] = {}
    for key, name in [("page", "page.state.txt"), ("ui", "network-browser-hq_ui.txt"), ("status", "network_browser_status.state.txt"), ("console", "network_browser_console.txt")]:
        src = paths[key]
        txt = read_text(src)
        dst = test_dir / name
        try:
            dst.write_text(txt, encoding="utf-8", errors="replace")
            artifacts[f"{key}_path"] = str(dst)
            artifacts[f"{key}_hash"] = sha256_text(txt)
        except Exception:
            pass
    if extra:
        try:
            (test_dir / "meta.json").write_text(json.dumps(extra, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
            artifacts["meta_path"] = str(test_dir / "meta.json")
        except Exception:
            pass
    return artifacts


def main() -> int:
    ap = argparse.ArgumentParser(description="Network browser WPT seed runner v1")
    ap.add_argument("--manifest", default=str(Path(__file__).with_name("wpt_seed_v1.json")))
    ap.add_argument("--wpt-root", help="Path to WPT root (default: repo wpt-import/wpt)")
    ap.add_argument("--house", help="House root (default: inferred from script location)")
    ap.add_argument("--output-dir", default="/tmp/opencode/nb-compat")
    ap.add_argument("--timeout", type=float, default=30.0, help="Per-test load timeout seconds")
    ap.add_argument("--settle", type=float, default=2.0, help="Seconds to wait after ready before capture")
    ap.add_argument("--limit", type=int, default=0, help="Limit number of runnable tests (0 = all)")
    ap.add_argument("--ids", help="Comma-separated test ids to run")
    ap.add_argument("--label", default="", help="Optional run label")
    ap.add_argument("--port", type=int, default=0, help="Local server port (0 = auto)")
    args = ap.parse_args()

    house = detect_house_root(args.house)
    paths = desktop_paths(house)
    manifest_path = Path(args.manifest).resolve()
    if not manifest_path.exists():
        print(f"ERROR: manifest not found: {manifest_path}", file=sys.stderr)
        return 2
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))

    # infer repo root and default wpt root
    repo_root = detect_repo_root(house)
    wpt_root = Path(args.wpt_root).resolve() if args.wpt_root else (repo_root / "wpt-import" / "wpt")
    if not wpt_root.exists():
        # common local fallback (seen as untracked exploratory assets)
        fallback = repo_root / "x0.parent-level-dev-env-04.04" / "wpt-import" / "wpt"
        if fallback.exists():
            wpt_root = fallback
    if not wpt_root.exists():
        print(f"ERROR: WPT root not found: {wpt_root}", file=sys.stderr)
        print("Hint: wpt-import/wpt is expected as an untracked local test source (pass --wpt-root to override).", file=sys.stderr)
        return 2

    tests = manifest.get("tests", [])
    if args.ids:
        want = {s.strip() for s in args.ids.split(",") if s.strip()}
        tests = [t for t in tests if t.get("id") in want]

    run_id = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    out_root = Path(args.output_dir).resolve() / f"wpt_seed_v1_{run_id}"
    safe_mkdir(out_root)

    if not paths["request"].parent.exists():
        print(f"ERROR: desktop dir missing: {paths['request'].parent}", file=sys.stderr)
        return 2

    port = args.port or pick_port()
    httpd = start_wpt_server(wpt_root, port)
    time.sleep(0.3)

    run = {
        "schema_version": 1,
        "suite": manifest.get("name", "wpt_seed_v1"),
        "manifest_file": str(manifest_path),
        "manifest_version": manifest.get("version"),
        "started_at": iso_now(),
        "finished_at": None,
        "git_head": git_head(repo_root),
        "git_branch": git_branch(repo_root),
        "house": str(house),
        "wpt_root": str(wpt_root),
        "server_base": f"http://127.0.0.1:{port}",
        "runner": str(Path(__file__).name),
        "label": args.label or None,
        "timeout_s": args.timeout,
        "settle_s": args.settle,
        "notes": ["Heuristic pass/fail detection from console/page-state signals; not a full WPT runner."],
    }

    results = []
    runnable = 0
    try:
        for idx, test in enumerate(tests, 1):
            tid = test.get("id") or f"test_{idx}"
            rel = test.get("path") or ""
            area = test.get("area")
            skip = bool(test.get("skip"))
            test_dir = out_root / f"{idx:02d}_{tid}"
            safe_mkdir(test_dir)
            url = f"http://127.0.0.1:{port}/{rel.lstrip('/')}"
            print(f"[{idx}/{len(tests)}] {tid} {rel}")
            entry = {
                "id": tid,
                "path": rel,
                "url": url,
                "area": area,
                "status": "error",
                "error_kind": None,
                "duration_ms": 0,
                "wait_ms": None,
                "final_url": None,
                "page_status": None,
                "title": None,
                "content_count": None,
                "console_error_samples": [],
                "notes": [],
                "artifacts": {},
                "detection": {},
            }
            t0 = time.time()
            if skip:
                entry["status"] = "skip"
                entry["notes"].append(test.get("skip_reason") or "skipped by manifest")
                entry["duration_ms"] = round((time.time() - t0) * 1000.0, 1)
                try:
                    (test_dir / "result.json").write_text(json.dumps(entry, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
                except Exception:
                    pass
                results.append(entry)
                continue
            if args.limit and args.limit > 0 and runnable >= args.limit:
                entry["status"] = "skip"
                entry["notes"].append("skipped due to --limit")
                entry["duration_ms"] = round((time.time() - t0) * 1000.0, 1)
                try:
                    (test_dir / "result.json").write_text(json.dumps(entry, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
                except Exception:
                    pass
                results.append(entry)
                continue
            runnable += 1
            try:
                prev_page = parse_page_state(read_text(paths["page"]))
                prev_url = prev_page.get("url") if isinstance(prev_page.get("url"), str) else None
                console_before = read_text(paths["console"])
                paths["request"].write_text(f"go:{url}\n", encoding="utf-8")
                time.sleep(0.5)
                ok, wait_ms, saw_progress = wait_for_load(paths, url, prev_url, args.timeout)
                entry["wait_ms"] = round(wait_ms, 1)
                if args.settle > 0:
                    time.sleep(args.settle)
                page_text = read_text(paths["page"])
                ui_text = read_text(paths["ui"])
                status_text = read_text(paths["status"]).strip()
                console_after = read_text(paths["console"])
                parsed = parse_page_state(page_text)
                ui_status = parse_ui_status(ui_text)
                cdelta = console_delta(console_before, console_after)
                final_url = parsed.get("url") if isinstance(parsed.get("url"), str) else None
                entry["final_url"] = final_url
                entry["title"] = parsed.get("title")
                entry["page_status"] = status_text or ui_status
                entry["content_count"] = parsed.get("content_lines")

                ready = (status_text == "ready") or bool(ui_status and "ready" in ui_status.lower())
                target_match = urls_match(url, final_url)
                loaded_ok = ok and ready and target_match
                timed_out = (not loaded_ok) and (not ok and wait_ms >= args.timeout * 1000 * 0.95)
                status, ekind, signal, samples = infer_result(loaded_ok, timed_out, cdelta, page_text)
                dom_log = ""
                if status == "unknown" and loaded_ok:
                    dom_log = fetch_dom_log_signal(paths)
                    if dom_log:
                        status, ekind, signal, samples = infer_result(loaded_ok, timed_out, cdelta + "\n" + dom_log, page_text)
                        entry["notes"].append("dom_log_signal")
                entry["status"] = status
                entry["error_kind"] = ekind
                entry["detection"] = {"signal": signal, "samples": samples}
                if dom_log:
                    entry["detection"]["dom_log"] = dom_log[:1000]
                entry["console_error_samples"] = samples[:5]
                if not saw_progress:
                    entry["notes"].append("no navigation progress observed")
                if loaded_ok and not target_match:
                    entry["notes"].append("final URL differs from requested URL")
                entry["artifacts"] = write_artifacts(test_dir, paths, {"test": test, "console_delta_chars": len(cdelta)})
            except Exception as e:
                entry["status"] = "error"
                entry["error_kind"] = "runner_exception"
                entry["notes"].append(f"exception: {e}")
            entry["duration_ms"] = round((time.time() - t0) * 1000.0, 1)
            try:
                (test_dir / "result.json").write_text(json.dumps(entry, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
            except Exception:
                pass
            results.append(entry)
    finally:
        try:
            httpd.shutdown()
            httpd.server_close()
        except Exception:
            pass

    run["finished_at"] = iso_now()
    counts = {k: sum(1 for r in results if r.get("status") == k) for k in ["pass", "fail", "timeout", "skip", "unknown", "error"]}
    attempted = counts["pass"] + counts["fail"] + counts["timeout"] + counts["unknown"] + counts["error"]
    pass_rate = (counts["pass"] / attempted * 100.0) if attempted else 0.0
    summary = {
        "total": len(results),
        "attempted": attempted,
        "pass": counts["pass"],
        "fail": counts["fail"],
        "timeout": counts["timeout"],
        "skip": counts["skip"],
        "unknown": counts["unknown"],
        "error": counts["error"],
        "pass_rate_percent": round(pass_rate, 2),
        "duration_ms_total": round(sum(r.get("duration_ms") or 0 for r in results), 1),
        "limitations": "Heuristic detection from console/page-state signals; not a full WPT runner. Pass rate is signal over this seed subset only.",
    }

    out = {"run": run, "summary": summary, "results": results}
    (out_root / "results.json").write_text(json.dumps(out, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    lines = []
    lines.append(f"# WPT seed v1 results — {run_id}\n")
    lines.append(f"- Suite: `{run['suite']}` (v{run.get('manifest_version')})")
    lines.append(f"- HEAD: `{run.get('git_head')}` ({run.get('git_branch')})")
    lines.append(f"- WPT root: `{run.get('wpt_root')}`")
    lines.append(f"- House: `{run.get('house')}`")
    lines.append(f"- Started: {run.get('started_at')}  Finished: {run.get('finished_at')}")
    lines.append(f"- Total: {summary['total']}  Attempted: {summary['attempted']}  Pass: {summary['pass']}  Fail: {summary['fail']}  Timeout: {summary['timeout']}  Unknown: {summary['unknown']}  Error: {summary['error']}  Skip: {summary['skip']}  Pass rate: {summary['pass_rate_percent']}%")
    lines.append(f"- Total duration: {summary['duration_ms_total']} ms\n")
    lines.append("| # | id | status | duration_ms | area | signal (p/f/t/e) | notes |")
    lines.append("|---|---|---|---:|---|---|---|")
    for i, r in enumerate(results, 1):
        sig = (r.get("detection") or {}).get("signal") or {}
        sigs = f"{sig.get('pass_tokens',0)}/{sig.get('fail_tokens',0)}/{sig.get('timeout_tokens',0)}/{sig.get('error_tokens',0)}"
        notes = "; ".join(r.get("notes") or []).replace("|", "/")[:100]
        lines.append(f"| {i} | {r.get('id')} | {r.get('status')} | {int(r.get('duration_ms') or 0)} | {r.get('area') or ''} | {sigs} | {notes} |")
    lines.append("")
    lines.append(f"_Limitations: {summary['limitations']}_\n")
    (out_root / "summary.md").write_text("\n".join(lines), encoding="utf-8")

    print(f"\nWrote: {out_root / 'results.json'}")
    print(f"Wrote: {out_root / 'summary.md'}")
    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
