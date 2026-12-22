**Fixed:**

- **No wrong patch of map on a board for a frame**: a part of a board's background that had just come into view could be drawn for one frame with whatever piece of the map its place held before, if it was not unpacked yet when the frame was drawn. Each part is now unpacked before it is drawn.
