/*
 * 終端機小恐龍遊戲（類似 Chrome 離線小恐龍）
 * 編譯：gcc -o dino dino.c
 * 執行：./dino
 * 操作：空白鍵 / W / ↑ 跳躍，S / ↓ 蹲下，Q 結束，R 重新開始
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <termios.h>
#include <time.h>

#define W 78
#define H 18
#define GROUND (H - 2)   /* 地面所在行 */
#define DINO_X 8         /* 恐龍固定欄位 */
#define FPS 30

#define KEY_NONE 0
#define KEY_UP   1
#define KEY_DOWN 2

/* 精靈圖（由上而下） */
static const char *dino_stand[] = {
    "  __ ",
    " /o\\ ",
    "/|__/",
    " |   ",
};
static const char *dino_duck[] = {
    "  __  ",
    " /o\\___",
};
static const char *cactus_small[] = {
    "\\|/",
    " | ",
};
static const char *cactus_tall[] = {
    " | ",
    "\\|/",
    " | ",
};
static const char *bird[] = {
    "  _  ",
    "<(o)>",
};

typedef struct {
    float x;      /* 欄位位置 */
    int type;     /* 0 小仙人掌 1 高仙人掌 2 鳥 */
    int y;        /* 頂端行 */
    int h;        /* 高度（列） */
    int w;        /* 寬度（欄） */
} Obstacle;

static struct termios orig_termios;
static int raw_mode_ok = 0;

static void restore_terminal(void) {
    if (raw_mode_ok)
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
    printf("\x1b[?25h\x1b[H"); /* 顯示游標、移回左上角 */
    fflush(stdout);
}

static void setup_terminal(void) {
    if (tcgetattr(STDIN_FILENO, &orig_termios) == 0) {
        struct termios raw = orig_termios;
        raw.c_lflag &= ~(ECHO | ICANON);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == 0) {
            raw_mode_ok = 1;
            atexit(restore_terminal);
        }
    }
    printf("\x1b[?25l"); /* 隱藏游標 */
    fflush(stdout);
}

/* 讀按鍵（非阻塞），無輸入回傳 KEY_NONE */
static int read_key(void) {
    unsigned char c;
    if (read(STDIN_FILENO, &c, 1) <= 0) return KEY_NONE;
    if (c == '\x1b') { /* 方向鍵：ESC [ A/B */
        unsigned char s1, s2;
        if (read(STDIN_FILENO, &s1, 1) <= 0) return 'q'; /* 單獨 ESC = 結束 */
        if (read(STDIN_FILENO, &s2, 1) <= 0) return KEY_NONE;
        if (s1 == '[' && s2 == 'A') return KEY_UP;
        if (s1 == '[' && s2 == 'B') return KEY_DOWN;
        return KEY_NONE;
    }
    return c;
}

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static char screen[H][W + 1];

static void clear_buf(void) {
    for (int i = 0; i < H; i++) {
        memset(screen[i], ' ', W);
        screen[i][W] = '\0';
    }
}

static void blit(int r, int c, const char **lines, int n) {
    for (int i = 0; i < n; i++) {
        const char *line = lines[i];
        for (int j = 0; line[j]; j++) {
            int rr = r + i, cc = c + j;
            if (rr >= 0 && rr < H && cc >= 0 && cc < W)
                screen[rr][cc] = line[j];
        }
    }
}

static void put_text(int r, int c, const char *text) {
    for (int j = 0; text[j]; j++) {
        int cc = c + j;
        if (r >= 0 && r < H && cc >= 0 && cc < W)
            screen[r][cc] = text[j];
    }
}

int main(void) {
    srand((unsigned)time(NULL));
    setup_terminal();

    float dino_y = 0, dino_vy = 0;   /* 跳躍高度與速度 */
    float duck_timer = 0;            /* 蹲下剩餘時間（秒） */
    float speed = 18.0f;             /* 每秒移動欄數 */
    float score = 0, hi_score = 0;
    int game_over = 0;
    int running = 1;

    Obstacle obs[16];
    int obs_count = 0;
    float dist_since_spawn = 0, next_gap = 30;

    const float GRAVITY = 60.0f, JUMP_V = 21.0f;

    while (running) {
        double t0 = now_sec();

        /* ---- 輸入 ---- */
        int key;
        while ((key = read_key()) != KEY_NONE) {
            if (key == 'q' || key == 'Q') running = 0;
            else if (game_over && (key == 'r' || key == 'R')) {
                game_over = 0;
                dino_y = dino_vy = 0;
                duck_timer = 0;
                speed = 18.0f; score = 0;
                obs_count = 0; dist_since_spawn = 0; next_gap = 30;
            }
            else if (!game_over) {
                if ((key == ' ' || key == 'w' || key == 'W' || key == KEY_UP)
                    && dino_y == 0 && duck_timer <= 0)
                    dino_vy = JUMP_V;
                if ((key == 's' || key == 'S' || key == KEY_DOWN) && dino_y == 0)
                    duck_timer = 0.8f; /* 蹲下維持 0.8 秒 */
            }
        }

        /* ---- 更新 ---- */
        if (duck_timer > 0) duck_timer -= 1.0f / FPS;
        int ducking = duck_timer > 0 && dino_y == 0;
        if (!game_over) {
            const float dt = 1.0f / FPS;
            score += dt * 10.0f;
            speed = 18.0f + score / 100.0f;
            if (speed > 40.0f) speed = 40.0f;

            /* 恐龍物理 */
            if (dino_y > 0 || dino_vy > 0) {
                dino_y += dino_vy * dt;
                dino_vy -= GRAVITY * dt;
                if (dino_y <= 0) { dino_y = 0; dino_vy = 0; }
            }

            /* 生成障礙物 */
            dist_since_spawn += speed * dt;
            if (dist_since_spawn >= next_gap) {
                dist_since_spawn = 0;
                int type = rand() % 3;
                Obstacle *o = &obs[obs_count % 16];
                o->x = W;
                o->type = type;
                if (type == 0)      { o->h = 2; o->w = 3; o->y = GROUND - 2; }
                else if (type == 1) { o->h = 3; o->w = 3; o->y = GROUND - 3; }
                else {
                    o->h = 2; o->w = 5;
                    o->y = GROUND - 2 - (rand() % 3); /* 鳥的高度隨機 */
                }
                if (obs_count < 16) obs_count++;
                float base = 22.0f + (rand() % 30);
                next_gap = base * (speed / 18.0f);
            }

            /* 移動障礙物與碰撞偵測 */
            int dino_w = ducking ? 7 : 5;
            int dino_h = ducking ? 2 : 4;
            int dino_bottom = GROUND - 1 - (int)lround(dino_y);
            int dino_top = dino_bottom - dino_h + 1;

            for (int i = 0; i < obs_count; i++) {
                Obstacle *o = &obs[i];
                o->x -= speed * dt;
                if (o->x + o->w < 0) { /* 移出畫面，標記移除 */
                    o->x = -1000;
                    continue;
                }
                int ox = (int)lround(o->x);
                if (ox < DINO_X + dino_w && ox + o->w > DINO_X &&
                    o->y <= dino_bottom && o->y + o->h - 1 >= dino_top) {
                    game_over = 1;
                    if (score > hi_score) hi_score = score;
                }
            }
        }

        /* ---- 繪製 ---- */
        clear_buf();
        char hud[64];
        snprintf(hud, sizeof hud, "SCORE %05d  HI %05d", (int)score, (int)hi_score);
        put_text(0, 2, hud);
        put_text(0, W - 30, "SPACE:jump  S:duck  Q:quit");

        /* 地面 */
        for (int c = 0; c < W; c++)
            if (c % 7 != 3) screen[GROUND][c] = '_';

        /* 恐龍 */
        int dr = GROUND - 1 - (int)lround(dino_y) - (ducking ? 1 : 3);
        if (ducking) blit(dr, DINO_X, dino_duck, 2);
        else         blit(dr, DINO_X, dino_stand, 4);

        /* 障礙物 */
        for (int i = 0; i < obs_count; i++) {
            Obstacle *o = &obs[i];
            if (o->x < -20) continue;
            int ox = (int)lround(o->x);
            if (o->type == 0)      blit(o->y, ox, cactus_small, 2);
            else if (o->type == 1) blit(o->y, ox, cactus_tall, 3);
            else                   blit(o->y, ox, bird, 2);
        }

        if (game_over) {
            const char *msg1[] = { "*****  G A M E  O V E R  *****" };
            const char *msg2[] = { "Press R to restart, Q to quit" };
            blit(H / 2 - 2, (W - 32) / 2, msg1, 1);
            blit(H / 2, (W - 31) / 2, msg2, 1);
        }

        /* 輸出：游標歸位 + 整頁覆寫，避免閃爍 */
        printf("\x1b[H");
        for (int i = 0; i < H; i++)
            printf("%s\n", screen[i]);
        printf("\x1b[J");
        fflush(stdout);

        /* ---- 影格率控制 ---- */
        double elapsed = now_sec() - t0;
        double remain = 1.0 / FPS - elapsed;
        if (remain > 0) {
            struct timespec ts;
            ts.tv_sec = (time_t)remain;
            ts.tv_nsec = (long)((remain - ts.tv_sec) * 1e9);
            nanosleep(&ts, NULL);
        }
    }

    return 0;
}