# TODO

## Library for other apps

[The library](docs/library.md) is built, and both [examples](examples) worked with the lamp on
Unleashed firmware, also receiving again after sending. Not tried: the modes other than the colors and
blinking, and setting the brightness and the speed.

An external CC1101 module could send while the internal radio receives. It is not known whether both
can run at the same time. It would hardly help an app that receives near 434 MHz, because the
transmitter next to it would probably drown out the signals.

## Without the library

A computer can already control the lamp through the Flipper's command line over USB, while no app is
open. This sends Red (code, frequency, TE, repeats, internal radio):

```
subghz tx 02B30D 433920000 400 8 0
```
