// Shows something with a Rabalux lamp. See docs/library.md, above all if the app receives.
// Use a lamp only from one thread. All callbacks run in that thread too, and must not stop or free
// the lamp.
#pragma once

#include "rabalux_proto.h"

#include <furi.h>

// How often rabalux_lamp_show() sends an unchanged look again, in case the signal was lost
#ifndef RABALUX_REPEAT_MS
#define RABALUX_REPEAT_MS (5 * 60 * 1000)
#endif

// What the lamp can show. 1 to 19 are the modes in docs/protocol.md.
typedef enum {
    RabaluxLookRed = 1,
    RabaluxLookGreen,
    RabaluxLookDarkBlue,
    RabaluxLookOrange,
    RabaluxLookLightGreen,
    RabaluxLookBlue,
    RabaluxLookWhite,
    RabaluxLookYellow,
    RabaluxLookLightBlue,
    RabaluxLookPink,
    RabaluxLookPurple, // Up to here one signal, the next ones need 2 to 5
    RabaluxLookRainbow,
    RabaluxLookStrobeLines,
    RabaluxLookTwoRainbows,
    RabaluxLookStrobeStar,
    RabaluxLookBlend,
    RabaluxLookSwitch,
    RabaluxLookWipe,
    RabaluxLookBlink, // White lines
    RabaluxLookAuto, // One signal
    RabaluxLookCount,
} RabaluxLook;

typedef enum {
    RabaluxLampEventSending, // A signal starts
    RabaluxLampEventSent, // That signal ended
    RabaluxLampEventError, // Sending is not allowed, everything that waited was dropped
} RabaluxLampEvent;

// Optional, for example to show on the screen what is sent
typedef void (*RabaluxLampCallback)(void* context, RabaluxLampEvent event, RabaluxButton button);

typedef void (*RabaluxLampRadioCallback)(void* context);

typedef struct RabaluxLamp RabaluxLamp;

// With a loop, for example view_dispatcher_get_event_loop(), sending runs by itself. Without one
// (NULL), call rabalux_lamp_wait(), or rabalux_lamp_process() every 50 ms or more often.
RabaluxLamp* rabalux_lamp_alloc(FuriEventLoop* loop);

// Stops sending and gives the radio back first. So free the lamp before you stop the app's own
// receiver, and before the event loop is freed.
void rabalux_lamp_free(RabaluxLamp* lamp);

void rabalux_lamp_set_callback(RabaluxLamp* lamp, RabaluxLampCallback callback, void* context);

// Only for apps that use the internal radio themselves. Every call of stop is followed by one of start.
// - stop: a signal is next. When it returns, nothing in the app may use the radio any more.
// - start: everything is sent. The radio sleeps and has lost its settings: load them and receive.
void rabalux_lamp_set_radio(
    RabaluxLamp* lamp,
    RabaluxLampRadioCallback stop,
    RabaluxLampRadioCallback start,
    void* context);

// True from just before stop until just before start. Meanwhile, do not use the radio.
bool rabalux_lamp_has_radio(const RabaluxLamp* lamp);

// The functions below only add signals to a queue. They return false, and add nothing, if the
// queue is full.

// Call it as often as you like: it sends only a new look, or the same one after RABALUX_REPEAT_MS.
// It never turns the lamp on or off. That is up to the app or the user.
bool rabalux_lamp_show(RabaluxLamp* lamp, RabaluxLook look);

// Turn the lamp on or off, at any time. Every call sends. On takes 2.5 seconds, and the lamp then
// continues with its last look, so the next rabalux_lamp_show() always sends.
bool rabalux_lamp_on(RabaluxLamp* lamp);
bool rabalux_lamp_off(RabaluxLamp* lamp);

// 1 to RABALUX_BRIGHTNESS_LEVELS or RABALUX_SPEED_LEVELS. Needs 4 to 7 signals, about half a
// second each, and the lamp changes visibly on the way.
bool rabalux_lamp_set_brightness(RabaluxLamp* lamp, uint8_t level);
bool rabalux_lamp_set_speed(RabaluxLamp* lamp, uint8_t level);

// One press of a button, as on the remote
bool rabalux_lamp_press(RabaluxLamp* lamp, RabaluxButton button);

// Signals that wait, without the one that is being sent
uint8_t rabalux_lamp_waiting(const RabaluxLamp* lamp);

// Ends the signal that is being sent and drops those that wait
void rabalux_lamp_stop(RabaluxLamp* lamp);

// The last two are only for a lamp without an event loop

// Blocks until everything is sent and the app has the radio back
void rabalux_lamp_wait(RabaluxLamp* lamp);

// Does the next step if it is time for it, and never blocks
void rabalux_lamp_process(RabaluxLamp* lamp);
