# Errors

Record deterministic errors, root causes, and fixes here.

## 2026-11-22 — Saved settings did not apply until relaunch

- **Cause:** Pebble SDK `persist_write_int` returns the bytes written on success. An equality check against `S_SUCCESS` rejected the successful write.
- **Fix:** Compare the return value to `sizeof(int32_t)` before updating the in-memory setting.

## 2026-11-23 — Solar mode exited on older SDK targets

The first solar implementation exceeded the original Pebble link budget and exited during solar rendering on older firmware. The shipping implementation sizes the original Pebble bitmap to its display, uses SDK trigonometry lookup, and draws the two-pixel dot without corner rounding. Production emulator captures passed on seven targets.
