# Design decisions

The code started as a copy of the [Touhou 2 port](https://github.com/Aischii/touhou2-psp-remastered), Build 19.
From there both projects go their own way: a fix in common code has to be copied by hand.

| Topic | Decision |
| --- | --- |
| Gameplay screen | Playfield of 640x336 at 75%: 480x252, full width, no black borders. A 20-pixel bar on top |
| Top bar | Patterned cloth in Touhou 1's colours. One line: score, lives, bombs, time, stage |
| Not in the bar | Hi-score and difficulty are on the pause screen. The card combo appears next to the cards |
| Boss health | A thin line directly under the bar, the same for every boss. No ring |
| Full pictures | Title, endings, game over: 75%, full width. 640x400 becomes 480x300, so 28 lines are trimmed. The position is chosen for each picture so that no face or logo is cut |
| Controls | D-pad or stick moves, Circle shoots, Cross swings (with a direction: slides), Triangle bombs, Start pauses. The original's combo moves stay |
| Easier rules | Hit areas about two thirds of the original. A bomb within 8 frames after a hit cancels the death |
| Hit areas in numbers | Pellets: 11x16 pixels of the original's 17x24, in a slide 11x11 of 17x16. Missiles: 21x26 of 31x39. Lasers: 14x16 of 20x23. Mima's pillars: 31 wide of 47. Kikuri's tear ripples: 11/33/55 wide of 17/49/81. Konngara's snakes: 15x15 standing of 23x23, 15x9 sliding of 23x13. YuugenMagan's lines: 20 wide of 30; downward eye lasers: 10 wide of 16 (east eye quirk 26 of 40). Elis's safety circle: 128px radius on both sides, matching the drawn circle, instead of the original's 128 left / 104 right. Sariel's birds: 10x26 of 15x39; detonating snowflake: 63 wide of 95; swaying leaves: 15x15 of 23x23. Not changed: the orb, and SinGyoku's slam |
| Not made easier | The orb is as deadly as in the original. There is no slow movement |
| Menus | Touhou 2 port's style with Touhou 1's art and colours |
| Resume | The game saves when a stage begins, and the title menu gets a Resume line. Loading uses the save up |
| XMB | Reimu's cover art and the black brush logo from SteamGridDB on plain white. The first 46 seconds of the title theme play and repeat. The moving icon glides over Reimu and the orb, a small orb bounces over the logo, and red and white paper charms fall. Music and moving icon together stay under 500 KB |
| Order | Stages 1 to 5 with SinGyoku, then Jigoku (Mima, Kikuri, Konngara), then Makai (YuugenMagan, Elis, Sariel) |

Two details came up while drawing:

- Cards turn smoothly instead of through the original's three pictures, which have black boxes around the card.
- After a continue, Resume keeps the continued run, so quitting does not take the continue back.

## The same as in the Touhou 2 port

- The rules run at the original's 56.4 fps and are shown at 60 fps ([ADR 2](adr/0002-run-at-original-speed.md), [ADR 4](adr/0004-one-modern-version.md)).
- Fix bugs, keep quirks. Patterns and scoring stay as they were.
- Effects stay behind bullets and never hide them. Flicker becomes one soft flash.
- Pause and result screens are centered text on the darkened game, without boxes, lines or bars behind text.
- Buttons are shown as pictures. Circle confirms and Cross goes back. All sound pauses with the game.
- English only. Players bring their own game ([ADR 3](adr/0003-ship-no-game-data.md)). MIT for our own code, AI help stated openly.
- PSP-2000, 3000 and Go are the main target. Stay within a PSP-1000's memory.
- Practice mode and replays come later.

## Source of the rules

ReC98 has Touhou 1 completely in C++, in `th01/` of [its repository](https://github.com/nmlgc/ReC98) (commit
`b6ba5b0a529edbb31efdf8c0e939263804f8ee47`). Unlike Touhou 2, no assembly has to be translated. ReC98 has no stated licence: understand and rewrite, credit it.
