/* ui_preview: render every screen of the UI as ASCII art, to review layouts without hardware.
 *   make -C tools bin/ui_preview && tools/bin/ui_preview            (all screens)
 *   tools/bin/ui_preview weigh|pour|pour_armed|espresso|menu|done   (one screen) */
#include <stdio.h>
#include <string.h>
#include "scale_ui.h"

static void dump(const char *title, const scale_ui_model_t *m)
{
    scale_fb_t fb; scale_ui_render(&fb, m);
    printf("== %s ==\n", title);
    for (int y = 0; y < GFX_H; y++) {
        for (int x = 0; x < GFX_W; x++) putchar(scale_fb_get(&fb, x, y) ? '#' : '.');
        putchar('\n');
    }
    putchar('\n');
}

int main(int argc, char **argv)
{
    const char *only = argc > 1 ? argv[1] : NULL;
    scale_ui_model_t m; memset(&m, 0, sizeof m);
    m.battery_pct = 72; m.ble_connected = true; m.auto_start = true;

    m.mode = SCALE_MODE_WEIGH; m.shown_cg = 24680;
    if (!only || !strcmp(only, "weigh")) dump("weigh", &m);

    m.mode = SCALE_MODE_POUR_OVER; m.state = SCALE_BREW_ARMED; m.shown_cg = 0;
    if (!only || !strcmp(only, "pour_armed")) dump("pour-over, armed", &m);

    m.state = SCALE_BREW_RUNNING; m.shown_cg = 14520; m.elapsed_ms = 62000; m.flow_cg_s = 330;
    if (!only || !strcmp(only, "pour")) dump("pour-over, running", &m);

    m.mode = SCALE_MODE_ESPRESSO; m.dose_cg = 1800; m.shown_cg = 3640; m.elapsed_ms = 27000; m.flow_cg_s = 140;
    if (!only || !strcmp(only, "espresso")) dump("espresso, running", &m);

    m.state = SCALE_BREW_STOPPED;
    if (!only || !strcmp(only, "done")) dump("espresso, done", &m);

    m.in_menu = true; m.menu_item = SCALE_MENU_AUTO_OFF; strcpy(m.menu_value, "5 MIN");
    if (!only || !strcmp(only, "menu")) dump("settings", &m);
    return 0;
}
