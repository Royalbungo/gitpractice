/*
 * 圖形化小恐龍遊戲（raylib 版）
 * 編譯：make        執行：./dino_graphic
 * 操作：空白鍵 / W / ↑ 跳躍，S / ↓ 蹲下，Q 結束，R 重新開始
 */
#include "raylib.h"
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <time.h>

#define SCREEN_W 800
#define SCREEN_H 400
#define GROUND_Y 330
#define DINO_X 80
#define MAX_OBS 16

typedef struct {
    float x;
    int type;      /* 0 小仙人掌 1 高仙人掌 2 鳥 */
    float y;       /* 頂端 */
    int w, h;
    float flap;    /* 鳥翅膀動畫相位 */
} Obstacle;

typedef struct {
    float x, y, scale;
} Cloud;

static const Color SKY        = { 135, 206, 235, 255 };
static const Color DINO_BODY  = { 83, 140, 71, 255 };
static const Color DINO_DARK  = { 62, 105, 52, 255 };
static const Color DINO_BELLY = { 133, 180, 110, 255 };
static const Color CACTUS     = { 46, 125, 50, 255 };
static const Color CACTUS_DK  = { 27, 94, 32, 255 };
static const Color BIRD_BODY  = { 96, 96, 108, 255 };
static const Color BIRD_WING  = { 70, 70, 82, 255 };
static const Color GROUND_BG  = { 222, 196, 150, 255 };
static const Color GROUND_LN  = { 120, 90, 60, 255 };

/* ---------------- 繪製 ---------------- */

static void DrawDino(float jumpY, bool ducking, float runPhase, bool grounded) {
    float feetY = GROUND_Y - jumpY;
    int x = DINO_X;

    if (ducking) {
        /* 蹲下：身體壓扁、往前伸 */
        DrawRectangle(x - 10, feetY - 26, 60, 18, DINO_BODY);
        DrawRectangle(x + 44, feetY - 34, 36, 22, DINO_BODY);
        DrawRectangle(x + 70, feetY - 30, 6, 6, WHITE);
        DrawRectangle(x + 72, feetY - 28, 3, 3, BLACK);
        DrawRectangle(x + 44, feetY - 20, 10, 5, DINO_DARK); /* 手臂 */
        int p = (int)(runPhase * 2) % 2;
        DrawRectangle(x + 2, feetY - 8, 8, (grounded && p) ? 8 : 5, DINO_DARK);
        DrawRectangle(x + 20, feetY - 8, 8, (grounded && !p) ? 8 : 5, DINO_DARK);
        return;
    }

    /* 站立／奔跑 */
    DrawRectangle(x - 16, feetY - 56, 18, 12, DINO_BODY);   /* 尾巴 */
    DrawRectangle(x, feetY - 62, 34, 40, DINO_BODY);        /* 身體 */
    DrawRectangle(x + 6, feetY - 50, 20, 24, DINO_BELLY);   /* 肚皮 */
    DrawRectangle(x + 12, feetY - 92, 42, 32, DINO_BODY);   /* 頭 */
    DrawRectangle(x + 44, feetY - 86, 7, 7, WHITE);         /* 眼白 */
    DrawRectangle(x + 46, feetY - 84, 3, 3, BLACK);         /* 瞳孔 */
    DrawRectangle(x + 30, feetY - 46, 12, 6, DINO_BODY);    /* 小手 */
    DrawRectangle(x + 12, feetY - 66, 10, 4, DINO_DARK);    /* 背紋 */

    int p = (int)(runPhase * 2) % 2;
    if (grounded) { /* 奔跑：兩腳交替 */
        DrawRectangle(x + 4, feetY - 22, 9, p ? 22 : 14, DINO_BODY);
        DrawRectangle(x + 22, feetY - 22, 9, p ? 14 : 22, DINO_BODY);
    } else {        /* 跳躍：雙腳收攏 */
        DrawRectangle(x + 4, feetY - 22, 9, 16, DINO_BODY);
        DrawRectangle(x + 22, feetY - 22, 9, 16, DINO_BODY);
    }
}

static void DrawCactus(float x, int type) {
    float g = GROUND_Y;
    if (type == 0) { /* 小仙人掌 */
        DrawRectangle(x + 8, g - 40, 12, 40, CACTUS);
        DrawRectangle(x, g - 30, 8, 6, CACTUS);
        DrawRectangle(x, g - 30, 5, 14, CACTUS_DK);
        DrawRectangle(x + 20, g - 26, 8, 6, CACTUS);
        DrawRectangle(x + 23, g - 26, 5, 12, CACTUS_DK);
    } else {         /* 高仙人掌 */
        DrawRectangle(x + 9, g - 60, 14, 60, CACTUS);
        DrawRectangle(x, g - 48, 9, 6, CACTUS);
        DrawRectangle(x, g - 48, 5, 20, CACTUS_DK);
        DrawRectangle(x + 23, g - 42, 9, 6, CACTUS);
        DrawRectangle(x + 27, g - 42, 5, 16, CACTUS_DK);
    }
}

static void DrawBird(float x, float y, float flap) {
    /* 身體（朝左飛） */
    DrawEllipse(x + 25, y + 14, 20, 10, BIRD_BODY);
    /* 喙 */
    DrawTriangle((Vector2){ x + 6, y + 10 }, (Vector2){ x - 4, y + 14 },
                 (Vector2){ x + 6, y + 18 }, ORANGE);
    /* 眼睛 */
    DrawRectangle((int)(x + 12), (int)(y + 9), 4, 4, BLACK);
    /* 翅膀（上下拍動） */
    float wy = sinf(flap) * 12.0f;
    DrawTriangle((Vector2){ x + 25, y + 8 },
                 (Vector2){ x + 38, y - 8 + wy },
                 (Vector2){ x + 15, y + 4 }, BIRD_WING);
}

static void DrawBackground(const Cloud *clouds, float scroll) {
    /* 太陽 */
    DrawCircle(700, 70, 32, (Color){ 255, 214, 90, 255 });
    /* 雲（緩慢視差） */
    for (int i = 0; i < 3; i++) {
        const Cloud *c = &clouds[i];
        float cx = fmodf(c->x - scroll * 0.15f, (float)SCREEN_W + 200) - 100;
        if (cx < -100) cx += (float)SCREEN_W + 200;
        Color wc = (Color){ 255, 255, 255, 200 };
        DrawEllipse((int)cx, (int)c->y, (int)(30 * c->scale), (int)(12 * c->scale), wc);
        DrawEllipse((int)(cx + 20 * c->scale), (int)(c->y - 6), (int)(22 * c->scale), (int)(10 * c->scale), wc);
        DrawEllipse((int)(cx - 20 * c->scale), (int)(c->y + 2), (int)(18 * c->scale), (int)(9 * c->scale), wc);
    }
}

static void DrawGround(float scroll) {
    DrawRectangle(0, GROUND_Y, SCREEN_W, SCREEN_H - GROUND_Y, GROUND_BG);
    DrawRectangle(0, GROUND_Y, SCREEN_W, 3, GROUND_LN);
    /* 滾動的小石子 */
    for (int i = 0; i < 12; i++) {
        float px = fmodf(i * 73.0f - scroll, (float)SCREEN_W + 40) - 20;
        if (px < -20) px += (float)SCREEN_W + 40;
        DrawRectangle((int)px, GROUND_Y + 12 + (i % 3) * 10, 6, 3, GROUND_LN);
    }
}

/* ---------------- 主程式 ---------------- */

typedef enum { STATE_READY, STATE_PLAYING, STATE_OVER } GameState;

int main(void) {
    InitWindow(SCREEN_W, SCREEN_H, "小恐龍遊戲");
    InitAudioDevice();
    SetTargetFPS(60);
    srand((unsigned)time(NULL));

    Sound jumpSfx = { 0 }, hitSfx = { 0 };
    /* 用程式產生簡單音效（跳躍：上升嗶聲；撞擊：低頻噪音） */
    {
        int sr = 44100;
        int n = sr / 8;
        float *buf = malloc(n * sizeof(float));
        for (int i = 0; i < n; i++) {
            float t = (float)i / sr;
            float env = 1.0f - (float)i / n;
            buf[i] = env * 0.25f * sinf(2.0f * PI * (500.0f + 900.0f * t * 6.0f) * t);
        }
        Wave wv = { 0 };
        wv.frameCount = n; wv.sampleRate = sr;
        wv.sampleSize = 32; wv.channels = 1; wv.data = buf;
        jumpSfx = LoadSoundFromWave(wv);
        free(buf);

        n = sr / 5;
        buf = malloc(n * sizeof(float));
        for (int i = 0; i < n; i++) {
            float t = (float)i / sr;
            float env = 1.0f - (float)i / n;
            buf[i] = env * 0.3f * (sinf(2.0f * PI * 120.0f * t) +
                                   (float)(rand() % 1000) / 1000.0f * 0.5f);
        }
        wv = (Wave){ 0 };
        wv.frameCount = n; wv.sampleRate = sr;
        wv.sampleSize = 32; wv.channels = 1; wv.data = buf;
        hitSfx = LoadSoundFromWave(wv);
        free(buf);
    }

    GameState state = STATE_READY;
    float jumpY = 0, jumpV = 0;
    float speed = 320.0f, score = 0, hiScore = 0;
    float runPhase = 0, scroll = 0;
    bool duckHeld = false;

    Obstacle obs[MAX_OBS];
    int obsCount = 0;
    float distSinceSpawn = 0, nextGap = 350;

    Cloud clouds[3] = { { 150, 60, 1.0f }, { 420, 95, 0.7f }, { 650, 50, 0.85f } };

    const float GRAVITY = 2400.0f, JUMP_V = 860.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();

        /* ---- 輸入 ---- */
        bool jumpPressed = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_UP) ||
                           IsKeyPressed(KEY_W);
        duckHeld = IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN);

        if (state == STATE_READY && jumpPressed) state = STATE_PLAYING;
        else if (state == STATE_OVER &&
                 (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_SPACE))) {
            state = STATE_PLAYING;
            jumpY = jumpV = 0; speed = 320; score = 0;
            obsCount = 0; distSinceSpawn = 0; nextGap = 350;
        }
        else if (state == STATE_PLAYING && jumpPressed && jumpY == 0 && !duckHeld) {
            jumpV = JUMP_V;
            if (IsAudioDeviceReady()) PlaySound(jumpSfx);
        }
        if (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_ESCAPE)) break;

        /* ---- 更新 ---- */
        if (state == STATE_PLAYING) {
            score += dt * 12.0f * (speed / 320.0f);
            speed += dt * 9.0f;
            if (speed > 700) speed = 700;
            scroll += speed * dt;

            if (jumpY > 0 || jumpV > 0) {
                jumpY += jumpV * dt;
                jumpV -= GRAVITY * dt;
                if (jumpY <= 0) { jumpY = 0; jumpV = 0; }
            }
            if (jumpY == 0 && !duckHeld) runPhase += dt * (speed / 60.0f);

            /* 生成障礙物 */
            distSinceSpawn += speed * dt;
            if (distSinceSpawn >= nextGap) {
                distSinceSpawn = 0;
                /* 找一個空槽（未使用或已移出畫面的） */
                int slot = -1;
                for (int s = 0; s < MAX_OBS; s++) {
                    if (s >= obsCount || obs[s].x + obs[s].w < -30) { slot = s; break; }
                }
                if (slot >= 0) {
                    int type = rand() % 3;
                    Obstacle *o = &obs[slot];
                    o->x = (float)SCREEN_W + 20;
                    o->type = type;
                    o->flap = (float)(rand() % 100) / 10.0f;
                    if (type == 0)      { o->w = 28; o->h = 40; o->y = GROUND_Y - 40; }
                    else if (type == 1) { o->w = 32; o->h = 60; o->y = GROUND_Y - 60; }
                    else {
                        o->w = 44; o->h = 24;
                        int lvl = rand() % 3; /* 貼地 / 中 / 高 */
                        o->y = GROUND_Y - 40 - lvl * 38;
                    }
                    if (slot >= obsCount) obsCount = slot + 1;
                }
                float base = 300.0f + (float)(rand() % 260);
                nextGap = base * (speed / 320.0f);
            }

            /* 移動與碰撞 */
            float dinoW = duckHeld ? 84 : 50;
            float dinoTop = GROUND_Y - jumpY - (duckHeld ? 34 : 88);
            float dinoBottom = GROUND_Y - jumpY;

            for (int i = 0; i < obsCount; i++) {
                Obstacle *o = &obs[i];
                o->x -= speed * dt;
                if (o->type == 2) o->flap += dt * 14.0f;
                if (o->x + o->w < -30) { o->x = -10000; continue; }
                float ox = o->x + 4, ow = o->w - 8;
                float oy = o->y + 4, oh = o->h - 8;
                if (ox < DINO_X + dinoW && ox + ow > DINO_X &&
                    oy < dinoBottom && oy + oh > dinoTop) {
                    state = STATE_OVER;
                    if (score > hiScore) hiScore = score;
                    if (IsAudioDeviceReady()) PlaySound(hitSfx);
                }
            }
        }

        /* ---- 繪製 ---- */
        BeginDrawing();
        ClearBackground(SKY);
        DrawBackground(clouds, scroll);
        DrawGround(scroll);

        for (int i = 0; i < obsCount; i++) {
            Obstacle *o = &obs[i];
            if (o->x < -30) continue;
            if (o->type == 2) DrawBird(o->x, o->y, o->flap);
            else              DrawCactus(o->x, o->type);
        }

        DrawDino(jumpY, duckHeld && jumpY == 0, runPhase, jumpY == 0);

        DrawText(TextFormat("SCORE %05d   HI %05d", (int)score, (int)hiScore),
                 SCREEN_W - 260, 16, 20, DARKGRAY);

        if (state == STATE_READY) {
            DrawText("PRESS SPACE TO START", SCREEN_W / 2 - 150, 150, 24, DARKGRAY);
            DrawText("SPACE/W/UP = JUMP    S/DOWN = DUCK", SCREEN_W / 2 - 185, 190, 18, GRAY);
        } else if (state == STATE_OVER) {
            DrawRectangle(0, 120, SCREEN_W, 130, (Color){ 0, 0, 0, 90 });
            DrawText("G A M E   O V E R", SCREEN_W / 2 - 145, 140, 36, RED);
            DrawText("PRESS R OR SPACE TO RESTART, Q TO QUIT",
                     SCREEN_W / 2 - 210, 195, 20, RAYWHITE);
        }
        EndDrawing();
    }

    CloseAudioDevice();
    CloseWindow();
    return 0;
}