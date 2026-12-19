# Contributing

Miyoo Mini and Mini Plus playtesting, bug reports, small fixes, tests and documentation are welcome. Our first priority is gameplay accuracy in single-player Acts I–V, including experimental Act V.

## Coordinate before starting

Check GitHub Issues for an existing report or a linked pull request. Comment on the issue with the scope you intend to take before starting a substantial change. Maintainers can mark it as in progress or point you to work already under way. Link your PR to the issue and update the issue if you hand the work back. This also applies when a coding agent does the work.

## Choosing work as a contributor or coding agent

Follow the [roadmap](https://github.com/Comaonetwo/diablo2-miyoo-mini/issues/1). Choose one [gameplay scenario across Acts I–V](https://github.com/Comaonetwo/diablo2-miyoo-mini/issues/81) or an [Act V campaign check](https://github.com/Comaonetwo/diablo2-miyoo-mini/issues/83). Prioritize blocked progress, lost rewards and incorrect damage dealt or received. Skills, NPC behavior, locations, interactive objects, item effects, animations, sounds and HUD indicators all need coverage.

1. Reproduce the behavior from normal player inputs. Record the route, class, difficulty and relevant setup. Verify the expected result against classic LoD data or a reliable reference.
2. Fix the cause and repeat the same scenario. For a shared mechanic, check a second affected case and a working case. For combat, compare actual life changes with expected damage and timing.
3. Open a focused PR with the evidence, changes and checks. Desktop and ARM tests can establish a fix. Identify remaining physical Miyoo checks separately. If a scenario passes, move to another gap.

Crashes and progress loss remain urgent. Further performance tuning is secondary. For [frame drops](https://github.com/Comaonetwo/diablo2-miyoo-mini/issues/82) or [memory pressure](https://github.com/Comaonetwo/diablo2-miyoo-mini/issues/98), compare matching runs and report frame times, memory cost and visual impact.

## Build and check

Start with [BUILDING.md](BUILDING.md). It describes the pinned dependencies, how to build from a fork checkout or a release source archive, and how to install the ARM executables. The compiler does not need game files. For an actual console session, follow the game data setup in [README.md](README.md) and use your own game files. Keep original game files, personal saves and runtime logs out of commits and release archives.

Fork the repo, create a branch for your change, and open a PR against the project's main branch. Explain how to reproduce the problem, what changed and which relevant checks you ran. For a rendering or input change, include the display or control settings and say whether you tested on an actual device. A focused regression check is enough for a small fix.

## Report a bug or performance issue

Include port version, device, Onion version, location, relevant settings, steps, and expected versus observed behavior. For frame drops, describe the room and activity and whether the slowdown is sustained or occurs during a transition. For a performance comparison, keep the character, route, world zoom, lighting and camera mode consistent. Attach a short clip or relevant lines from `diablo2.log` if they help. Remove personal information and avoid posting saves publicly unless they are purpose-built test saves.
