# TODO

## Library: the lamp as a simple display for other apps

An idea for later, nothing is built yet. Other Flipper apps could show a state with the lamp, for
example green, yellow and red for the CO2 level. The codes and the sending are already separate from
the screen.

### Plan

1. Move `rabalux_proto.*` and `rabalux_radio.*` to `lib/rabalux/`. This app uses them from there, so
   there is only one copy. Other apps copy the folder or add it as a git submodule.
2. A few simple calls: show a color, blink, on, off, send any button. They must not block the app,
   and they report when the sending is done.
3. A short page with an example.

### What the lamp can show

| Signals | Look |
| --- | --- |
| 1 | 11 solid colors, off, or Auto (starts with the rotating rainbow, then changes by itself) |
| 2 | White blinking lines (mode 19): Red, then *Mode -* |
| up to about 12 | The other [modes](docs/protocol.md#modes), step by step |

### Limits

- The lamp never answers, so the app cannot know whether a signal arrived. Repeat the color now and
  then, but not more often than every few minutes.
- The state of the lamp is never certain: signals get lost and other remotes can change it. So send
  what the lamp should show (a color), not a change from the supposed state.
- The lamp remembers its last mode, so *On* shows an old state. Send the color after it. It also
  remembers speed and brightness, which the app cannot read.
- Brightness (5 levels) and speed (6) only go up or down by a step, but stop at the ends.
  To set a level, go to the lowest one first and count from there. That takes several signals.
- The lamp runs for 8 to 10 hours on batteries, according to its instructions. Short signals suit it
  better than a light that is always on.
- All lamps of this type in reach react.

### Sharing the radio

The Flipper has one internal radio, so an app cannot receive while it sends.

- The library must not take the radio by itself. The app stops receiving, the library sends, and the
  app starts receiving again.
- Send right after a message was received and handled, and only if the color has changed. Half a
  second every 5 minutes is about 0.2% of the time.
- If that is too much: an external CC1101 module could send while the internal radio receives. It is
  not known whether both can run at the same time. It would hardly help an app that receives near
  434 MHz, because the transmitter next to it would probably drown out the signals.

### Test first, with the lamp

- What is the shortest signal that works reliably? About 0.4 seconds worked, maybe 0.2 is enough.
- Does a color button alone turn on a lamp that is off, also after a long rest? Then *On*, which
  blocks the radio for 2.5 seconds, is not needed.

### Without a library

A computer can already control the lamp through the Flipper's command line over USB, while no app is
open. This sends Red (code, frequency, TE, repeats, internal radio):

```
subghz tx 02B30D 433920000 400 8 0
```
