#include "rabalux_lamp.h"
#include "rabalux_radio.h"

// How long to send and wait, see "Behavior of the lamp" in docs/protocol.md
#define TX_MS       500 // One press, about ten complete frames
#define TX_ON_MS    2500 // On has to wake a lamp that was not used for a while
#define TX_MIN_MS   210 // Enough for the lamp, four complete frames
#define TX_PAUSE_MS 300 // Without it, the lamp misses the next signal

#define QUEUE_SIZE  16
#define MAX_SIGNALS 8 // The most that one call adds

typedef enum {
    PhaseIdle,
    PhaseSending,
    PhasePause,
} Phase;

typedef struct {
    uint8_t button;
    uint16_t ms; // How long to send it
    uint16_t min_ms; // The same if another signal waits
} Signal;

struct RabaluxLamp {
    FuriEventLoopTimer* timer; // NULL without an event loop
    RabaluxLampCallback callback;
    void* context;
    RabaluxLampRadioCallback radio_stop;
    RabaluxLampRadioCallback radio_start;
    void* radio_context;

    RabaluxRadio radio;
    Phase phase;
    bool has_radio; // Between the callbacks radio_stop and radio_start
    uint32_t start; // Of the phase, in ticks
    uint32_t duration;
    Signal current;
    Signal queue[QUEUE_SIZE];
    uint8_t waiting;

    RabaluxLook look; // The last one sent, RabaluxLookCount if unknown
    uint32_t look_tick;
};

static void emit(RabaluxLamp* lamp, RabaluxLampEvent event) {
    if(lamp->callback) lamp->callback(lamp->context, event, lamp->current.button);
}

static void set_duration(RabaluxLamp* lamp, uint32_t ticks) {
    lamp->duration = ticks;
    if(!lamp->timer) return;
    const uint32_t elapsed = furi_get_tick() - lamp->start;
    furi_event_loop_timer_start(lamp->timer, elapsed < ticks ? ticks - elapsed : 1);
}

static void set_phase(RabaluxLamp* lamp, Phase phase, uint32_t ms) {
    lamp->phase = phase;
    lamp->start = furi_get_tick();
    set_duration(lamp, furi_ms_to_ticks(ms));
}

static void give_radio_back(RabaluxLamp* lamp) {
    lamp->has_radio = false;
    if(lamp->radio_start) lamp->radio_start(lamp->radio_context);
}

static void forget(RabaluxLamp* lamp) {
    lamp->waiting = 0;
    lamp->look = RabaluxLookCount;
}

static void send_next(RabaluxLamp* lamp) {
    if(lamp->waiting == 0) {
        lamp->phase = PhaseIdle;
        return;
    }
    lamp->phase = PhasePause; // So a callback can add signals

    lamp->current = lamp->queue[0];
    lamp->waiting--;
    memmove(lamp->queue, lamp->queue + 1, lamp->waiting * sizeof(Signal));

    if(!lamp->has_radio) {
        lamp->has_radio = true;
        if(lamp->radio_stop) lamp->radio_stop(lamp->radio_context);
    }
    if(!rabalux_radio_start(&lamp->radio, rabalux_button_code(lamp->current.button))) {
        forget(lamp);
        set_phase(lamp, PhasePause, TX_PAUSE_MS);
        emit(lamp, RabaluxLampEventError);
        give_radio_back(lamp);
        return;
    }
    set_phase(lamp, PhaseSending, lamp->waiting ? lamp->current.min_ms : lamp->current.ms);
    emit(lamp, RabaluxLampEventSending);
}

static void end_phase(RabaluxLamp* lamp) {
    if(lamp->phase == PhaseSending) {
        rabalux_radio_stop();
        set_phase(lamp, PhasePause, TX_PAUSE_MS);
        emit(lamp, RabaluxLampEventSent);
        if(lamp->waiting == 0 && lamp->has_radio) give_radio_back(lamp);
    } else if(lamp->phase == PhasePause) {
        send_next(lamp);
    }
}

static void timer_callback(void* context) {
    end_phase(context);
}

static bool add(RabaluxLamp* lamp, const Signal* signals, uint8_t count) {
    if(lamp->waiting + count > QUEUE_SIZE) return false;
    memcpy(lamp->queue + lamp->waiting, signals, count * sizeof(Signal));
    lamp->waiting += count;
    return true;
}

// Separate from add(), because sending can call the callback, which can add more
static void start(RabaluxLamp* lamp) {
    if(lamp->phase == PhaseIdle) {
        send_next(lamp);
    } else if(lamp->phase == PhaseSending) {
        set_duration(lamp, furi_ms_to_ticks(lamp->current.min_ms));
    }
}

static uint8_t append(Signal* signals, uint8_t count, RabaluxButton button, uint8_t times) {
    while(times--) {
        signals[count++] = (Signal){button, TX_MIN_MS, TX_MIN_MS};
    }
    return count;
}

// The modes without a button of their own are reached from the nearest color
static uint8_t append_look(Signal* signals, RabaluxLook look) {
    if(look == RabaluxLookAuto) return append(signals, 0, RabaluxButtonAuto, 1);
    if(look == RabaluxLookPink) return append(signals, 0, RabaluxButtonPink, 1);
    if(look < RabaluxLookPink) {
        return append(signals, 0, RabaluxButtonRed + look - RabaluxLookRed, 1);
    }
    if(look <= RabaluxLookStrobeStar) {
        const uint8_t count = append(signals, 0, RabaluxButtonPurple, 1);
        return append(signals, count, RabaluxButtonModeUp, look - RabaluxLookPurple);
    }
    const uint8_t count = append(signals, 0, RabaluxButtonRed, 1);
    return append(signals, count, RabaluxButtonModeDown, RABALUX_MODES + 1 - look);
}

RabaluxLamp* rabalux_lamp_alloc(FuriEventLoop* loop) {
    RabaluxLamp* lamp = malloc(sizeof(RabaluxLamp));
    memset(lamp, 0, sizeof(RabaluxLamp));
    if(loop) {
        lamp->timer =
            furi_event_loop_timer_alloc(loop, timer_callback, FuriEventLoopTimerTypeOnce, lamp);
    }
    forget(lamp);
    return lamp;
}

void rabalux_lamp_free(RabaluxLamp* lamp) {
    rabalux_lamp_stop(lamp);
    if(lamp->timer) furi_event_loop_timer_free(lamp->timer);
    free(lamp);
}

void rabalux_lamp_set_callback(RabaluxLamp* lamp, RabaluxLampCallback callback, void* context) {
    lamp->callback = callback;
    lamp->context = context;
}

void rabalux_lamp_set_radio(
    RabaluxLamp* lamp,
    RabaluxLampRadioCallback stop,
    RabaluxLampRadioCallback start,
    void* context) {
    furi_check(!lamp->has_radio);
    lamp->radio_stop = stop;
    lamp->radio_start = start;
    lamp->radio_context = context;
}

bool rabalux_lamp_has_radio(const RabaluxLamp* lamp) {
    return lamp->has_radio;
}

bool rabalux_lamp_show(RabaluxLamp* lamp, RabaluxLook look) {
    furi_check(look >= RabaluxLookRed && look < RabaluxLookCount);
    const uint32_t now = furi_get_tick();
    if(look == lamp->look && now - lamp->look_tick < furi_ms_to_ticks(RABALUX_REPEAT_MS)) {
        return true;
    }

    Signal signals[MAX_SIGNALS];
    const uint8_t count = append_look(signals, look);
    if(!add(lamp, signals, count)) return false;

    lamp->look = look;
    lamp->look_tick = now;
    start(lamp);
    return true;
}

static bool send_button(RabaluxLamp* lamp, RabaluxButton button, uint16_t ms, uint16_t min_ms) {
    const Signal signal = {button, ms, min_ms};
    if(!add(lamp, &signal, 1)) return false;
    lamp->look = RabaluxLookCount;
    start(lamp);
    return true;
}

bool rabalux_lamp_on(RabaluxLamp* lamp) {
    return send_button(lamp, RabaluxButtonOn, TX_ON_MS, TX_ON_MS);
}

bool rabalux_lamp_off(RabaluxLamp* lamp) {
    return send_button(lamp, RabaluxButtonOff, TX_MIN_MS, TX_MIN_MS);
}

// The level is unknown, but it stops at both ends: go to the nearer end and count from there
static bool set_level(
    RabaluxLamp* lamp,
    uint8_t level,
    uint8_t levels,
    RabaluxButton down,
    RabaluxButton up) {
    furi_check(level >= 1 && level <= levels);
    const bool from_top = levels - level < level - 1;
    Signal signals[MAX_SIGNALS];
    uint8_t count = append(signals, 0, from_top ? up : down, levels - 1);
    count = append(signals, count, from_top ? down : up, from_top ? levels - level : level - 1);
    if(!add(lamp, signals, count)) return false;
    start(lamp);
    return true;
}

bool rabalux_lamp_set_brightness(RabaluxLamp* lamp, uint8_t level) {
    return set_level(
        lamp, level, RABALUX_BRIGHTNESS_LEVELS, RabaluxButtonDimDown, RabaluxButtonDimUp);
}

bool rabalux_lamp_set_speed(RabaluxLamp* lamp, uint8_t level) {
    return set_level(
        lamp, level, RABALUX_SPEED_LEVELS, RabaluxButtonSpeedDown, RabaluxButtonSpeedUp);
}

bool rabalux_lamp_press(RabaluxLamp* lamp, RabaluxButton button) {
    furi_check(button < RABALUX_BUTTON_COUNT);
    return send_button(lamp, button, button == RabaluxButtonOn ? TX_ON_MS : TX_MS, TX_MIN_MS);
}

uint8_t rabalux_lamp_waiting(const RabaluxLamp* lamp) {
    return lamp->waiting;
}

void rabalux_lamp_stop(RabaluxLamp* lamp) {
    // What was cut off may not have arrived
    if(lamp->phase == PhaseSending || lamp->waiting) forget(lamp);
    if(lamp->phase == PhaseSending) end_phase(lamp);
    // In a pause between two signals
    if(lamp->has_radio) give_radio_back(lamp);
}

void rabalux_lamp_wait(RabaluxLamp* lamp) {
    furi_check(!lamp->timer);
    while(lamp->has_radio || lamp->waiting) {
        furi_delay_ms(5);
        rabalux_lamp_process(lamp);
    }
}

void rabalux_lamp_process(RabaluxLamp* lamp) {
    if(lamp->phase != PhaseIdle && furi_get_tick() - lamp->start >= lamp->duration) {
        end_phase(lamp);
    }
}
