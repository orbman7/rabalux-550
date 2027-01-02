// Example for lib/rabalux: choose what the lamp shows, in an app that does not receive
#include <rabalux_lamp.h>

#include <gui/gui.h>
#include <gui/modules/submenu.h>
#include <gui/view_dispatcher.h>

static void lamp_callback(void* context, RabaluxLampEvent event, RabaluxButton button) {
    UNUSED(button);
    Submenu* menu = context;
    if(event == RabaluxLampEventSending) submenu_set_header(menu, "Sending...");
    if(event == RabaluxLampEventSent) submenu_set_header(menu, "Lamp");
}

static void menu_callback(void* context, uint32_t look) {
    rabalux_lamp_show(context, look);
}

static void on_callback(void* context, uint32_t index) {
    UNUSED(index);
    rabalux_lamp_on(context);
}

static void off_callback(void* context, uint32_t index) {
    UNUSED(index);
    rabalux_lamp_off(context);
}

static uint32_t back_to_exit(void* context) {
    UNUSED(context);
    return VIEW_NONE;
}

int32_t lamp_display_app(void* p) {
    UNUSED(p);
    ViewDispatcher* view_dispatcher = view_dispatcher_alloc();
    Submenu* menu = submenu_alloc();
    RabaluxLamp* lamp = rabalux_lamp_alloc(view_dispatcher_get_event_loop(view_dispatcher));
    rabalux_lamp_set_callback(lamp, lamp_callback, menu);

    submenu_set_header(menu, "Lamp");
    submenu_add_item(menu, "Good: green", RabaluxLookGreen, menu_callback, lamp);
    submenu_add_item(menu, "Fair: yellow", RabaluxLookYellow, menu_callback, lamp);
    submenu_add_item(menu, "Bad: red", RabaluxLookRed, menu_callback, lamp);
    submenu_add_item(menu, "Alarm: blink", RabaluxLookBlink, menu_callback, lamp);
    submenu_add_item(menu, "Lamp on", RabaluxLookCount, on_callback, lamp);
    submenu_add_item(menu, "Lamp off", RabaluxLookCount + 1, off_callback, lamp);
    view_set_previous_callback(submenu_get_view(menu), back_to_exit);

    Gui* gui = furi_record_open(RECORD_GUI);
    view_dispatcher_add_view(view_dispatcher, 0, submenu_get_view(menu));
    view_dispatcher_attach_to_gui(view_dispatcher, gui, ViewDispatcherTypeFullscreen);
    view_dispatcher_switch_to_view(view_dispatcher, 0);
    view_dispatcher_run(view_dispatcher);

    rabalux_lamp_free(lamp); // Before the event loop of the view dispatcher
    view_dispatcher_remove_view(view_dispatcher, 0);
    submenu_free(menu);
    view_dispatcher_free(view_dispatcher);
    furi_record_close(RECORD_GUI);
    return 0;
}
