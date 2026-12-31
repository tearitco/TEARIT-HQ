---
name: use-gemma
description: Use before spending Claude tokens on a small job (sorting lines, a one-line summary, picking which job a sentence means, a first draft) - ask gemma on the Mac, judge the answer, and add repeated jobs to jobs.pdl so no model is needed next time. JB 2026-12-31.
---
# Order, cheapest first
1. **No model:** `~/.local/share/house-listener/jobs.pdl` row (`JOB | id | words | what | command`). Did a job twice? Add a row. Read-only commands only.
2. **gemma:** `~/.local/share/house-listener/gemma "question"` (stdin is appended). `gemma3:1b` default; `qwen2.5-coder:7b` for code, `llama3:latest` for harder.
3. **Free workers:** skill cline-free-worker (OZ: "job: ...").
4. **Claude:** judgement, shared code, anything gemma got wrong.
# Harness it
Give a closed choice (ids, yes/no) and reject anything else; verify facts and code by a command or a test. gemma3:1b has answered 2+2 = three. It never sets a number, deletes, publishes or approves.
# Swarm
The Mac is one slow machine: one request at a time. Loop over items, one small prompt each.
