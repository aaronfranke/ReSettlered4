---
name: feedback-window-tests
description: window tests must not disturb the owner at the PC: second monitor, no focus, no SendInput while they play
metadata:
  type: feedback
---

Test windows go on the second monitor without taking the focus:
`--display 2` and `SDL_WINDOW_ACTIVATE_WHEN_SHOWN=0` in the environment,
input only through `--click`/`--drag`. SendInput tests (real pointer) only
when the owner says the PC is free.

**Why:** the owner was playing a game on the main monitor while a test
window popped up and SendInput moved their pointer ("sorry ich zock grad...
mach auf dem 2. monitor das window", 2026-12-06).

**How to apply:** default to headless runs; for anything needing a real
window (Vulkan, window size, presentation), use the second monitor setup
above. Ask before any test that moves the real pointer or clicks.
