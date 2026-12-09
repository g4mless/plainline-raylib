#ifndef PLAINLINE_MENU_H
#define PLAINLINE_MENU_H

#include "raylib.h"

typedef enum { MENU_ACTION_NONE, MENU_ACTION_PLAY, MENU_ACTION_QUIT } MenuAction;

/* Coordinates are in the virtual canvas space (screenW x screenH). */
void MenuInit(int screenW, int screenH);
MenuAction MenuUpdate(Vector2 pointer, int pressed, int released);
void MenuDraw(void);

#endif
