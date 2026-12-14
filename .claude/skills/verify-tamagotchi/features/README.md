# Tamagotchi verification map

This directory is the maintained source for verifying the pet's user-facing behavior on the real Stick. Read this index first, then use the matching feature file as the recipe.

## Baseline preconditions

- The Stick is plugged in, powered on, and running the `m5stick-c-test` build (see SKILL.md, Launch).
- The doctor passes: `DRIVE 'send:?' 'expect:[state]'`.
- No other program has the serial port open.

## Driving conventions

- Start every recipe with `--reset`, so it begins on the pet screen right after `Booted: kitty!`.
- Buttons are serial chars: `a` A click, `A` A hold, `b` B press, `p` PWR click, `?` print state.
- Read state with `?` and assert on the `[state]` line, not on timing.
- Recipes that change brightness or volume put them back before they end.

## Proof and skip reporting

- Log every run with `--log .claude/verify-evidence/<feature-id>-<timestamp>.log`.
- A proof shows the input (`>>`), the firmware's response (`<<`), and a `[state]` line after it.
- A flash-saved value needs a `[state]` line read after `--reset`.
- Serial output can't show the display. Report visual behavior as "needs a human look", not as verified.
- If the doctor fails, report its output and the unmet precondition. Don't fall back to a compile-only check and call it verified.

## Feature entry contract

Each feature file starts with an H1 title and one paragraph describing the user-visible behavior, then four H2 sections in this order: `Sub-features`, `How to get to it (user POV)`, `Driving it with drive.py`, `Gotchas`.

## Features

- [Pet actions](./pet-actions.md): hop, squeak, and the idle blink on the pet screen.
- [Action bar](./action-bar.md): show the bar with B, move through the five icons, do an action with A, hide with PWR or the 5 s timeout.
- [Settings screen](./settings.md): open and close Settings, move between items, change brightness and volume, see the live info line.
- [Settings persistence](./settings-persistence.md): brightness and volume survive a reset.
