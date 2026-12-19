# Features - Radioport Dropout Fix

## Implemented
- The radio manager measures a station by its nearest receiver, the Radioport included. A car
  tuned to the player's station no longer displaces the Radioport as the measuring point, so the
  station keeps its place among the four that play.
- The patch is verified byte for byte before it is written. RED4ext loads the plugin on any game
  build; where the function or the bytes differ, the plugin logs and does nothing.
- (1.1.0) After any vehicle exit - driver, passenger or metro - the Radioport plays at the
  radio tier the game gives it on loading, clean and at full level, instead of the filtered tier the
  vehicle leaves behind. A seat switch inside the vehicle is left alone. Redscript.
- (1.2.0) The station selection UI shows the Radioport's new song when the track changes
  while it is open on foot, as it already does in a car.
- (1.3.0) At low master volume the Radioport and the car radio stay audible, quieter as their
  sliders go down, instead of cutting out. Game 2.5; 2.31 never had the cutout.
- (1.3.0) Choosing a station in the station selection UI applies it once, with keyboard, pad or
  mouse, on foot and in a car. Redscript.

- (1.4.0) Every station with a radio on plays at once, instead of the nearest four, and traffic cars pick from
  their whole station list however many stations are playing. Game 2.5 and 2.51; 2.31 keeps the limit. Both
  parts are written together or not at all.
- (1.4.0) Game 2.51, in the same DLL as 2.5 and 2.31.

## Optional file: Radioport Off (1.0.0, ships beside 1.3.0)
- Radioport Off: the Radioport stays off. Its button and hold do nothing and leaving a vehicle does
  not turn it on. Needs Redscript only, not the main mod. Metro ride radio left to the game.

## Verified in game
- 2026-09-12, Testing, at the spot with four world radios within 80 m: a car tuned to Body Heat,
  radio off, joined the station's listener list for 28 s and Body Heat stayed active with its voice
  handle, `radio_station_05_pop` staying in the manager's list at the Radioport's distance
  throughout. Heard: the station played the whole time. Before the fix the same event silenced it
  every time, five runs out of five.
- 2026-10-08, Testing, the radio tier fix: driver exit, sync-to-car off, the game's slide-across to a
  passenger exit, and a metro ride. The Radioport read tier 0 and its pre-drive level after each.
- 2026-10-17, Testing, the station selection UI on foot: the track changed with the UI open and the
  shown name followed, on a natural track change and on RadioXL's skip-track keys.
- 2026-11-23, Testing, the station selection UI applies a pick once: keyboard, pad and mouse, on
  foot and in a car (twice per press without the fix).

## Released
- 1.0.0 on Nexus (mod 33838) and GitHub, 2026-09-13. The runtime-independent build logged `patched:` on Testing and held against world radios and traffic.
