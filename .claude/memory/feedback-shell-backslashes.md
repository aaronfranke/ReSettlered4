---
name: feedback-shell-backslashes
description: On Windows the Bash tool eats backslashes in heredocs and inline Python; write C or text containing backslashes with Edit/Write
metadata:
  type: feedback
---

Text passed through the Bash tool (heredocs, `python - <<'EOF'`, sed) loses backslashes: `'\\'` became `'\'`, `"C:\\Settlers4"` became `"C:\Settlers4"`, `\n` in C strings broke, and scripted edits failed their match. This broke several builds and edits.

**Why:** Git Bash on Windows rewrites the command text before it runs, even inside quoted heredocs.
**How to apply:** use the Edit or Write tool for any content with backslashes (C strings, Windows paths, regexes); keep shell scripts for edits without them, and grep the result for a lone `'\'` after any scripted edit.
