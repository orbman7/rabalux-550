// Example for lib/rabalux: an app that receives and shows the result with the lamp.
// It measures how strong the signals at 868.35 MHz are: green, yellow or red. Up turns the lamp on
// and Down turns it off. The app sends the colors either way.
//
// Only the radio thread uses the radio and the lamp. The other thread has the screen and the buttons.
#include <rabalux_lamp.h>

#include <furi_hal.h>
#include <gui/gui.h>
#include <lib/subghz/devices/cc1101_configs.h>

#define FREQUENCY 868350000
#define WINDOW_MS 2000 // Show the strongest signal of this time
#define MARGIN_DB 3 // A level must be passed by this much, so the color does not flicker

typedef struct {
    ViewPort* view_port;
    FuriSemaphore* exit;
    volatile bool running;
    volatile int rssi;
    volatile InputKey request; // InputKeyUp or InputKeyDown, InputKeyMAX for none
} App;

// ---- Radio thread ----

// Also called by the library after sending, so it must do the complete setup
static void radio_start(void* context) {
    UNUSED(context);
    furi_hal_subghz_reset();
    furi_hal_subghz_idle();
    furi_hal_subghz_load_custom_preset(subghz_device_cc1101_preset_ook_650khz_async_regs);
    furi_hal_subghz_set_frequency_and_path(FREQUENCY);
    furi_hal_subghz_rx();
    furi_delay_ms(5); // Until the signal strength is valid
}

// Also called by the library before sending
static void radio_stop(void* context) {
    UNUSED(context);
    furi_hal_subghz_idle();
    furi_hal_subghz_sleep();
}

static RabaluxLook choose_look(int rssi, RabaluxLook shown) {
    const int yellow = shown == RabaluxLookGreen ? -80 + MARGIN_DB : -80 - MARGIN_DB;
    const int red = shown == RabaluxLookRed ? -60 - MARGIN_DB : -60 + MARGIN_DB;
    if(rssi > red) return RabaluxLookRed;
    return rssi > yellow ? RabaluxLookYellow : RabaluxLookGreen;
}

// The other thread only asks, this one sends
static void handle_request(App* app, RabaluxLamp* lamp) {
    const InputKey request = app->request;
    if(request == InputKeyMAX) return;
    app->request = InputKeyMAX;
    if(request == InputKeyUp) rabalux_lamp_on(lamp);
    if(request == InputKeyDown) rabalux_lamp_off(lamp);
    rabalux_lamp_wait(lamp);
}

static int32_t radio_thread(void* context) {
    App* app = context;
    RabaluxLamp* lamp = rabalux_lamp_alloc(NULL);
    rabalux_lamp_set_radio(lamp, radio_stop, radio_start, app);
    RabaluxLook look = RabaluxLookGreen;
    radio_start(app);

    while(app->running) {
        int strongest = -128;
        for(int ms = 0; ms < WINDOW_MS && app->running; ms += 10) {
            strongest = MAX(strongest, (int)furi_hal_subghz_get_rssi());
            furi_delay_ms(10);
            handle_request(app, lamp);
        }
        if(!app->running) break;
        app->rssi = strongest;
        view_port_update(app->view_port);

        // If the look is new, this stops the radio, sends and starts the radio again
        look = choose_look(strongest, look);
        rabalux_lamp_show(lamp, look);
        rabalux_lamp_wait(lamp);
    }

    rabalux_lamp_free(lamp); // First the lamp,
    radio_stop(app); // then the receiver
    return 0;
}

// ---- Screen ----

static void draw_callback(Canvas* canvas, void* context) {
    App* app = context;
    char text[24];
    snprintf(text, sizeof(text), "Signals: %d dBm", app->rssi);
    canvas_draw_str(canvas, 4, 20, "868.35 MHz");
    canvas_draw_str(canvas, 4, 36, text);
    canvas_draw_str(canvas, 4, 52, "Lamp: Up = on, Down = off");
}

static void input_callback(InputEvent* event, void* context) {
    App* app = context;
    if(event->type != InputTypeShort) return;
    if(event->key == InputKeyBack) furi_semaphore_release(app->exit);
    if(event->key == InputKeyUp || event->key == InputKeyDown) app->request = event->key;
}

int32_t lamp_receiver_app(void* p) {
    UNUSED(p);
    App* app = malloc(sizeof(App));
    app->running = true;
    app->rssi = -128;
    app->request = InputKeyMAX;
    app->exit = furi_semaphore_alloc(1, 0);
    app->view_port = view_port_alloc();
    view_port_draw_callback_set(app->view_port, draw_callback, app);
    view_port_input_callback_set(app->view_port, input_callback, app);
    Gui* gui = furi_record_open(RECORD_GUI);
    gui_add_view_port(gui, app->view_port, GuiLayerFullscreen);

    FuriThread* thread = furi_thread_alloc_ex("LampRadio", 2048, radio_thread, app);
    furi_thread_start(thread);
    furi_semaphore_acquire(app->exit, FuriWaitForever);
    app->running = false;
    furi_thread_join(thread); // Waits until the last signal is sent
    furi_thread_free(thread);

    gui_remove_view_port(gui, app->view_port);
    furi_record_close(RECORD_GUI);
    view_port_free(app->view_port);
    furi_semaphore_free(app->exit);
    free(app);
    return 0;
}
