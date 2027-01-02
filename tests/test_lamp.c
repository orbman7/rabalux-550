// Runs on a computer with a simulated clock, timer and radio, see the README
#include "rabalux_lamp.h"
#include "rabalux_radio.h"

#include <stdio.h>

static int failures = 0;
#define CHECK(cond)                                        \
    do {                                                   \
        if(!(cond)) {                                      \
            printf("FAIL line %d: %s\n", __LINE__, #cond); \
            failures++;                                    \
        }                                                  \
    } while(0)

// ---- Simulated Flipper ----

struct FuriEventLoopTimer {
    FuriEventLoopTimerCallback callback;
    void* context;
    uint32_t due;
    bool running;
};

static uint32_t now = 0xFFFFF000; // Overflows during the test
static FuriEventLoopTimer timer;
static bool radio_on, radio_allowed = true;
static uint32_t radio_start;
static char
    record[400]; // Every signal as "button:ms ", radio callbacks as "[" and "]", error as "!"
static RabaluxLamp* lamp;

uint32_t furi_get_tick(void) {
    return now;
}

uint32_t furi_ms_to_ticks(uint32_t ms) {
    return ms;
}

void furi_delay_ms(uint32_t ms) {
    now += ms;
}

FuriEventLoopTimer* furi_event_loop_timer_alloc(
    FuriEventLoop* loop,
    FuriEventLoopTimerCallback callback,
    FuriEventLoopTimerType type,
    void* context) {
    (void)loop;
    (void)type;
    timer = (FuriEventLoopTimer){.callback = callback, .context = context};
    return &timer;
}

void furi_event_loop_timer_free(FuriEventLoopTimer* t) {
    t->running = false;
}

void furi_event_loop_timer_start(FuriEventLoopTimer* t, uint32_t interval) {
    CHECK(interval > 0);
    t->due = now + interval;
    t->running = true;
}

static void add_record(const char* text) {
    CHECK(strlen(record) + strlen(text) < sizeof(record));
    strncat(record, text, sizeof(record) - strlen(record) - 1);
}

bool rabalux_radio_start(RabaluxRadio* radio, uint32_t code) {
    CHECK(!radio_on);
    if(!radio_allowed) return false;
    radio->code = code;
    radio_on = true;
    radio_start = now;
    char text[20];
    snprintf(text, sizeof(text), "%u:", (unsigned)(code & 0xFF));
    add_record(text);
    return true;
}

void rabalux_radio_stop(void) {
    CHECK(radio_on);
    radio_on = false;
    char text[20];
    snprintf(text, sizeof(text), "%u ", (unsigned)(now - radio_start));
    add_record(text);
}

// ---- Helpers ----

static bool app_receives = true;
static bool add_in_stop, add_in_error;

static void stop_receiving(void* context) {
    CHECK(context == &app_receives);
    CHECK(app_receives && !radio_on && rabalux_lamp_has_radio(lamp));
    app_receives = false;
    add_record("[");
    if(add_in_stop) {
        add_in_stop = false;
        rabalux_lamp_press(lamp, RabaluxButtonMusic);
    }
}

static void start_receiving(void* context) {
    CHECK(context == &app_receives);
    CHECK(!app_receives && !radio_on && !rabalux_lamp_has_radio(lamp));
    app_receives = true;
    add_record("]");
}

static void callback(void* context, RabaluxLampEvent event, RabaluxButton button) {
    CHECK(context == &failures);
    (void)button;
    CHECK(radio_on == (event == RabaluxLampEventSending));
    CHECK(!app_receives && rabalux_lamp_has_radio(lamp));
    if(event == RabaluxLampEventError) add_record("!");
    if(event == RabaluxLampEventError && add_in_error) rabalux_lamp_on(lamp);
}

static bool with_loop;

static void run(uint32_t ms) {
    while(ms--) {
        now++;
        if(!with_loop) {
            rabalux_lamp_process(lamp);
        } else if(timer.running && timer.due == now) {
            timer.running = false;
            timer.callback(timer.context);
        }
    }
}

static void open_lamp(void) {
    record[0] = '\0';
    lamp = rabalux_lamp_alloc(with_loop ? (FuriEventLoop*)&timer : NULL);
    rabalux_lamp_set_callback(lamp, callback, &failures);
    rabalux_lamp_set_radio(lamp, stop_receiving, start_receiving, &app_receives);
}

static bool recorded(const char* expected) {
    const bool same = !strcmp(record, expected);
    if(!same) printf("got \"%s\", expected \"%s\"\n", record, expected);
    record[0] = '\0';
    return same;
}

// ---- Tests ----

static void test_show(void) {
    open_lamp();
    CHECK(rabalux_lamp_show(lamp, RabaluxLookGreen));
    run(5000);
    CHECK(recorded("[14:210 ]")); // Never turns the lamp on

    CHECK(rabalux_lamp_show(lamp, RabaluxLookGreen));
    run(5000);
    CHECK(recorded("")); // Unchanged

    run(RABALUX_REPEAT_MS);
    CHECK(rabalux_lamp_show(lamp, RabaluxLookGreen));
    run(5000);
    CHECK(recorded("[14:210 ]")); // Repeated

    CHECK(rabalux_lamp_show(lamp, RabaluxLookBlink));
    run(5000);
    CHECK(recorded("[13:210 11:210 ]"));

    // Off and on by the app, every call sends, and the look follows
    CHECK(rabalux_lamp_off(lamp));
    CHECK(rabalux_lamp_off(lamp));
    run(5000);
    CHECK(recorded("[3:210 3:210 ]"));
    CHECK(rabalux_lamp_show(lamp, RabaluxLookBlink)); // Sent to a lamp that is off, too
    run(5000);
    CHECK(recorded("[13:210 11:210 ]"));
    CHECK(rabalux_lamp_on(lamp));
    CHECK(rabalux_lamp_show(lamp, RabaluxLookRed));
    run(5000);
    CHECK(recorded("[1:2500 13:210 ]"));

    // A button makes the look unknown
    CHECK(rabalux_lamp_press(lamp, RabaluxButtonModeUp));
    run(5000);
    CHECK(rabalux_lamp_show(lamp, RabaluxLookRed));
    run(5000);
    CHECK(recorded("[5:500 ][13:210 ]"));
    rabalux_lamp_free(lamp);
}

// Every look must end in its mode
static void test_looks(void) {
    open_lamp();
    rabalux_lamp_on(lamp);
    run(5000);
    for(int look = RabaluxLookRed; look <= RABALUX_MODES; look++) {
        record[0] = '\0';
        CHECK(rabalux_lamp_show(lamp, look));
        run(5000);
        int mode = 0;
        for(const char* text = record + 1; *text != ']'; text = strchr(text, ' ') + 1) {
            const int button = atoi(text) - 1;
            if(button == RabaluxButtonModeUp) {
                mode = mode % RABALUX_MODES + 1;
            } else if(button == RabaluxButtonModeDown) {
                mode = mode > 1 ? mode - 1 : RABALUX_MODES;
            } else if(button == RabaluxButtonPink) {
                mode = 10;
            } else if(button == RabaluxButtonPurple) {
                mode = 11;
            } else {
                CHECK(button >= RabaluxButtonRed);
                mode = button - RabaluxButtonRed + 1;
            }
        }
        CHECK(mode == look);
    }
    record[0] = '\0';
    rabalux_lamp_show(lamp, RabaluxLookAuto);
    run(5000);
    CHECK(recorded("[8:210 ]"));
    rabalux_lamp_free(lamp);
}

// From every possible level
static void test_levels(void) {
    open_lamp();
    for(int speed = 0; speed < 2; speed++) {
        const int levels = speed ? RABALUX_SPEED_LEVELS : RABALUX_BRIGHTNESS_LEVELS;
        const int up = speed ? RabaluxButtonSpeedUp : RabaluxButtonDimUp;
        for(int first = 1; first <= levels; first++) {
            for(int wanted = 1; wanted <= levels; wanted++) {
                record[0] = '\0';
                CHECK(
                    speed ? rabalux_lamp_set_speed(lamp, wanted) :
                            rabalux_lamp_set_brightness(lamp, wanted));
                run(10000);
                int level = first;
                for(const char* text = record + 1; *text != ']'; text = strchr(text, ' ') + 1) {
                    level += atoi(text) - 1 == up ? 1 : -1;
                    if(level < 1) level = 1;
                    if(level > levels) level = levels;
                }
                CHECK(level == wanted);
            }
        }
    }
    rabalux_lamp_free(lamp);
}

static void test_press(void) {
    open_lamp();
    rabalux_lamp_press(lamp, RabaluxButtonOn);
    run(5000);
    CHECK(recorded("[1:2500 ]"));

    // The next press shortens the signal, but not below the minimum
    rabalux_lamp_press(lamp, RabaluxButtonRed);
    run(100);
    rabalux_lamp_press(lamp, RabaluxButtonGreen);
    run(700);
    CHECK(rabalux_lamp_waiting(lamp) == 0);
    rabalux_lamp_press(lamp, RabaluxButtonRed);
    run(5000);
    CHECK(recorded("[13:210 14:291 13:500 ]"));

    // In the pause after the End
    rabalux_lamp_press(lamp, RabaluxButtonRed);
    run(600);
    rabalux_lamp_press(lamp, RabaluxButtonRed);
    CHECK(!radio_on);
    run(5000);
    CHECK(recorded("[13:500 ][13:500 ]"));
    rabalux_lamp_free(lamp);
}

static void test_queue_full(void) {
    open_lamp();
    int added = 0;
    while(rabalux_lamp_press(lamp, RabaluxButtonDimUp))
        added++;
    CHECK(added == 17); // One is being sent
    CHECK(!rabalux_lamp_show(lamp, RabaluxLookRed));
    run(20000);
    record[0] = '\0';
    CHECK(rabalux_lamp_show(lamp, RabaluxLookRed)); // Was not taken for shown
    run(5000);
    CHECK(recorded("[13:210 ]"));
    rabalux_lamp_free(lamp);
}

static void test_stop(void) {
    open_lamp();
    rabalux_lamp_on(lamp);
    rabalux_lamp_show(lamp, RabaluxLookRed);
    run(100);
    rabalux_lamp_stop(lamp); // While sending
    CHECK(!radio_on);
    rabalux_lamp_on(lamp);
    CHECK(rabalux_lamp_show(lamp, RabaluxLookRed));
    run(2800);
    rabalux_lamp_stop(lamp); // In the pause between two signals
    run(5000);
    CHECK(recorded("[1:100 ][1:2500 ]"));
    rabalux_lamp_stop(lamp); // Idle
    CHECK(recorded(""));

    rabalux_lamp_show(lamp, RabaluxLookRed);
    run(10);
    rabalux_lamp_free(lamp);
    CHECK(!radio_on);
    CHECK(recorded("[13:10 ]"));
    CHECK(app_receives); // The app always gets the radio back
}

// Only without an event loop
static void test_wait(void) {
    open_lamp();
    rabalux_lamp_wait(lamp); // Nothing to do
    CHECK(recorded(""));
    rabalux_lamp_show(lamp, RabaluxLookRed);
    rabalux_lamp_wait(lamp);
    CHECK(app_receives);
    rabalux_lamp_show(lamp, RabaluxLookGreen); // Still in the pause after Red
    CHECK(recorded("[13:210 ]"));
    rabalux_lamp_wait(lamp);
    CHECK(app_receives);
    CHECK(recorded("[14:210 ]"));
    rabalux_lamp_free(lamp);

    // An app that does not receive needs no radio callbacks
    lamp = rabalux_lamp_alloc(NULL);
    rabalux_lamp_off(lamp);
    rabalux_lamp_wait(lamp);
    CHECK(recorded("3:210 "));
    rabalux_lamp_free(lamp);
}

static void test_callback_adds(void) {
    open_lamp();
    add_in_stop = true;
    rabalux_lamp_press(lamp, RabaluxButtonRed);
    run(5000);
    CHECK(recorded("[13:210 2:500 ]"));

    radio_allowed = false;
    CHECK(rabalux_lamp_show(lamp, RabaluxLookRed));
    CHECK(recorded("[!]"));
    run(5000);
    add_in_error = true; // Tries again after a pause, not at once
    rabalux_lamp_on(lamp);
    CHECK(recorded("[!"
                   "]"));
    run(300);
    CHECK(recorded("[!]"));
    add_in_error = false;
    run(300);
    radio_allowed = true;
    run(5000);
    record[0] = '\0';
    CHECK(rabalux_lamp_show(lamp, RabaluxLookRed));
    run(5000);
    CHECK(recorded("[13:210 ]"));
    rabalux_lamp_free(lamp);
}

int main(void) {
    for(int i = 0; i < 2; i++) {
        with_loop = i;
        test_show();
        test_looks();
        test_levels();
        test_press();
        test_queue_full();
        test_stop();
        test_callback_adds();
    }
    with_loop = false;
    test_wait();
    printf(failures ? "%d FAILED\n" : "all tests passed\n", failures);
    return failures != 0;
}
