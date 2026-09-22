# SKYSENTRY micro:bit handheld probe

Pocket-sized **vibration + sound** drone proximity probe. Use it while walking
the perimeter; it escalates an alert level over the radio mesh when it "feels"
rotor wash / hears a loud drone.

## What it does

- **accelerometer as vibration pick-up** — tracks the high-frequency change of
  the acceleration magnitude (`vibE`, an energy proxy). Strong shake / drone
  wash close by pushes it up.
- **onboard mic** — `input.soundLevel()` (loud drone / clap).
- **onboard light** — ambient level included in the packet.
- **radio mesh** — publishes a tiny fixed-format packet on group `77`:

  ```
  s:<level>:<vibE>:<sound>:<light>
  ```

  where `level` is `0` (low), `1` (med), `2` (high). The Pi-side radio gateway
  (or a nearby ESP32 with the same group) turns this into `sky/sensors/<mb>/…`
  with `vib`, `mic`, `light`, `btn` sensors for the fusion engine.

## Usage

- **Button A** — arm / disarm (display `✓` / `✗`).
- **Button B** — send `identify` beacon so you can find it in the dashboard.
- When armed, the display shows live vibration; on sustained high vib/sound
  for 3 consecutive polls it escalates and shows a skull icon.

## Flash

Open with [makecode.microbit.org](https://makecode.microbit.org), import this
folder, flash to the micro:bit via USB.

## Wiring

None required (all onboard sensors + radio). Keep it in a pocket or strap it
to a fence post.
