# Source Directory (C++17 + SFML 2.6)

When writing or editing game code in this directory, follow these standards.

## Engine / Library

- SFML 2.6 (graphics, window, system, audio). Headers in `include/`, sources in `src/`.
- Logical render space is **1200x800**; `GameManager::capNhatViewManHinh()` letterboxes it
  to the window. Lay out UI in that space, never in raw window pixels.
- Shared panel/button drawing lives in `FantasyUI` (`include/FantasyUI.h`). Reuse it
  instead of hand-drawing new rectangles, so every screen keeps one visual style.
- Font selection goes through `AssetManager` (Be Vietnam Pro for Vietnamese text,
  Nôm Na Tống for Hán characters). Never hardcode font paths.

## Coding Standards

- Keep the existing Vietnamese naming style (`veBanCo`, `xuLyClick...`).
- Layout numbers belong in one place per screen (constants at the top of the
  draw function or in the header), not scattered magic numbers.
- Every hit-test rectangle must be the same rectangle that is drawn.

## Verification

For UI changes, verify with screenshots at 1200x800 (windowed) and 1920x1080
(fullscreen) before marking work complete.
