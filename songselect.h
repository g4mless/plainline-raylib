#ifndef PLAINLINE_SONGSELECT_H
#define PLAINLINE_SONGSELECT_H

#include "raylib.h"

typedef enum { SELECT_ACTION_NONE, SELECT_ACTION_PLAY, SELECT_ACTION_BACK } SelectAction;

/* Coordinates are in the virtual canvas space (screenW x screenH). */
void SongSelectInit(int screenW, int screenH);
void SongSelectAdd(const char *chartPath, const char *title, int noteCount, double length);
int SongSelectCount(void);
int SongSelectCurrent(void);
const char *SongSelectPath(int index);
SelectAction SongSelectUpdate(Vector2 pointer, int pressed, int released);
void SongSelectDraw(void);

#endif
