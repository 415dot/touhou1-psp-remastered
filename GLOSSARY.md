# Touhou 1 PSP Port

A native PSP version of Touhou 1, The Highly Responsive to Prayers, that plays from the player's own copy of the game.

## Language

**Original**:
The PC-98 release of Touhou 1, in the form the player supplies.
_Avoid_: ROM, base game

**Port**:
The PSP program this project makes. It contains no game data from the Original.
_Avoid_: Emulator, remake, demake

**Disk image**:
The `.hdi` hard-disk file that holds the player's copy of the Original.
_Avoid_: ROM, ISO

**Playfield**:
The 640x336 area of the Original's picture where the action takes place.
_Avoid_: Game screen, viewport

**Bar**:
The strip above the Playfield with score, lives, bombs, time and stage.
_Avoid_: HUD, status bar

**Scene**:
Five stages that belong together. The last one is a boss.
_Avoid_: World, chapter

**Route**:
The branch chosen after Stage 5: Makai or Jigoku. Each holds three Scenes (Stages 6 to 20).
_Avoid_: Path, branch, side

**Orb**:
The ball that flips cards, hurts bosses and kills Reimu.
_Avoid_: Ball, Yin-Yang

**Card**:
A tile that the Orb must flip, some of them more than once. A stage ends when none is left.
_Avoid_: Block, panel

**Obstacle**:
A bumper, bar, turret or portal in a stage.
_Avoid_: Gimmick, stage object

**Pellet**:
A small white enemy bullet.
_Avoid_: Bullet

**Missile**:
A straight-flying projectile that bursts when it hits an edge of the Playfield.
_Avoid_: Rocket, bomb

**Laser**:
A growing ray that detaches from its origin and travels across the Playfield.
_Avoid_: Beam

**Swing**, **Slide**, **Special**:
Reimu's moves with the rod while standing, with a direction, and in a combo after a Slide.
_Avoid_: Attack, dash

**Bug**:
A visible fault in the Original that can be fixed without changing play. The Port fixes these.
_Avoid_: Glitch

**Quirk**:
Odd behaviour in the Original that affects play. The Port keeps these unless a Modern change replaces them.
_Avoid_: Bug

**Modern change**:
A rule the Port deliberately changes to play like later Touhou games.
_Avoid_: Fix, improvement

**Hit area**:
The part of Reimu that a Pellet must touch to cost a life.
_Avoid_: Hitbox size, collision box

**Late bomb**:
A bomb started just after a hit, which cancels the lost life.
_Avoid_: Deathbomb

**English patch**:
xJeePx's English version of the Original's text.
_Avoid_: Translation, localization
