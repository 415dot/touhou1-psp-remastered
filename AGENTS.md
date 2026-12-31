# Touhou 1 for PSP

A native PSP port of a PC-98 game. The rules are rewritten by hand after ReC98's C++, and everything else is made
from the player's own copy of the game.

- **Changing how anything looks or behaves:** [docs/decisions.md](docs/decisions.md) holds what was decided. It wins
  over your own taste and over the original game.
- **Building, running, testing on a PSP:** [port/README.md](port/README.md).
- **Changing `TH01.DAT`:** [tools/converter/README.md](tools/converter/README.md).
- **Words with a fixed meaning:** [GLOSSARY.md](GLOSSARY.md).

## Limits

- Game data stays out of Git: the `.zip`, `TH01.DAT`, `previews/`, `port/art/`, `port/dist/`. `.gitignore` covers them,
  so add files by name and read `git status` before each commit.
- ReC98 has no stated licence: understand it and write your own code.
- Code under the GPL stays out of `port/`.
