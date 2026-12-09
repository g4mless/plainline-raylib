#include "menu.h"
#include <math.h>

static int menuW, menuH;
static int armed;

void MenuInit(int screenW, int screenH)
{
    menuW = screenW;
    menuH = screenH;
    armed = 0;
}

MenuAction MenuUpdate(Vector2 pointer, int pressed, int released)
{
    (void)pointer;

    /* Tap anywhere: arm on press, play on the matching release. */
    if (pressed) armed = 1;
    if (released) {
        int wasArmed = armed;
        armed = 0;
        if (wasArmed) return MENU_ACTION_PLAY;
    }
    return MENU_ACTION_NONE;
}

void MenuDraw(void)
{
    double t = GetTime();
    ClearBackground((Color){ 18, 18, 24, 255 });

    const char *title = "PlainLine";
    int ts = 96;
    int tw = MeasureText(title, ts);
    float ty = menuH * 0.22f + sinf((float)t * 2.0f) * 6.0f;
    DrawText(title, (menuW - tw) / 2, (int)ty, ts, RAYWHITE);
    DrawRectangle((menuW - tw) / 2, (int)ty + ts + 8, tw, 4, Fade(RAYWHITE, 0.6f));

    const char *hint = "Tap anywhere to Start";
    float pulse = 0.5f + 0.5f * sinf((float)t * 3.0f);
    Color hintColor = Fade(GRAY, 0.6f + 0.4f * pulse);
    DrawText(hint, (menuW - MeasureText(hint, 20)) / 2, menuH - 50, 20, hintColor);
}
