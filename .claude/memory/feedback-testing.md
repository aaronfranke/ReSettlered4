---
name: feedback-testing
description: keep own testing short; the owner tests features on his machines and reports back
metadata:
  type: feedback
---

Build, and check a new feature once (one run, one screenshot) so nothing is plainly broken; then hand it over. The owner tests the rest on his machines and reports back.

**Why:** he stopped a long test series (the launcher updater, 2026-12-07): "teste nicht so viel jetzt, lass mich das machen ich reporte dir".

**How to apply:** no long matrices of headless runs unless a change is risky (memory writes, surfaces) or he asks; say plainly what was tested and what is left for him. Related: [[feedback-window-tests]].
