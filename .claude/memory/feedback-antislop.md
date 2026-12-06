---
name: feedback-antislop
description: Load antislop, antislop-copywriting and antislop-code (mode DURING) in every session and after each compaction, before writing code, comments or docs
metadata:
  type: feedback
---

Before writing code, comments or docs, load the `antislop`, `antislop-copywriting` and `antislop-code` skills, mode DURING (saved in `%APPDATA%\antislop\settings.json` since 2026-12-06). Load them again after a compaction: the copies loaded before it are cut off. Never use em dashes or en dashes anywhere.

**Why:** the owner does not want text or code that reads as machine-written; he asked for it again on 2026-12-06 ("immer", as in the ReSettlered II project) and named the code comments explicitly.

**How to apply:** comments explain the non-obvious reason in one line, two at most; no restating, no banners, no paragraphs around a one-line fact. Check output for U+2013 and U+2014 before finishing.
