
# CLAUDE.md — standing rules for this repo
 
Read `PLAN.md` before doing anything. It is the source of truth.
 
## Scope
- Work on **one phase at a time**, only the one named in the prompt. Don't start the next phase.
- Don't edit `PLAN.md`, apart from typo fixes. If the plan is wrong or unclear, do the sensible thing, then note it under "Deviations from PLAN.md" in `report.md`.
 
## Git
- **Never** run `git commit`, `git push`, `git checkout -b`, `git branch`, `git merge`, `git tag` or `git stash`. Biruk does all git operations himself.
- Read-only git is fine: `git status`, `git diff`, `git log`.
- Assume Biruk has already created and checked out the branch named in the prompt. If `git status` shows a different branch, say so in `report.md`.
- Propose the commit structure in `report.md` under "Proposed commits": which files go in each commit, and a message for each in the form `phase N: <what>`.
 
## Environment
- Biruk works in **WSL2 (Ubuntu) + VS Code + the PlatformIO extension**, and does everything from the **PlatformIO sidebar** and VS Code's Source Control panel.
- You may use the terminal for your own builds. But **every instruction for Biruk** (report.md "How to check it", README.md, hw_exp.md) must be written as sidebar steps, e.g. "PlatformIO sidebar → servo_center → General → Upload and Monitor". No `pio` commands in instructions for him.
- Terminal commands appear only in README.md's one-time setup section (usbipd, serial permissions).
 
## Reference code
- `legacy/` holds the original MicroPython (robot + remote). It's **reference only**: don't modify it, don't commit it, and don't remove it from `.gitignore`.
- When porting a function, read the legacy version first and name it in the file header ("replaces: legacy/robot_py/esp_xxx.py").
 
## Reporting
- At the end of every task, update `report.md` using the format in PLAN.md section 12, with the newest entry on top.
- Entries are **SHORT** and have only these parts:
  1. What changed (a few bullets)
  2. Wiring changes (yes/no; if yes, "see hw_exp.md")
  3. What Biruk does: press the upload arrow, then what the robot should do. Mention the serial monitor (plug icon) only if it's actually needed.
  4. Proposed commits
  5. Questions (only if blocking)
- Biruk only uses the **upload arrow** and, optionally, the **serial monitor**. Don't ask him to run tools, tests, or other envs unless there is no other way.
- If any pin, channel, power or wiring detail changes, update `hw_exp.md` in the same commit.
 
## Code rules
- These are summarized here; the full rules are in PLAN.md section 5.
- `lib/` is pure logic: no Arduino, FreeRTOS or hardware headers.
- **No unit tests.** Don't add test files or golden data. The hands-on check in PLAN.md section 11 is the test. Prefer adding a useful serial debug command.
- Put units in names (`_deg`, `_mm`, `_us`, `_ms`). Use `float` only. No heap allocation after setup. No busy loops: every task loop yields.
- Every file needs a header comment, and every public function a doc comment.
- Mark deliberate legacy behavior changes with `// CHANGE vs legacy:`.
 
## Before reporting done
- Every env touched by the phase builds.
- `report.md` says, in a few short sidebar steps, how Biruk checks it on the robot.
- Keep report.md entries short. No long explanations.
 
## Safety
- Code must never send a servo pulse outside 500–2500 µs.
- Code must never drive servos before `softStart()` has run.
- Don't change the trims in `calibration.h` unless the prompt says so.