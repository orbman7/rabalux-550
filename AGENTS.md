# Instructions for coding agents

Read [README.md](README.md) first. Before changing what is sent or for how long, read
[docs/protocol.md](docs/protocol.md) too. This file has only what those do not say. If a decision
here changes, update it in the same commit.

## Goal and decisions

The app is a plain replacement for one remote and is considered complete. Expect only small fixes,
and do not suggest new features, other devices or more protocol research.
The library for other apps is described in [docs/library.md](docs/library.md), and what is left to test
in [TODO.md](TODO.md).

- All 21 buttons stay on one screen, in the places they have on the original remote.
- No settings. The address is always `02B3`, because the lamp ignores it.
- One press of OK sends once, for a fixed time. On sends longer, to wake a resting lamp. Holding OK
  does nothing more, as on the original remote.
- Quick presses wait in a short queue, because the lamp misses signals without a pause between them.
  Do not shorten `TX_MIN_MS` or `TX_PAUSE_MS` in `rabalux_lamp.c` without a test with the lamp.
- Mode, brightness and speed are only estimated, so they always have a question mark and are hidden
  while unknown. What is sent never depends on them.
- Small, clear and readable code that uses little memory. Prefer the simplest solution.

## Working with the user

- Do not commit, push, publish a release or change anything on GitHub until the user says so. A yes
  counts for that one step only.
- Before pushing, check that the signed-in GitHub account and the commit author are the ones meant
  for this repository. If not, stop and ask.
- Say what was tested, and what was not: with the lamp, on a Flipper, only by the tests, or not at
  all. Only the user can see the lamp, so ask what it did.
- Sending controls every lamp of this type in reach, so tell the user before you send.

## Code

- `lib/rabalux/`: the library, which this app uses too. It must not need anything else from this
  repository, because other apps copy the folder. A change of `rabalux_lamp.h` can break them.
  It never turns the lamp on or off by itself: that is up to the app and the user.
- `rabalux_proto.*` there: button names, codes and pulses. It must compile on a PC; its test is in
  `tests/`.
- `rabalux_state.*`: the estimated state of the lamp. Also compiles on a PC and has a test.
- `rabalux_lamp.*` there: the queue, how long to send, and what other apps call. Its test simulates
  the clock and the radio, with `tests/stubs/`.
- `rabalux_radio.*` there: sending. `radio_tx_callback()` runs in an interrupt: no waiting, logging or
  memory allocation there.
- `rabalux_remote_view.*`: the screen with the buttons. Change its model only through
  `with_view_model()`, because drawing runs in another thread.
- `rabalux_app.c`: menu, saved selection and estimate.
- `examples/`: small apps with the library, which they reach through symbolic links. `lamp_receiver`
  shows the design that [docs/library.md](docs/library.md) recommends, so change both together.

The radio must be asleep after every signal, also when the app closes while sending.

## Check a change

1. `ufbt format`, then `ufbt lint`.
2. The three tests from the [README](README.md#build-and-test), with `-fsanitize=address,undefined` as in
   `.github/workflows/build.yml`.
3. `ufbt` must build without warnings, with the official SDK (release channel), here and in
   both folders in `examples/`.
4. If a Flipper is connected, `ufbt launch`, then look at the changed screens. Ask first if another
   app is running.

## Documents

- Simple English and short sentences. Leave out the obvious.
- After a change of behavior, correct `README.md`, `docs/description.md` (the text for the app
  catalog), `docs/protocol.md` and the text of the About screen, where they mention it.
- `docs/changelog.md`: only what matters to users, newest version first.
- Renew the screenshots when a screen changes.
- Commit messages: one short line that says what changed.

## Release, only when asked

Set `fap_version` in `application.fam` and turn *Unreleased* in the changelog into the version. Once
the GitHub build has passed, publish a release with the tag `vX.Y` and the `.fap` built with the
official SDK, named like `rabalux-550-2.1-official-api88.2.fap`.
