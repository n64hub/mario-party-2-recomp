# Minigames

Every minigame in this recomp, by overlay: how it fills a window wider than 4:3, how far it has been played, and its
issues.

- **Widescreen**, with Aspect Ratio Expand, as played in a 32:9 window from a plan `tools/wide_plan.mjs` prints. Work
  that changes what a minigame draws at the sides plays it that way again and corrects its row in the same commit.
  `tools/ci/check_repo.py` holds each cell to one of these, and *narrower*, *zoomed to* and *4:3* to
  `patches/widescreen.c`'s `short_scenes`, `zoomed_scenes` and `overlays_4x3`, whose comments give each one's reason
  in full. N is a window's width over its height: 16:9 is 1.78, 21:9 is 2.33 and 32:9 is 3.56.
  - *fills*: the picture reaches the sides of a 32:9 window, its 3D by showing more of the stage, never stretched, with
    a backdrop as wide as the screen stretched with it, or held at its 4:3 size with blocks of its own crowd carried
    on past it.
  - *fills to N: what ends*: in a window wider than N:1, what is named ends before the window's sides, in all of the
    minigame or a part of it, and black or the stage's clear color shows past it. Nothing in the recomp holds it there.
  - *narrower: N*: the stage's 3D ends short, so it is drawn out to an aspect of N:1, with black past it.
  - *zoomed to N: what is cut*: a 2D picture the size of the screen, which the 3D stands on, is zoomed with the 3D
    about the screen's middle (or a line below it, where what must show is low) until both reach the window's sides,
    the top and bottom cut, up to an aspect of N:1 with
    black past it, a window narrower than N:1 cutting less; N is as far as the players, the scores and what they play
    on still show. Where the picture's sides are a pattern (a brick wall), the pattern goes on past N to the window's
    sides instead of black, and the cell says so. At 2D Backgrounds' Original it is drawn at 4:3.
  - *4:3: why*: drawn at 4:3 with black at the sides, for the reason given, mostly a 2D picture the size of the screen,
    which a stretch would distort and the 3D stands on.
  - *not seen: why*: nobody has looked at it in a wide window.
- **Played**: *played*, someone played it in the recomp, to check a fix; *auto*, only the page's shader recording,
  where computer players play it to its end and nobody looks at the picture; *none*, neither. The work that first
  plays a minigame moves it up.
- **Issues**: this repo's issues that name it, open and closed. A reporter may name it otherwise.

| Minigame | Widescreen | Played | Issues |
|---|---|---|---|
| Bowser Slots (0x01) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Bowser+Slots%22) |
| Roll Out the Barrels (0x02) | narrower: 2.1 | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Roll+Out+the+Barrels%22) |
| Coffin Congestion (0x03) | zoomed to 2.0: the lamps' tops, the lower coffins' feet | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Coffin+Congestion%22) |
| Hammer Slammer (0x04) | zoomed to 1.55: space above the tower's light, below its seesaw | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Hammer+Slammer%22) |
| Give Me a Brake! (0x05) | zoomed to 1.45: desert past the ring of carts | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Give+Me+a+Brake%21%22) |
| Mallet-Go-Round (0x06) | zoomed to 1.7: ruins above the blocks, below the mallet | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Mallet-Go-Round%22) |
| Grab Bag (0x07) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Grab+Bag%22) |
| Lava Tile Isle (0x08) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Lava+Tile+Isle%22) |
| Bumper Balloon Cars (0x09) | zoomed to 1.6: the stands, the fence's foot | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Bumper+Balloon+Cars%22) |
| Rakin' 'em In (0x0A) | zoomed to 1.6: trees above, the stumps' feet | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Rakin%27+%27em+In%22) |
| Day at the Races (0x0B) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Day+at+the+Races%22) |
| Hot Rope Jump (0x0C) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Hot+Rope+Jump%22) |
| Hot Bob-omb (0x0D) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Hot+Bob-omb%22) |
| Bowl Over (0x0E) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Bowl+Over%22) |
| Rainbow Run (0x0F) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Rainbow+Run%22) |
| Crane Game (0x10) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Crane+Game%22) |
| Move to the Music (0x11) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Move+to+the+Music%22) |
| Bob-omb Barrage (0x12) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Bob-omb+Barrage%22) |
| Look Away (0x13) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Look+Away%22) |
| Shock, Drop or Roll (0x14) | narrower: 2.35 | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Shock%2C+Drop+or+Roll%22) |
| Lights Out (0x15) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Lights+Out%22) |
| Filet Relay (0x16) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Filet+Relay%22) |
| Archer-ival (0x17) | zoomed to 1.5: treetops, the archer's feet | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Archer-ival%22) |
| Toad Bandstand (0x18) | zoomed to 2.0: the flowers' petals, the grass at the foot | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Toad+Bandstand%22) |
| Bobsled Run (0x19) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Bobsled+Run%22) |
| Handcar Havoc (0x1A) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Handcar+Havoc%22) |
| Balloon Burst (0x1B) | zoomed to 1.78: the top of the sky (zoomed about line 180, so the gauges stay in view) | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Balloon+Burst%22) |
| Sky Pilots (0x1C) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Sky+Pilots%22) |
| Speed Hockey (0x1D) | zoomed to 1.55: the walls above the lights and below the rink; past it the brick walls go on to the window's sides | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Speed+Hockey%22) |
| Cake Factory (0x1E) | narrower: 1.95 | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Cake+Factory%22) |
| Dungeon Dash (0x1F) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Dungeon+Dash%22) |
| Magnet Carta (0x20) | zoomed to 1.7: the room's arch, the coins at the foot | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Magnet+Carta%22) |
| Face Lift (0x21) | fills | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Face+Lift%22) |
| Shell Shocked (0x22) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Shell+Shocked%22) |
| Crazy Cutters (0x23) | narrower: 2.66 | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Crazy+Cutters%22) |
| Toad in the Box (0x24) | zoomed to 1.5: the curtain's top, the stage floor's front; past it the curtains and drape go on mirrored to the window's sides, and the floor's checker square by square | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Toad+in+the+Box%22) |
| Mecha-Marathon (0x25) | narrower: 2.05 | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Mecha-Marathon%22) |
| Roll Call (0x26) | fills | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Roll+Call%22) |
| Abandon Ship (0x27) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Abandon+Ship%22) |
| Platform Peril (0x28) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Platform+Peril%22) |
| Totem Pole Pound (0x29) | narrower: 1.8 | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Totem+Pole+Pound%22) |
| Bumper Balls (0x2A) | fills | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Bumper+Balls%22) |
| Bombs Away (0x2B) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Bombs+Away%22) |
| Tipsy Tourney (0x2C) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Tipsy+Tourney%22) |
| Honeycomb Havoc (0x2D) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Honeycomb+Havoc%22) |
| Hexagon Heat (0x2E) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Hexagon+Heat%22) |
| Skateboard Scamper (0x2F) | narrower: 1.8 | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Skateboard+Scamper%22) |
| Slot Car Derby (0x30) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Slot+Car+Derby%22) |
| Shy Guy Says (0x31) | narrower: 2.0 | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Shy+Guy+Says%22) |
| Sneak 'n' Snore (0x32) | narrower: 1.45 | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Sneak+%27n%27+Snore%22) |
| Driver's Ed (0x33) | fills | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Driver%27s+Ed%22) |
| Looney Lumberjacks (0x35) | zoomed to 2.0: sky, the water at the foot | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Looney+Lumberjacks%22) |
| Dizzy Dancing (0x36) | zoomed to 1.8: the box's lid, its front | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Dizzy+Dancing%22) |
| Tile Driver (0x37) | fills | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Tile+Driver%22) |
| Quicksand Cache (0x38) | zoomed to 1.6: the rocks above and below the sand; past it the cave's rock wall goes on up to the window's sides; the four coin counters at the window's corners | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Quicksand+Cache%22) |
| Bowser's Big Blast (0x39) | zoomed to 1.55: the room's top, the floor's front | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Bowser%27s+Big+Blast%22) |
| Torpedo Targets (0x3A) | narrower: 1.8 | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Torpedo+Targets%22) |
| Destruction Duet (0x3B) | narrower: 1.5 | auto | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Destruction+Duet%22) |
| Deep Sea Salvage (0x3C) | zoomed to 1.6: sky, the sea floor's front (3D 2% wider) | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Deep+Sea+Salvage%22) |
| Western Land duel (0x3F) | zoomed to 1.78: the sky, the sand at the front | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Western+Land%22) |
| Pirate Land duel (0x42) | zoomed to 1.78: the sky, the pier's front | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Pirate+Land%22) |
| Horror Land duel (0x44) | zoomed to 1.78: the curtains at the top (about its bottom line) | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Horror+Land%22) |
| Space Land duel (0x46) | zoomed to 1.78: the floor's front (about line 30), the bombs' fuses kept | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Space+Land%22) |
| Mystery Land duel (0x48) | zoomed to 1.78: the dirt at the front (about line 60), the mushrooms' tops kept; its 3D, cut inside the screen, to the window's edges | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Mystery+Land%22) |
| Bowser Land duel (0x4A) | zoomed to 1.78: the dark above the doors (about line 180), the duelists' feet kept | played | [search](https://github.com/n64hub/mario-party-2-recomp/issues?q=is%3Aissue+%22Bowser+Land%22) |

Not minigames: Chance Time (0x34) is a board event. The duels' issues are searched by their board's name.
