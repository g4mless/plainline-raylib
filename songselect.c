#include "songselect.h"
#include <math.h>
#include <stdio.h>

#define MAX_SONGS 128
#define LIST_X 60.0f
#define LIST_Y 130.0f
#define LIST_W 640.0f
#define CARD_H 84.0f
#define CARD_GAP 12.0f
#define DRAG_START 12.0f

typedef struct {
    char path[512];
    char title[128];
    int noteCount;
    double length;
} SongEntry;

enum { TARGET_NONE, TARGET_PLAY, TARGET_BACK };

static SongEntry songs[MAX_SONGS];
static int songCount;
static int scrW, scrH;
static int current;
static float scroll, scrollTarget;
static int pressing, dragging, pressTarget;
static Vector2 pressPos;
static float pressScroll;
static Rectangle playBtn, backBtn, listArea;

void SongSelectInit(int screenW, int screenH)
{
    scrW = screenW;
    scrH = screenH;
    songCount = 0;
    current = 0;
    scroll = scrollTarget = 0.0f;
    pressing = dragging = 0;
    listArea = (Rectangle){ LIST_X, LIST_Y, LIST_W, screenH - LIST_Y - 30.0f };
    backBtn = (Rectangle){ LIST_X, 38.0f, 120.0f, 52.0f };
    playBtn = (Rectangle){ 760.0f, screenH - 170.0f, 460.0f, 80.0f };
}

void SongSelectAdd(const char *chartPath, const char *title, int noteCount, double length)
{
    if (songCount >= MAX_SONGS) return;
    SongEntry *s = &songs[songCount++];
    snprintf(s->path, sizeof s->path, "%s", chartPath);
    snprintf(s->title, sizeof s->title, "%s", title);
    s->noteCount = noteCount;
    s->length = length;
}

int SongSelectCount(void) { return songCount; }
int SongSelectCurrent(void) { return current; }
const char *SongSelectPath(int index) { return songs[index].path; }

static float MaxScroll(void)
{
    float total = songCount * (CARD_H + CARD_GAP) - CARD_GAP;
    float m = total - listArea.height;
    return m > 0.0f ? m : 0.0f;
}

static Rectangle CardRect(int i)
{
    return (Rectangle){ LIST_X, LIST_Y + i * (CARD_H + CARD_GAP) - scroll, LIST_W, CARD_H };
}

static int CardAt(Vector2 p)
{
    if (!CheckCollisionPointRec(p, listArea)) return -1;
    for (int i = 0; i < songCount; i++)
        if (CheckCollisionPointRec(p, CardRect(i))) return i;
    return -1;
}

static void EnsureVisible(int i)
{
    float top = i * (CARD_H + CARD_GAP);
    if (top < scrollTarget) scrollTarget = top;
    if (top + CARD_H > scrollTarget + listArea.height) scrollTarget = top + CARD_H - listArea.height;
}

SelectAction SongSelectUpdate(Vector2 pointer, int pressed, int released)
{
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) || IsKeyPressed(KEY_BACK))
        return SELECT_ACTION_BACK;
    if (songCount > 0) {
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) { current = (current + 1) % songCount; EnsureVisible(current); }
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) { current = (current + songCount - 1) % songCount; EnsureVisible(current); }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) return SELECT_ACTION_PLAY;
    }

    float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) scrollTarget -= wheel * 60.0f;

    if (pressed) {
        pressing = 1;
        dragging = 0;
        pressPos = pointer;
        pressScroll = scrollTarget;
        pressTarget = CheckCollisionPointRec(pointer, playBtn) ? TARGET_PLAY
                    : CheckCollisionPointRec(pointer, backBtn) ? TARGET_BACK : TARGET_NONE;
    }
    if (pressing && !released) {
        if (!dragging && fabsf(pointer.y - pressPos.y) > DRAG_START && CheckCollisionPointRec(pressPos, listArea))
            dragging = 1;
        if (dragging) scrollTarget = pressScroll - (pointer.y - pressPos.y);
    }

    float maxScroll = MaxScroll();
    if (scrollTarget < 0.0f) scrollTarget = 0.0f;
    if (scrollTarget > maxScroll) scrollTarget = maxScroll;
    if (dragging) scroll = scrollTarget;
    else scroll += (scrollTarget - scroll) * fminf(1.0f, GetFrameTime() * 15.0f);

    if (released && pressing) {
        int wasDragging = dragging;
        pressing = dragging = 0;
        if (!wasDragging) {
            if (pressTarget == TARGET_PLAY && CheckCollisionPointRec(pointer, playBtn) && songCount > 0)
                return SELECT_ACTION_PLAY;
            if (pressTarget == TARGET_BACK && CheckCollisionPointRec(pointer, backBtn))
                return SELECT_ACTION_BACK;
            int c = CardAt(pressPos);
            if (c >= 0 && c == CardAt(pointer)) {
                if (c == current) return SELECT_ACTION_PLAY;
                current = c;
            }
        }
    }
    return SELECT_ACTION_NONE;
}

static void DrawButton(Rectangle r, const char *label, int fs, int enabled, int down)
{
    Color c = enabled ? RAYWHITE : Fade(RAYWHITE, 0.25f);
    if (down) DrawRectangleRounded(r, 0.3f, 6, Fade(RAYWHITE, 0.15f));
    DrawRectangleRoundedLinesEx(r, 0.3f, 6, 3.0f, c);
    int w = MeasureText(label, fs);
    DrawText(label, (int)(r.x + (r.width - w) * 0.5f), (int)(r.y + (r.height - fs) * 0.5f), fs, c);
}

static const char *FormatLength(double s)
{
    int t = (int)(s + 0.5);
    return TextFormat("%d:%02d", t / 60, t % 60);
}

void SongSelectDraw(void)
{
    ClearBackground((Color){ 18, 18, 24, 255 });

    int backDown = pressing && !dragging && pressTarget == TARGET_BACK;
    DrawButton(backBtn, "BACK", 24, 1, backDown);
    DrawText("SELECT SONG", (int)(backBtn.x + backBtn.width + 30), 44, 44, RAYWHITE);

    if (songCount == 0) {
        DrawText("No songs found.", (int)LIST_X, (int)LIST_Y + 20, 32, GRAY);
        DrawText("Put songs/<name>/chart.txt + audio next to game.exe", (int)LIST_X, (int)LIST_Y + 64, 20, GRAY);
        return;
    }

    BeginScissorMode((int)listArea.x - 4, (int)listArea.y, (int)listArea.width + 8, (int)listArea.height);
    for (int i = 0; i < songCount; i++) {
        Rectangle r = CardRect(i);
        if (r.y + r.height < listArea.y || r.y > listArea.y + listArea.height) continue;
        int sel = i == current;
        if (sel) DrawRectangleRounded(r, 0.2f, 6, Fade(RAYWHITE, 0.08f));
        DrawRectangleRoundedLinesEx(r, 0.2f, 6, sel ? 3.0f : 2.0f, sel ? RAYWHITE : Fade(RAYWHITE, 0.3f));
        if (sel) DrawRectangle((int)r.x + 14, (int)r.y + 18, 6, (int)r.height - 36, (Color){ 0, 255, 255, 255 });
        DrawText(songs[i].title, (int)r.x + 36, (int)r.y + 14, 30, sel ? RAYWHITE : Fade(RAYWHITE, 0.6f));
        DrawText(TextFormat("%d notes  -  %s", songs[i].noteCount, FormatLength(songs[i].length)),
                 (int)r.x + 36, (int)r.y + 52, 20, GRAY);
    }
    EndScissorMode();

    float maxScroll = MaxScroll();
    if (maxScroll > 0.0f) {
        float h = listArea.height * listArea.height / (listArea.height + maxScroll);
        float y = listArea.y + (listArea.height - h) * (scroll / maxScroll);
        DrawRectangleRounded((Rectangle){ LIST_X + LIST_W + 12, y, 5, h }, 1.0f, 4, Fade(RAYWHITE, 0.3f));
    }

    const SongEntry *s = &songs[current];
    float px = playBtn.x;
    DrawText(s->title, (int)px, 150, 44, RAYWHITE);
    DrawRectangle((int)px, 206, MeasureText(s->title, 44), 4, Fade(RAYWHITE, 0.6f));
    DrawText(TextFormat("Notes   %d", s->noteCount), (int)px, 250, 26, GRAY);
    DrawText(TextFormat("Length  %s", FormatLength(s->length)), (int)px, 290, 26, GRAY);
    const Color cols[3] = { { 0, 255, 255, 255 }, { 255, 115, 178, 255 }, { 255, 235, 4, 255 } };
    for (int i = 0; i < 3; i++)
        DrawRectangleRounded((Rectangle){ px + i * 150.0f, 360, 130, 12 }, 0.5f, 4, cols[i]);

    int playDown = pressing && !dragging && pressTarget == TARGET_PLAY;
    DrawButton(playBtn, "PLAY", 36, 1, playDown);
}
