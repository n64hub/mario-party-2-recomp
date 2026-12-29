**Fixed:**

- **Quicksand Cache's "Finish" keeps its volume** ([mario-party-trinity-recomp#785](https://github.com/n64hub/mario-party-trinity-recomp/issues/785)): as the minigame ends the game fades out the sound of the running sand. That fade often missed it, and now and then faded the "Finish" call instead, which was then barely heard. Now the sand fades and the call plays in full, as on the console. Other long sounds that the game fades or stops could go wrong the same way. Reported by elcanadiano.
