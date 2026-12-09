#include "raylib.h"
#include "menu.h"
#include "songselect.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SONGS_DIR "songs"
#define SCREEN_W 1280
#define SCREEN_H 720
#define JUDGE_Y (SCREEN_H - 110.0f)
#define NOTE_W 200.0f
#define NOTE_H 14.0f
#define HIT_MARGIN 50.0f
#define SCROLL_SPEED 700.0f
#define WIN_PERFECT 0.050
#define WIN_OK 0.120
#define MAX_NOTES 4096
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
    /* Keep the whole bar on screen. */
    x = fminf(fmaxf(x, NOTE_W * 0.5f), SCREEN_W - NOTE_W * 0.5f);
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

/* Chart format (text, one entry per line, times in song seconds, x in 0..1280):
 *   song <audio file, relative to the chart>
 *   tap <time> <x>
 *   slide <time> <x>
 *   chain <start> <x> <end>
 * Other lines (bpm, beatoffset, title, # comments) are editor metadata. */
static char songPath[1024];
static char chartTitle[128];

static int CompareNotes(const void *a, const void *b)
{
    double ta = ((const Note *)a)->time, tb = ((const Note *)b)->time;
    return (ta > tb) - (ta < tb);
}

static int LoadChart(const char *path)
{
    char *text = LoadFileText(path);
    if (!text) return 0;

    char dir[512];
    snprintf(dir, sizeof dir, "%s", GetDirectoryPath(path));
    int noDir = dir[0] == '\0' || strcmp(dir, ".") == 0 || strcmp(dir, "./") == 0;

    noteCount = 0;
    songPath[0] = '\0';
    chartTitle[0] = '\0';
    char *line = text;
    while (line && *line) {
        char *end = strchr(line, '\n');
        if (end) *end = '\0';
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == ' ' || line[len - 1] == '\t')) line[--len] = '\0';

        double a, b;
        float x;
        if (sscanf(line, "tap %lf %f", &a, &x) == 2) AddNote(NOTE_TAP, x, a, 0);
        else if (sscanf(line, "slide %lf %f", &a, &x) == 2) AddNote(NOTE_SLIDE, x, a, 0);
        else if (sscanf(line, "chain %lf %f %lf", &a, &x, &b) == 3) AddNote(NOTE_CHAIN, x, a, b > a ? b : a);
        else if (strncmp(line, "title ", 6) == 0) snprintf(chartTitle, sizeof chartTitle, "%s", line + 6);
        else if (strncmp(line, "song ", 5) == 0) {
            const char *name = line + 5;
            while (*name == ' ') name++;
            if (noDir) snprintf(songPath, sizeof songPath, "%s", name);
            else snprintf(songPath, sizeof songPath, "%s/%s", dir, name);
        }
        line = end ? end + 1 : NULL;
    }
    UnloadFileText(text);
    qsort(notes, (size_t)noteCount, sizeof(Note), CompareNotes);
    return noteCount > 0;
}

static double LastNoteTime(void)
{
    double last = 0.0;
    for (int i = 0; i < noteCount; i++) {
        double t = notes[i].type == NOTE_CHAIN ? notes[i].endTime : notes[i].time;
        if (t > last) last = t;
    }
    return last;
}

static void ResetNotes(void)
{
    for (int i = 0; i < noteCount; i++) {
        notes[i].judge = JUDGE_NONE;
        notes[i].endJudge = JUDGE_NONE;
        notes[i].chain = CHAIN_WAITING_START;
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

/* --- Song playback --- */
static Music music;
static int hasMusic, musicStarted;
static double startTime;
static const double leadIn = 2.0;

static void LoadSong(void)
{
    if (hasMusic) { StopMusicStream(music); UnloadMusicStream(music); hasMusic = 0; }
    if (songPath[0] == '\0') return;
    music = LoadMusicStream(songPath);
    hasMusic = IsMusicValid(music);
    if (hasMusic) music.looping = false;
}

static void LoadChartOrDemo(const char *path)
{
    if (!LoadChart(path)) { BuildDemoChart(); songPath[0] = '\0'; }
    LoadSong();
}

static void StartPlay(void)
{
    ResetNotes();
    ResetScore();
    if (hasMusic) { StopMusicStream(music); music.looping = false; SeekMusicStream(music, 0.0f); }
    musicStarted = 0;
    startTime = GetTime() + leadIn;
}

/* Loop the middle of the loaded song while browsing the song list. */
static void StartPreview(void)
{
    if (!hasMusic) return;
    music.looping = true;
    PlayMusicStream(music);
    SeekMusicStream(music, GetMusicTimeLength(music) * 0.3f);
}

static void AddSongFromChart(const char *chartPath)
{
    if (!LoadChart(chartPath)) return;
    char title[128];
    if (chartTitle[0]) snprintf(title, sizeof title, "%s", chartTitle);
    else snprintf(title, sizeof title, "%s", GetFileName(GetDirectoryPath(chartPath)));
    SongSelectAdd(chartPath, title, noteCount, LastNoteTime());
}

static int ComparePaths(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

/* Songs live in songs/<name>/chart.txt. Android assets can't be listed, so
 * songs/index.txt (one folder name per line) is used as a fallback. */
static void ScanSongs(void)
{
    SongSelectInit(SCREEN_W, SCREEN_H);
    if (DirectoryExists(SONGS_DIR)) {
        FilePathList dirs = LoadDirectoryFiles(SONGS_DIR);
        qsort(dirs.paths, dirs.count, sizeof(char *), ComparePaths);
        for (unsigned int i = 0; i < dirs.count; i++) {
            if (!DirectoryExists(dirs.paths[i])) continue;
            const char *chart = TextFormat("%s/chart.txt", dirs.paths[i]);
            if (FileExists(chart)) AddSongFromChart(chart);
        }
        UnloadDirectoryFiles(dirs);
    }
    if (SongSelectCount() == 0) {
        char *index = LoadFileText(SONGS_DIR "/index.txt");
        if (index) {
            char *line = strtok(index, "\r\n");
            while (line) {
                if (line[0]) AddSongFromChart(TextFormat(SONGS_DIR "/%s/chart.txt", line));
                line = strtok(NULL, "\r\n");
            }
            UnloadFileText(index);
        }
    }
}

/* Song clock: GetTime() based for smoothness, gently pulled toward the audio position. */
static double SongTime(void)
{
    double now = GetTime() - startTime;
    if (!hasMusic) return now;
    UpdateMusicStream(music);
    if (!musicStarted) {
        if (now >= 0.0) { PlayMusicStream(music); musicStarted = 1; }
        return now;
    }
    if (IsMusicStreamPlaying(music)) {
        double drift = (double)GetMusicTimePlayed(music) - now;
        if (fabs(drift) > 0.25) startTime -= drift;
        else startTime -= drift * 0.02;
        now = GetTime() - startTime;
    }
    return now;
}

int main(int argc, char **argv)
{
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(SCREEN_W, SCREEN_H, "plainline");
    InitAudioDevice();
    SetTargetFPS(120);

    canvas = LoadRenderTexture(SCREEN_W, SCREEN_H);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);
    SetWindowMinSize(640, 360);

    SetExitKey(KEY_NULL);
    MenuInit(SCREEN_W, SCREEN_H);
    ScanSongs();
    double lastNoteTime = 0.0;
    int finished = 0;
    enum { SCREEN_MENU, SCREEN_SELECT, SCREEN_PLAY } screen = SCREEN_MENU;
    int previewIndex = -1;
    int quit = 0;
    int wasDown = 0;
    Vector2 lastPointer = { -100000.0f, -100000.0f };

    if (argc > 1) {
        LoadChartOrDemo(argv[1]);
        lastNoteTime = LastNoteTime();
        StartPlay();
        screen = SCREEN_PLAY;
    }

    while (!quit && !WindowShouldClose()) {
        if (IsFileDropped()) {
            FilePathList dropped = LoadDroppedFiles();
            if (dropped.count > 0) {
                LoadChartOrDemo(dropped.paths[0]);
                lastNoteTime = LastNoteTime();
                StartPlay();
                finished = 0;
                previewIndex = -1;
                screen = SCREEN_PLAY;
            }
            UnloadDroppedFiles(dropped);
        }

        UpdateViewport();

        if (screen != SCREEN_PLAY) {
            PollInput();
            int down = touchCount > 0;
            Vector2 pointer = down ? touchPos[0] : ToVirtual(GetMousePosition());
            if (down) lastPointer = pointer;
            int released = !down && wasDown;
            if (released) pointer = lastPointer;
            int pressed = down && touchNew[0];
            wasDown = down;

            if (screen == SCREEN_MENU) {
                MenuAction act = MenuUpdate(pointer, pressed, released);
                if (act == MENU_ACTION_PLAY) {
                    screen = SCREEN_SELECT;
                    previewIndex = -1;
                } else if (act == MENU_ACTION_QUIT || IsKeyPressed(KEY_ESCAPE)) {
                    quit = 1;
                }
            } else {
                if (SongSelectCount() > 0 && SongSelectCurrent() != previewIndex) {
                    previewIndex = SongSelectCurrent();
                    LoadChartOrDemo(SongSelectPath(previewIndex));
                    lastNoteTime = LastNoteTime();
                    StartPreview();
                }
                if (hasMusic) UpdateMusicStream(music);

                SelectAction act = SongSelectUpdate(pointer, pressed, released);
                if (act == SELECT_ACTION_PLAY) {
                    StartPlay();
                    finished = 0;
                    screen = SCREEN_PLAY;
                } else if (act == SELECT_ACTION_BACK) {
                    if (hasMusic) StopMusicStream(music);
                    screen = SCREEN_MENU;
                }
            }

            BeginTextureMode(canvas);
            if (screen == SCREEN_SELECT) SongSelectDraw();
            else MenuDraw();
            EndTextureMode();
        } else if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK)) {
            if (hasMusic) StopMusicStream(music);
            screen = SCREEN_SELECT;
            previewIndex = -1;
            wasDown = 1; /* ignore a touch that is still held */
        } else {
            if (IsKeyPressed(KEY_R)) { StartPlay(); finished = 0; }

            double now = SongTime();
            PollInput();

            if (!finished) {
                UpdateNotes(now);
                if (now > lastNoteTime + 1.5) finished = 1;
            } else if (touchCount > 0 && touchNew[0] && touchInView[0]) {
                if (hasMusic) StopMusicStream(music);
                screen = SCREEN_SELECT;
                previewIndex = -1;
                wasDown = 1;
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
                DrawText("Tap to continue  -  R to retry", SCREEN_W / 2 - MeasureText("Tap to continue  -  R to retry", 24) / 2, 520, 24, GRAY);
            }
            EndTextureMode();
        }

        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(canvas.texture,
                       (Rectangle){ 0, 0, (float)canvas.texture.width, -(float)canvas.texture.height },
                       (Rectangle){ viewOffset.x, viewOffset.y,
                                    (float)SCREEN_W * viewScale, (float)SCREEN_H * viewScale },
                       (Vector2){ 0, 0 }, 0.0f, WHITE);
        EndDrawing();
    }

    if (hasMusic) UnloadMusicStream(music);
    UnloadRenderTexture(canvas);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
