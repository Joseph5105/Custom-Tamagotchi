# Settings persistence

Brightness and volume are saved to flash when Settings closes, and they come back after a reset or power-off.

## Sub-features

- `persist-bright`: a changed brightness survives a reset.
- `persist-volume`: a changed volume survives a reset.

## How to get to it (user POV)

- Change a setting, leave Settings, then turn the Stick off and on.

## Driving it with drive.py

Preconditions:

- Baseline preconditions from the README.
- Read the starting levels: `DRIVE --reset 'send:?' 'expect:[state]'`. Work out the next level for each: brightness 20→40→60→80→100→20, volume Off→Low→Med→High→Off.

- **Change and save.** Run `DRIVE --reset --log .claude/verify-evidence/settings-persistence-$(date +%Y%m%d-%H%M%S).log 'send:A' 'expect:Open settings' 'send:a' 'send:b' 'send:a' 'send:p' 'expect:Close settings'`. Exit `0`.
- **Read back after reset.** Run `DRIVE --reset --log <same log file> 'send:?' 'expect:[state] mode=pet bright=<next bright>% vol=<next vol>'`, with the values you worked out. Exit `0` proves both values came back from flash.
- **Restore.** Run the Restore step from [settings.md](./settings.md), then read `[state]` again and check that it matches the starting levels.

## Gotchas

- `--reset` pulses the EN line, which is a real reboot, so RAM state can't fake the result. A power cycle by the user is a stronger check but isn't needed.
- If the read-back shows the old values, check the change run's transcript for `Close settings`. Without it nothing was saved.
