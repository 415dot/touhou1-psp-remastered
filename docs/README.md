# Docs

| Doc | What it answers |
| --- | --- |
| [../port/README.md](../port/README.md) | How to build the PSP program and run it |
| [../tools/converter/README.md](../tools/converter/README.md) | How the converter works |
| [decisions.md](decisions.md) | What was decided, and why. Larger decisions are in [adr/](adr/) |
| [../GLOSSARY.md](../GLOSSARY.md) | Words with a fixed meaning in this project |
| [research/psp-native-porting.md](research/psp-native-porting.md) | How native PSP ports get made: toolchain, hardware limits, existing ports, pitfalls |
| [research/psp-developer-skill.md](research/psp-developer-skill.md) | Lessons taken from the psp-developer skill, and its licence limits |

The research was written for the [Touhou 2 port](https://github.com/Aischii/touhou2-psp-remastered) and is kept as it was.

## Facts found in the original

- Color 15 is transparent in all sprites. No `.bos` file uses it visibly.
- In `.bos` files a set mask bit means transparent.
- A single bomb flips nearly all cards of a stage. That is the original's rule, not a mistake.
- Sound effect 6 never sets its own volume. It reuses what played before it.
- A bomb only hurts a boss when no lives are left (manual, section 4).
