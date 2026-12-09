#include "raylib.h"
#include <math.h>
#include <stdio.h>

#define SCREEN_W 1280
#define SCREEN_H 720
#define JUDGE_Y (SCREEN_H - 110.0f)
#define NOTE_W 200.0f
#define NOTE_H 14.0f
#define HIT_MARGIN 50.0f
#define SCROLL_SPEED 700.0f
#define WIN_PERFECT 0.050
#define WIN_OK 0.120
#define MAX_NOTES 256
#define MAX_TOUCH 10
#define MAX_POPUPS 32

typedef enum { NOTE_TAP, NOTE_SLIDE, NOTE_CHAIN } NoteType;
typedef enum { JUDGE_NONE, JUDGE_PERFECT, JUDGE_OK, JUDGE_MISS } Judge;
typedef enum { CHAIN_WAITING_START, CHAIN_WAITING_END, CHAIN_COMPLETED, CHAIN_FAILED } ChainState;

typedef struct {
    NoteType type;
    float x;
    double time;
    double endTime;
    Judge judge;
    Judge endJudge;
    ChainState chain;
} Note;

typedef struct { float x; double t; Judge j; int tapStyle; } Popup;

static const Color COL_TAP   = { 0, 255, 255, 255 };
static const Color COL_SLIDE = { 255, 115, 178, 255 };
static const Color COL_CHAIN = { 255, 235, 4, 255 };

/* --- Fixed 16:9 virtual canvas, letterboxed onto any screen shape --- */
static RenderTexture2D canvas;
static float viewScale = 1.0f;
static Vector2 viewOffset = { 0.0f, 0.0f };

static void UpdateViewport(void)
{
    float sw = (float)GetScreenWidth();
    float sh = (float)GetScreenHeight();
    viewScale = fminf(sw / (float)SCREEN_W, sh / (float)SCREEN_H);
    if (viewScale <= 0.0f) viewScale = 1.0f;
    viewOffset.x = (sw - (float)SCREEN_W * viewScale) * 0.5f;
    viewOffset.y = (sh - (float)SCREEN_H * viewScale) * 0.5f;
}

/* Window-space point -> virtual-canvas space. */
static Vector2 ToVirtual(Vector2 p)
{
    return (Vector2){ (p.x - viewOffset.x) / viewScale, (p.y - viewOffset.y) / viewScale };
}

/* True when a window-space point lands inside the 16:9 area (not the bars). */
static int InView(Vector2 p)
{
    return p.x >= viewOffset.x && p.x <= viewOffset.x + (float)SCREEN_W * viewScale &&
           p.y >= viewOffset.y && p.y <= viewOffset.y + (float)SCREEN_H * viewScale;
}

static Note notes[MAX_NOTES];
static int noteCount;
static Popup popups[MAX_POPUPS];
static int popupHead;
static int combo, maxCombo, cntPerfect, cntOk, cntMiss;

static void AddNote(NoteType type, float x, double t, double endT)
{
    if (noteCount >= MAX_NOTES) return;
    notes[noteCount++] = (Note){ type, x, t, endT, JUDGE_NONE, JUDGE_NONE, CHAIN_WAITING_START };
}

static void BuildDemoChart(void)
{
    noteCount = 0;
    const double beat = 60.0 / 120.0;
    double t = 0.0;
    for (int bar = 0; bar < 16; bar++) {
        float baseX = 260.0f + (float)((bar * 3) % 8) * 110.0f;
        switch (bar % 4) {
        case 0:
            for (int i = 0; i < 4; i++) AddNote(NOTE_TAP, baseX + (i % 2) * 220.0f, t + i * beat, 0);
            break;
        case 1:
            AddNote(NOTE_TAP, baseX, t, 0);
            for (int i = 1; i < 4; i++) AddNote(NOTE_SLIDE, baseX + i * 70.0f, t + i * beat, 0);
            break;
        case 2:
            AddNote(NOTE_CHAIN, baseX, t, t + 2 * beat);
            AddNote(NOTE_TAP, SCREEN_W - baseX, t + beat, 0);
            AddNote(NOTE_TAP, baseX + 300.0f, t + 3 * beat, 0);
            break;
        default:
            AddNote(NOTE_CHAIN, baseX, t, t + 1.5 * beat);
            AddNote(NOTE_SLIDE, baseX + 150.0f, t + 2.5 * beat, 0);
            AddNote(NOTE_SLIDE, baseX + 300.0f, t + 3 * beat, 0);
            break;
        }
        t += 4 * beat;
    }
}

static void ResetScore(void)
{
    combo = maxCombo = cntPerfect = cntOk = cntMiss = 0;
    for (int i = 0; i < MAX_POPUPS; i++) popups[i].j = JUDGE_NONE;
}

static void Register(Judge j, float x, double now, int tapStyle)
{
    if (j == JUDGE_MISS) { cntMiss++; combo = 0; }
    else {
        if (j == JUDGE_PERFECT) cntPerfect++; else cntOk++;
        if (++combo > maxCombo) maxCombo = combo;
    }
    popups[popupHead] = (Popup){ x, now, j, tapStyle };
    popupHead = (popupHead + 1) % MAX_POPUPS;
}

static Judge JudgeOffset(double dt)
{
    dt = fabs(dt);
    if (dt <= WIN_PERFECT) return JUDGE_PERFECT;
    if (dt <= WIN_OK) return JUDGE_OK;
    return JUDGE_MISS;
}

static int OverNote(float px, float noteX)
{
    return fabsf(px - noteX) <= NOTE_W * 0.5f + HIT_MARGIN;
}

/* Input state: current touches plus which of them just started this frame. */
static Vector2 touchPos[MAX_TOUCH];
static int touchNew[MAX_TOUCH];
static int touchInView[MAX_TOUCH];
static int touchCount;
static int prevIds[MAX_TOUCH];
static int prevCount;

static void PollInput(void)
{
    int n = GetTouchPointCount();
    if (n > MAX_TOUCH) n = MAX_TOUCH;
    int ids[MAX_TOUCH];
    touchCount = 0;
    for (int i = 0; i < n; i++) {
        ids[i] = GetTouchPointId(i);
        Vector2 raw = GetTouchPosition(i);
        touchInView[i] = InView(raw);
        touchPos[i] = touchInView[i] ? ToVirtual(raw) : (Vector2){ -100000.0f, -100000.0f };
        int isNew = 1;
        for (int k = 0; k < prevCount; k++) if (prevIds[k] == ids[i]) { isNew = 0; break; }
        touchNew[i] = isNew;
        touchCount++;
    }
    if (touchCount == 0 && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        Vector2 raw = GetMousePosition();
        touchInView[0] = InView(raw);
        touchPos[0] = touchInView[0] ? ToVirtual(raw) : (Vector2){ -100000.0f, -100000.0f };
        touchNew[0] = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        touchCount = 1;
        ids[0] = -1;
    }
    for (int i = 0; i < touchCount; i++) prevIds[i] = ids[i];
    prevCount = touchCount;
}

static int AnyTouchOver(float noteX)
{
    for (int i = 0; i < touchCount; i++) if (OverNote(touchPos[i].x, noteX)) return 1;
    return 0;
}

static void UpdateNotes(double now)
{
    /* Each new tap is consumed by the closest-in-time pending tap-type target. */
    for (int ti = 0; ti < touchCount; ti++) {
        if (!touchNew[ti]) continue;
        int best = -1;
        double bestDt = 1e9;
        for (int i = 0; i < noteCount; i++) {
            Note *n = &notes[i];
            int tapTarget = (n->type == NOTE_TAP && n->judge == JUDGE_NONE) ||
                            (n->type == NOTE_CHAIN && n->chain == CHAIN_WAITING_START);
            if (!tapTarget || !OverNote(touchPos[ti].x, n->x)) continue;
            double dt = fabs(now - n->time);
            if (dt <= WIN_OK && dt < bestDt) { bestDt = dt; best = i; }
        }
        if (best < 0) continue;
        Note *n = &notes[best];
        Judge j = JudgeOffset(now - n->time);
        n->judge = j;
        if (n->type == NOTE_CHAIN) n->chain = CHAIN_WAITING_END;
        Register(j, n->x, now, 1);
    }

    for (int i = 0; i < noteCount; i++) {
        Note *n = &notes[i];
        double dt = now - n->time;

        if (n->type == NOTE_TAP) {
            if (n->judge == JUDGE_NONE && dt > WIN_OK) { n->judge = JUDGE_MISS; Register(JUDGE_MISS, n->x, now, 1); }
        } else if (n->type == NOTE_SLIDE) {
            if (n->judge != JUDGE_NONE) continue;
            if (dt >= -WIN_PERFECT && dt <= WIN_OK && AnyTouchOver(n->x)) {
                n->judge = JUDGE_OK;
                if (dt <= WIN_PERFECT) n->judge = JUDGE_PERFECT;
                Register(n->judge, n->x, now, 0);
            } else if (dt > WIN_OK) {
                n->judge = JUDGE_MISS; Register(JUDGE_MISS, n->x, now, 0);
            }
        } else {
            double edt = now - n->endTime;
            if (n->chain == CHAIN_WAITING_START && dt > WIN_OK) {
                n->judge = JUDGE_MISS; n->chain = CHAIN_FAILED;
                Register(JUDGE_MISS, n->x, now, 1);
            }
            if (n->chain == CHAIN_WAITING_END) {
                if (edt >= -WIN_PERFECT && edt <= WIN_OK && AnyTouchOver(n->x)) {
                    n->endJudge = edt <= WIN_PERFECT ? JUDGE_PERFECT : JUDGE_OK;
                    n->chain = CHAIN_COMPLETED;
                    Register(n->endJudge, n->x, now, 0);
                } else if (edt > WIN_OK) {
                    n->endJudge = JUDGE_MISS; n->chain = CHAIN_FAILED;
                    Register(JUDGE_MISS, n->x, now, 0);
                }
            }
            /* End of a failed chain counts as Miss once it passes the line. */
            if (n->chain == CHAIN_FAILED && n->endJudge == JUDGE_NONE && edt > WIN_OK) {
                n->endJudge = JUDGE_MISS;
                Register(JUDGE_MISS, n->x, now, 0);
            }
        }
    }
}

static float TimeToY(double t, double now)
{
    return JUDGE_Y - (float)((t - now) * SCROLL_SPEED);
}

static void DrawBar(float x, float y, Color c)
{
    DrawRectangleRounded((Rectangle){ x - NOTE_W * 0.5f, y - NOTE_H, NOTE_W, NOTE_H }, 0.5f, 4, c);
}

static void DrawNotes(double now)
{
    for (int i = noteCount - 1; i >= 0; i--) {
        Note *n = &notes[i];
        if (n->type == NOTE_CHAIN) {
            if (n->chain == CHAIN_COMPLETED || (n->chain == CHAIN_FAILED && n->endJudge != JUDGE_NONE)) continue;
            float ys = TimeToY(n->time, now);
            float ye = TimeToY(n->endTime, now);
            if (ye > SCREEN_H + 20 || ys < -40) continue;
            Color c = COL_CHAIN;
            if (n->chain == CHAIN_FAILED) c = Fade(GRAY, 0.6f);
            if (n->chain == CHAIN_WAITING_END) ys = JUDGE_Y;
            DrawRectangle((int)(n->x - 4), (int)ye, 8, (int)(ys - ye), Fade(c, 0.5f));
            DrawBar(n->x, ye, c);
            if (n->chain == CHAIN_WAITING_START || n->chain == CHAIN_FAILED) DrawBar(n->x, ys, c);
        } else {
            if (n->judge != JUDGE_NONE) continue;
            float y = TimeToY(n->time, now);
            if (y < -20 || y > SCREEN_H + 20) continue;
            DrawBar(n->x, y, n->type == NOTE_TAP ? COL_TAP : COL_SLIDE);
        }
    }
}

static void DrawPopups(double now)
{
    for (int i = 0; i < MAX_POPUPS; i++) {
        Popup *p = &popups[i];
        if (p->j == JUDGE_NONE) continue;
        float age = (float)(now - p->t);
        if (age > 0.5f || age < 0) continue;
        const char *txt;
        Color c;
        if (p->j == JUDGE_PERFECT) { txt = "Yay"; c = GOLD; }
        else if (p->j == JUDGE_OK) { txt = "Ok"; c = SKYBLUE; }
        else { txt = "Lost"; c = RED; }
        int w = MeasureText(txt, 28);
        DrawText(txt, (int)(p->x - w / 2), (int)(JUDGE_Y - 60 - age * 60), 28, Fade(c, 1.0f - age * 2));
    }
}

int main(void)
{
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(SCREEN_W, SCREEN_H, "plainline");
    SetTargetFPS(120);

    canvas = LoadRenderTexture(SCREEN_W, SCREEN_H);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);
    SetWindowMinSize(640, 360);

    BuildDemoChart();
    ResetScore();
    const double leadIn = 2.0;
    double startTime = GetTime() + leadIn;
    double lastNoteTime = notes[noteCount - 1].endTime > notes[noteCount - 1].time
                        ? notes[noteCount - 1].endTime : notes[noteCount - 1].time;
    int finished = 0;

    while (!WindowShouldClose()) {
        double now = GetTime() - startTime;
        UpdateViewport();
        PollInput();

        if (!finished) {
            UpdateNotes(now);
            if (now > lastNoteTime + 1.0) finished = 1;
        } else if (touchCount > 0 && touchNew[0] && touchInView[0]) {
            BuildDemoChart();
            ResetScore();
            startTime = GetTime() + leadIn;
            finished = 0;
        }

        BeginTextureMode(canvas);
        ClearBackground((Color){ 18, 18, 24, 255 });

        DrawRectangle(0, (int)JUDGE_Y - 2, SCREEN_W, 4, RAYWHITE);
        if (!finished) {
            DrawNotes(now);
            DrawPopups(now);
            for (int i = 0; i < touchCount; i++)
                DrawCircleV(touchPos[i], 20, Fade(WHITE, 0.15f));
            if (combo >= 2) {
                const char *c = TextFormat("%d", combo);
                DrawText(c, SCREEN_W / 2 - MeasureText(c, 48) / 2, 30, 48, Fade(WHITE, 0.8f));
            }
        } else {
            int total = cntPerfect + cntOk + cntMiss;
            double acc = total ? (cntPerfect + 0.5 * cntOk) * 100.0 / total : 0.0;
            DrawText("RESULT", SCREEN_W / 2 - MeasureText("RESULT", 60) / 2, 120, 60, RAYWHITE);
            DrawText(TextFormat("Yay  %d", cntPerfect), 480, 230, 32, GOLD);
            DrawText(TextFormat("Ok       %d", cntOk), 480, 275, 32, SKYBLUE);
            DrawText(TextFormat("Miss     %d", cntMiss), 480, 320, 32, RED);
            DrawText(TextFormat("Max Combo  %d", maxCombo), 480, 380, 32, RAYWHITE);
            DrawText(TextFormat("Accuracy   %.2f%%", acc), 480, 425, 32, RAYWHITE);
            DrawText("Tap to play again", SCREEN_W / 2 - MeasureText("Tap to play again", 24) / 2, 520, 24, GRAY);
        }
        EndTextureMode();

        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(canvas.texture,
                       (Rectangle){ 0, 0, (float)canvas.texture.width, -(float)canvas.texture.height },
                       (Rectangle){ viewOffset.x, viewOffset.y,
                                    (float)SCREEN_W * viewScale, (float)SCREEN_H * viewScale },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
        EndDrawing();
    }

    UnloadRenderTexture(canvas);
    CloseWindow();
    return 0;
}
