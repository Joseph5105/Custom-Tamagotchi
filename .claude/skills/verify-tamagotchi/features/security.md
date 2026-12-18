# Security check (every change)

The Stick is a gift that lives on someone else's Wi-Fi, talks to a public broker, and from M12 installs code from the internet. Every PR that touches `src/`, `include/`, `lib/`, `data/`, `.github/`, or a broker or Pages setting passes this check before it is called done. Owners answer it in the PR's evidence comment, and verifiers re-check it on their own. Milestone 11 fixed what the 2026-12-17 scan found. This page keeps it fixed.

## 1. Run the gate

```bash
python3 tools/security-check.py --secrets
```

- It prints PASS, FAIL, or SKIP per check, and exits 1 on any FAIL. CI runs the same script without `--secrets` (the `security` job in `ci.yml`).
- `--secrets` reads `.claude/online.env` from the main checkout and looks for the broker host, its first label, and every `*_PASS` and `*_ID` value of 6 characters or more. It searches every tracked file and the whole git history, and prints counts only. Add a `STICK_ID=` line to that file if you want the Stick's id checked too.
- The static checks:
  - every workflow action is pinned to a 40-hex SHA;
  - every workflow sets `permissions:`;
  - no CORS header appears in `src/`, `include/`, or `data/`;
  - no `setInsecure()` anywhere;
  - the page has its CSP meta, no inline script, and no inline `on*=` handler;
  - no new `strcpy`, `strcat`, `sprintf`, `vsprintf`, or `gets` (three old same-size `strcpy` calls are listed in the script);
  - no tracked private key, `.pem`, NVS dump, or `online.env`.
- The script was proved on 2026-12-17. It passed 8/8 on `main` (0c266ff). Six planted violations each made the matching check fail: an unpinned action, a `strcat`, a CORS header, an inline script, a private key, and a real password in a tracked file.

## 2. Answer the questions

Write one line per question in the evidence comment: the answer, and the test or log that shows it. "Not touched" is a fine answer when it is true.

1. **New input.** What new bytes reach the Stick: HTTP, MQTT, a download, NVS, serial? Name the code that checks each one's length and format before it is used, and the native test that sends it a malformed, oversized, and truncated copy under ASan. Plant one bug in that check and show the test catches it.
2. **Who can trigger it.** Which logins or networks can cause the new behavior: the Stick's AP, the home Wi-Fi, `phone`, `her`, `stick`, anyone on the internet? Does anything that changes the Stick's setup, installs code, or wipes the pet need a press on the Stick (as 11b's setup does) or a signature (as M12's updates do)?
3. **Broker topics.** Does the change publish or subscribe to a new topic? If so, update the rules table in ARCHITECTURE.md §15, add a `rule-*` check to `online_check.py`, and tell the user the console row to add.
4. **Secrets.** Does any new log line, `[state]` field, page, screenshot, or error message show a password, the broker host, or the Stick's id? The test build may print the AP password (drive.py masks it). Nothing else may.
5. **Freeze and memory.** Can a slow, huge, or endless input hold the loop longer than 400 ms, or push `heap_min` below the floor? Give the measured `loop_ms` and `heap_min` from the device run.
6. **The pet.** Can a bad input, a failed download, or a full flash kill, reset, or age the pet? Show the save surviving it.
7. **Way back.** If this goes wrong on her Stick, how does it recover without a USB cable? For M12 that is rollback. Otherwise, say what she would have to do.

## 3. Verifiers

The independent verifier runs step 1 itself and re-answers questions 1, 2, and 4 from the code, not from the owner's comment. A FAIL from the gate, or a question answered without evidence, makes the verdict FAIL.
