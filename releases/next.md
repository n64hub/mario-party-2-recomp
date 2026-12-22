**Fixed:**

- **No wrongly zoomed frame as Bowl Over's camera cuts**: when the view cut from the pins to the bowler, one frame in between was drawn at the wrong zoom, the bowler smaller than in either view. The new view is now drawn as it is from its first frame, there and at any other cut that changes the zoom.
- **Wario no longer flickers as he walks between spaces** ([#312](https://github.com/n64hub/mario-party-trinity-recomp/issues/312), thanks to clintosfan for the report and clips): his legs swing far enough in some frames of each stride that the frames drawn between the game's own left him standing still, and then he jumped to the next step. His walk is now smooth all the way through.
