**Fixed:**

- **High refresh rates** (Desktop, Input Lag at Reduced, its default): at 120 Hz the game now shows every frame the display can take between the game's own. Each frame's drawing time was added to the wait for the next one, so at 4K and 120 Hz it showed 116-118 frames a second instead of 120, and fewer still on a busy graphics card. Input lag at 120 Hz is lower too, about 3 ms from a game frame to the screen where it was 5 ([#96](https://github.com/n64hub/mario-party-2-recomp/issues/96)).
