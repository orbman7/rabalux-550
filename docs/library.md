# The lamp as a display for other apps

`lib/rabalux/` lets any Flipper app control the lamp, for example to show green, yellow and red for
the CO2 level. First [add it to the app](#add-it-to-an-app), then read the part that fits:

- [Apps that do not use the radio](#apps-that-do-not-use-the-radio): a few lines are enough.
- [Apps that use the radio](#apps-that-use-the-radio): the app and the library must take turns.

## Add it to an app

1. Copy the folder `lib/rabalux` to `lib/rabalux` in the app.
2. In `application.fam`, add the library, and keep `lib` out of the app's own sources:

   ```python
   sources=["*.c", "!lib"],
   fap_private_libs=[Lib(name="rabalux")],
   ```

   An app that lists its source files one by one needs only the second line.

To get updates with git, add this repository as a submodule instead:

```bash
git submodule add https://github.com/orbman7/rabalux-550.git lib/rabalux-550
```

The name is then `Lib(name="rabalux-550/lib/rabalux")`.

## Functions

All are described in [rabalux_lamp.h](../lib/rabalux/rabalux_lamp.h).

| Function | Use |
| --- | --- |
| `rabalux_lamp_show()` | Show a color, `RabaluxLookBlink`, another mode or Auto |
| `rabalux_lamp_on()`, `rabalux_lamp_off()` | Turn the lamp on or off |
| `rabalux_lamp_set_brightness()`, `rabalux_lamp_set_speed()` | Set a level, for a lamp that is on |
| `rabalux_lamp_press()` | Send any button, as on the remote |
| `rabalux_lamp_stop()` | Stop sending and drop what waits |
| `rabalux_lamp_set_radio()`, `rabalux_lamp_has_radio()` | Take turns with the radio, see below |
| `rabalux_lamp_wait()`, `rabalux_lamp_process()` | Send without an event loop, see below |
| `rabalux_lamp_set_callback()` | Learn what is being sent, for example for the screen |

`rabalux_lamp_show()` sends an unchanged look again after 5 minutes, but only if the app calls it.
This repairs a lost signal.

| Look | Signals | Time to send |
| --- | --- | --- |
| Color, Auto, or turning the lamp off | 1 | 0.2 s |
| Blink, or the rotating rainbow | 2 | 0.7 s |
| Other modes | 3 to 5 | 1.2 to 2.2 s |
| Turning the lamp on | 1 | 2.5 s |

## Who turns the lamp on and off

The library never does it by itself, not even at the start or at the end. Choose what fits the app:

- **The user does it**, with the remote, at any time. The app only calls `rabalux_lamp_show()` and
  does not care whether the lamp is on.
- **The app does it**, whenever it needs to, with `rabalux_lamp_on()` and `rabalux_lamp_off()`. For
  example, it turns the lamp on only for an alarm.
- **Both**, in any order. Every On and Off of the app is sent, whatever the user did before.

A lamp that is off ignores colors, and continues with its old look when it is turned on. So:

- After `rabalux_lamp_on()`, call `rabalux_lamp_show()`. It then sends even an unchanged look.
- The app cannot know when the user turns the lamp on. It shows the old look at first. The right one
  comes with the next change, or when it is repeated. To repeat it every minute instead of every 5,
  set this in `application.fam`:

  ```python
  fap_private_libs=[Lib(name="rabalux", cdefines=[("RABALUX_REPEAT_MS", 60000)])],
  ```

  Each repetition also interrupts receiving, if the app receives.

## Apps that do not use the radio

The library does everything with the radio. The app only says what to show, and needs neither
`rabalux_lamp_set_radio()` nor any other setup. Use the lamp only from one thread.

**With a view dispatcher or another event loop**, sending runs in the background:

```c
#include <rabalux_lamp.h>

// At the start, in the thread that runs the view dispatcher
lamp = rabalux_lamp_alloc(view_dispatcher_get_event_loop(view_dispatcher));

// After every new value. An unchanged color is not sent again.
rabalux_lamp_show(lamp, co2 < 1000 ? RabaluxLookGreen :
                        co2 < 1500 ? RabaluxLookYellow :
                                     RabaluxLookRed);

// At the end, before view_dispatcher_free()
rabalux_lamp_free(lamp);
```

[examples/lamp_display](../examples/lamp_display/lamp_display.c) is a complete app of this kind.

**With a loop of its own**, the app calls `rabalux_lamp_process()` in every round, at least every
50 ms:

```c
RabaluxLamp* lamp = rabalux_lamp_alloc(NULL);
InputEvent event;
while(true) {
    if(furi_message_queue_get(queue, &event, 50) == FuriStatusOk) {
        if(event.key == InputKeyBack) break;
        if(event.key == InputKeyOk) rabalux_lamp_show(lamp, RabaluxLookGreen);
    }
    rabalux_lamp_process(lamp);
}
rabalux_lamp_free(lamp);
```

**If the app may wait**, it is even simpler. This takes 0.2 seconds:

```c
RabaluxLamp* lamp = rabalux_lamp_alloc(NULL);
rabalux_lamp_show(lamp, RabaluxLookGreen);
rabalux_lamp_wait(lamp);
rabalux_lamp_free(lamp);
```

`rabalux_lamp_free()` ends a signal that is being sent and drops those that wait. It does
not turn the lamp off. An app that wants that calls `rabalux_lamp_off()` and `rabalux_lamp_wait()`
before it. With an event loop, `rabalux_lamp_wait()` is not available: close the app only after the
event `RabaluxLampEventSent` for `RabaluxButtonOff`, see `rabalux_lamp_set_callback()`.

## Apps that use the radio

The Flipper has one internal radio, so an app cannot receive while it sends. The library and the app
take turns. The app gives the library two functions, and everything else follows from them:

| Function | When | What it must do |
| --- | --- | --- |
| `radio_stop` | Before the first signal | Stop receiving. When it returns, nothing in the app may use the radio any more. |
| `radio_start` | After the last signal | Set up the radio completely, as at the start of the app, then receive. The library has reset it, and it sleeps. |

Each stop is followed by one start, also after an error and when the lamp is freed. If nothing has
to be sent, neither is called.

### The best design for a new app

**Let one thread do everything with the radio and the lamp, and another one the screen.**

```
radio thread:   receive -> decode -> new value -> choose a look -> send -> receive ...
                                        |
app thread:                             +-> screen, buttons, files
```

Receiving and sending then follow each other in the code, so they can never collide. The screen does
not wait for either.

```c
static int32_t radio_thread(void* context) {
    App* app = context;
    RabaluxLamp* lamp = rabalux_lamp_alloc(NULL); // No event loop in this thread
    rabalux_lamp_set_radio(lamp, radio_stop, radio_start, app);
    radio_start(app);

    while(app->running) {
        if(!receive(app)) continue; // Waits a short time for a message
        rabalux_lamp_show(lamp, choose_look(app));
        rabalux_lamp_wait(lamp); // Returns at once if the look is not new
    }

    rabalux_lamp_free(lamp); // First the lamp,
    radio_stop(app); // then the receiver
    return 0;
}
```

[examples/lamp_receiver](../examples/lamp_receiver/lamp_receiver.c) is a complete app of this kind.

Some advice for the rest of the app:

- **Write `radio_start` and `radio_stop` first**, and use them everywhere: at the start, at the end
  and for the lamp. Keep the frequency and the preset in the app's data, so that `radio_start` can
  restore them.
- **Send right after a message.** Most sensors then stay silent for a while, so little is missed.
- **Choose the look from a stable value.** A value that moves around a limit would change the color,
  and stop the receiver, again and again. Let it pass the limit by a margin first.
- **Use colors for what changes often.** They need the shortest time, see the table above.
- **Let other threads only ask.** For example, a button sets a variable or puts a message in a
  queue, and the radio thread sends.
- **Make the lamp optional**, and off at first. Without it, the app receives without gaps.

### An app with an event loop that receives with a callback

`furi_hal_subghz_start_async_rx()` needs no thread of its own. Such an app can keep everything in
the app thread, and the library sends in the background:

```c
static void radio_start(void* context) {
    App* app = context;
    furi_hal_subghz_reset();
    furi_hal_subghz_idle();
    furi_hal_subghz_load_custom_preset(app->preset);
    furi_hal_subghz_set_frequency_and_path(app->frequency);
    decoder_reset(app); // The message that was cut off will not continue
    furi_hal_subghz_start_async_rx(capture_callback, app);
}

static void radio_stop(void* context) {
    UNUSED(context);
    furi_hal_subghz_stop_async_rx();
    furi_hal_subghz_idle();
    furi_hal_subghz_sleep();
}

lamp = rabalux_lamp_alloc(view_dispatcher_get_event_loop(app->view_dispatcher));
rabalux_lamp_set_radio(lamp, radio_stop, radio_start, app);
```

Call `rabalux_lamp_show()` in the app thread, for example in the custom event callback, and never in
`capture_callback()`, which runs in an interrupt. Do not call `rabalux_lamp_wait()` here.

The app goes on while the lamp is sent to. So whatever else uses the radio, such as a timer that
changes the frequency or reads the signal strength, must skip that time:

```c
if(!rabalux_lamp_has_radio(lamp)) app->rssi = furi_hal_subghz_get_rssi();
```

### An app with one loop of its own

Do as in the radio thread above, and call `rabalux_lamp_wait()` after `rabalux_lamp_show()`. If the
screen or the buttons must not wait, call `rabalux_lamp_process()` in every round instead, at least
every 50 ms, and skip the radio while `rabalux_lamp_has_radio()` is true.

### An existing app with a separate receiver thread

It is best to move the lamp into that thread, as in the first design. If the lamp has to stay in the
app thread, `radio_stop` must end the receiver thread and wait for it with `furi_thread_join()`, and
`radio_start` must start it again. Telling the thread to pause is not enough: it could still be
using the radio when the library starts. That thread must not wait for the app thread, or both wait
forever.

### Common mistakes

| Mistake | Result |
| --- | --- |
| Receiving is not stopped completely | The app crashes when the library starts to send |
| `radio_start` only continues receiving | It receives nothing, because the settings are lost |
| The receiver is stopped before the lamp is freed | It may be stopped twice, which can crash, or be left running |
| Timeouts go on while the lamp is sent to | The gap looks like an error or a lost sensor |
| The lamp is used from two threads | Crashes that are hard to repeat |
| The app turns the lamp on at an important moment | It receives nothing for 2.5 seconds |

### Test it

1. Receive a message, change the look, and receive another message.
2. Change the look twice, quickly.
3. Close the app while it sends. Then open another app that uses the radio.
4. Let it run for an hour with the lamp on, and compare the number of messages with the lamp off.

### External radio modules

If the app receives with an external CC1101 module, the library uses only the internal radio, so it
may need no functions. It was not tried whether both can run at the same time. Near 434 MHz, the
signals to the lamp would probably drown out the others anyway.

## Limits

- The lamp never answers, so the app cannot know what it really shows.
- All lamps of this type in reach react.
- The lamp runs for 8 to 10 hours on batteries, according to its instructions. Showing something for
  a short time suits it better than a light that is always on.
- Brightness and speed stay as they were, unless the app sets them. Setting one takes 4 to 7
  signals, and the lamp changes visibly on the way.
