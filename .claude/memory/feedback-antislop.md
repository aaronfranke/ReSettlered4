---
name: feedback-antislop
description: Load antislop, antislop-copywriting and antislop-code (mode DURING) in every session and after each compaction, before writing code, comments or docs
metadata:
  type: feedback
---

Before writing code, comments or docs, load the `antislop`, `antislop-copywriting` and `antislop-code` skills, mode DURING (saved in `%APPDATA%\antislop\settings.json` since 2026-12-06). Load them again after a compaction: the copies loaded before it are cut off. Never use em dashes or en dashes anywhere.

**Why:** the owner does not want text or code that reads as machine-written; they asked for it again on 2026-12-06 (always, as in ReSettlered II) and named the code comments explicitly. Loading is not enough: run the antislop check on every draft before showing or committing it (copywriting checklist, links resolve, claims match the code), as the owner asked on 2026-12-08.

**How to apply:** comments explain the non-obvious reason in one line, two at most; no restating, no banners, no paragraphs around a one-line fact. Check output for U+2013 and U+2014 before finishing.
