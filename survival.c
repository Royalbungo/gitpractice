/*
 * DOOMSDAY SURVIVAL - a post-apocalyptic survival game
 * Build: make    Run: ./survival
 * Survive as many days as you can. Manage health, sanity, body temp,
 * food and water. Scavenge supplies, endure random events.
 */
#include "raylib.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#include <time.h>

#define SCREEN_W 960
#define SCREEN_H 540
#define MAX_AP 3
#define MAX_LOG 5

typedef enum { ST_MENU, ST_PLAY, ST_EVENT, ST_CRAFT, ST_OVER } GState;
typedef enum { W_CLEAR, W_CLOUDY, W_RAIN, W_SNOW, W_STORM } Weather;

typedef struct { float health, sanity, temp, food, water; } Stats;
typedef struct { int food, water, medkit, fuel, clothes, ammo, scrap; } Inv;

typedef struct {
    const char *title, *desc;
    int hasChoice;
    const char *optA, *resA;
    int aH, aS, aT, aF, aW;
    int aFood, aWater, aMed, aFuel, aClo, aAmmo, aScrap;
    const char *optB, *resB;
    int bH, bS, bT, bF, bW;
    int bFood, bWater, bMed, bFuel, bClo, bAmmo, bScrap;
} Event;

typedef struct {
    GState state;
    int day, ap;
    Stats st;
    Inv inv;
    Weather weather;
    int fire;            /* fire lit today: protects at night */
    char log[MAX_LOG][96];
    int logN;
    int curEvent;        /* index into EVENTS */
    int overReason;      /* 1 = died, 2 = madness */
    int bestDay;
} Game;

static Game g;

static const char *WEATHER_NAME[5] = { "CLEAR", "CLOUDY", "RAIN", "SNOW", "STORM" };

/* ------------------------------------------------------------------ */
/* Random events                                                       */
/* ------------------------------------------------------------------ */
static const Event EVENTS[] = {
    { "SUPPLY CACHE",
      "You find a sealed emergency cache under a collapsed truck.",
      0, "TAKE IT", "Cache taken: +2 food, +2 water, +1 fuel.",
      0,0,0,0,0, 2,2,0,1,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "BLIZZARD",
      "A freezing blizzard hits. The wind cuts through everything.",
      0, "SHELTER", "You hunker down. Body temp drops sharply.",
      0,0,-20,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "RAIDERS",
      "Armed raiders demand your backpack.",
      1,
      "FIGHT", "You open fire and drive them off. Ammo -2, you take a wound.",
      -12,5,0,0,0, 0,0,0,0,0,-2,0,
      "HIDE", "You hold your breath in the shadows. Sanity -10.",
      0,-10,0,0,0, 0,0,0,0,0,0,0 },
    { "INFECTED ATTACK",
      "Infected burst from an alley, snarling, right at you!",
      1,
      "FIGHT", "You swing wildly and survive. Ammo -1.",
      -5,0,0,0,0, 0,0,0,0,0,-1,0,
      "FLEE", "You escape, but drop supplies while running. Food -1, water -1.",
      0,-5,0,0,0, -1,-1,0,0,0,0,0 },
    { "LOST SURVIVOR",
      "A wounded survivor begs for a share of your food.",
      1,
      "SHARE", "They thank you and share rumors of a safe zone. Sanity +15.",
      0,15,0,0,0, -1,0,0,0,0,0,0,
      "IGNORE", "You walk past. Their cries haunt you. Sanity -10.",
      0,-10,0,0,0, 0,0,0,0,0,0,0 },
    { "RADIATION STORM",
      "A green storm rolls in. Geiger counters click wildly.",
      0, "ENDURE", "You suffer radiation sickness. Health -15.",
      -15,0,0,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "PEACEFUL DREAM",
      "For once, you dream of the world before. It feels real.",
      0, "WAKE UP", "Restful sleep. Sanity +15, health +5.",
      5,15,0,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "STRANGE NOISES",
      "Scratching and moaning come from the walls all night.",
      0, "STAY CALM", "You barely sleep. Sanity -10.",
      0,-10,0,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "BROKEN GEAR",
      "Your pack strap snaps and some scrap falls into a drain.",
      0, "FIX IT", "Scrap -1.",
      0,0,0,0,0, 0,0,0,0,0,0,-1, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "MEDICAL KIT",
      "You pry open a first-aid locker in a ruined clinic.",
      0, "TAKE IT", "Medkit +1.",
      0,0,0,0,0, 0,0,1,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "ABANDONED MARKET",
      "An abandoned supermarket, shelves half intact. Dangerous to enter.",
      1,
      "SEARCH SLOWLY", "You pick through carefully: +2 food, +1 water, +1 scrap.",
      0,0,0,0,0, 2,1,0,0,0,0,1,
      "GRAB AND RUN", "You grab fast but trigger an alarm... infected! Health -10, loot +1 food.",
      -10,0,0,0,0, 1,0,0,0,0,0,0 },
    { "BITTER COLD",
      "Temperature plummets. Frost forms on your eyelashes.",
      0, "ENDURE", "Body temp -12.",
      0,0,-12,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "SURVIVOR'S DIARY",
      "You find a diary. The last entry: 'Keep going. Someone must.'",
      0, "KEEP IT", "His words give you strength. Sanity +10.",
      0,10,0,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "FERAL DOGS",
      "A pack of feral dogs surrounds your position, growling.",
      1,
      "THROW FOOD", "You toss them a ration. Food -1, they scatter.",
      0,0,0,0,0, -1,0,0,0,0,0,0,
      "STAND GROUND", "You scare most off, but one bites you. Health -10.",
      -10,-5,0,0,0, 0,0,0,0,0,0,0 },
    { "HIDDEN STASH",
      "Beneath the floorboards you find a survivor's hidden stash!",
      0, "TAKE IT", "Jackpot! +2 food, +1 water, +1 medkit, +1 scrap.",
      0,5,0,0,0, 2,1,1,0,0,0,1, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "NIGHTMARE",
      "The old world comes back in your dreams - and it hurts.",
      0, "WAKE UP", "You wake up shaking. Sanity -12.",
      0,-12,0,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
};
#define EVENT_COUNT ((int)(sizeof(EVENTS)/sizeof(EVENTS[0])))
/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */
static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}
static int randInt(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

static void addLog(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g.log[g.logN % MAX_LOG], 96, fmt, ap);
    va_end(ap);
    g.logN++;
}

static void applyStats(int h, int s, int t, int f, int w) {
    g.st.health = clampf(g.st.health + h, 0, 100);
    g.st.sanity = clampf(g.st.sanity + s, 0, 100);
    g.st.temp   = clampf(g.st.temp + t, 0, 100);
    g.st.food   = clampf(g.st.food + f, 0, 100);
    g.st.water  = clampf(g.st.water + w, 0, 100);
}
static void applyInv(int food, int water, int med, int fuel,
                     int clo, int ammo, int scrap) {
    g.inv.food    = g.inv.food    + food; if (g.inv.food    < 0) g.inv.food = 0;
    g.inv.water   = g.inv.water   + water; if (g.inv.water   < 0) g.inv.water = 0;
    g.inv.medkit  = g.inv.medkit  + med;  if (g.inv.medkit  < 0) g.inv.medkit = 0;
    g.inv.fuel    = g.inv.fuel    + fuel; if (g.inv.fuel    < 0) g.inv.fuel = 0;
    g.inv.clothes = g.inv.clothes + clo;  if (g.inv.clothes < 0) g.inv.clothes = 0;
    g.inv.ammo    = g.inv.ammo    + ammo; if (g.inv.ammo    < 0) g.inv.ammo = 0;
    g.inv.scrap   = g.inv.scrap   + scrap; if (g.inv.scrap  < 0) g.inv.scrap = 0;
}

/* ------------------------------------------------------------------ */
/* Game flow                                                           */
/* ------------------------------------------------------------------ */
static void startGame(void) {
    int best = g.bestDay;
    memset(&g, 0, sizeof(g));
    g.bestDay = best;
    g.state = ST_PLAY;
    g.day = 1;
    g.ap = MAX_AP;
    g.st.health = 100; g.st.sanity = 100; g.st.temp = 55;
    g.st.food = 70;    g.st.water = 70;
    g.inv.food = 3; g.inv.water = 3; g.inv.medkit = 1;
    g.inv.fuel = 2; g.inv.clothes = 0; g.inv.ammo = 2; g.inv.scrap = 2;
    g.weather = W_CLEAR;
    addLog("Day 1. The world ended a year ago. You must endure.");
}

static void triggerEvent(int idx) {
    g.curEvent = idx;
    g.state = ST_EVENT;
}

static void triggerRandomEvent(void) {
    triggerEvent(randInt(0, EVENT_COUNT - 1));
}

static void applyEventChoice(int choice) {
    const Event *e = &EVENTS[g.curEvent];
    if (choice == 0 || !e->hasChoice) {
        applyStats(e->aH, e->aS, e->aT, e->aF, e->aW);
        applyInv(e->aFood, e->aWater, e->aMed, e->aFuel, e->aClo, e->aAmmo, e->aScrap);
        addLog("%s", e->resA);
    } else {
        applyStats(e->bH, e->bS, e->bT, e->bF, e->bW);
        applyInv(e->bFood, e->bWater, e->bMed, e->bFuel, e->bClo, e->bAmmo, e->bScrap);
        addLog("%s", e->resB);
    }
    g.state = ST_PLAY;
    if (g.st.health <= 0) { g.overReason = 1; g.state = ST_OVER; }
    else if (g.st.sanity <= 0) { g.overReason = 2; g.state = ST_OVER; }
}

/* --- actions (each costs 1 AP) --- */
static void actSearch(void) {
    g.ap--;
    int found = 0;
    const char *names[7] = { "food", "water", "medkit", "fuel", "clothes", "ammo", "scrap" };
    char foundList[128] = "";
    int n = randInt(1, 3);
    for (int i = 0; i < n; i++) {
        int item = randInt(0, 6);
        int qty = (item == randInt(0,6) && randInt(0,1)) ? 2 : 1; /* small chance x2 */
        switch (item) {
            case 0: g.inv.food += qty; break;
            case 1: g.inv.water += qty; break;
            case 2: g.inv.medkit += qty; break;
            case 3: g.inv.fuel += qty; break;
            case 4: g.inv.clothes += qty; break;
            case 5: g.inv.ammo += qty; break;
            case 6: g.inv.scrap += qty; break;
        }
        if (foundList[0]) strcat(foundList, ", ");
        strcat(foundList, names[item]);
        if (qty > 1) { char tmp[16]; sprintf(tmp, " x%d", qty); strcat(foundList, tmp); }
        found += qty;
    }
    addLog("Scavenged: %s.", foundList);
    (void)found;
    if (randInt(0, 100) < 45) triggerRandomEvent();
}

static void actEat(void) {
    if (g.inv.food < 1) { addLog("No food left."); return; }
    g.ap--;
    g.inv.food--;
    applyStats(0, 2, 0, 40, 0);
    addLog("You eat a ration. Fullness +40.");
}

static void actDrink(void) {
    if (g.inv.water < 1) { addLog("No water left."); return; }
    g.ap--;
    g.inv.water--;
    applyStats(0, 0, 0, 0, 45);
    addLog("You drink clean water. Hydration +45.");
}

static void actRest(void) {
    g.ap--;
    applyStats(5, 15, 0, 0, 0);
    addLog("You rest against a wall. Sanity +15, health +5.");
}

static void actFire(void) {
    if (g.inv.fuel < 1) { addLog("No fuel to burn."); return; }
    g.ap--;
    g.inv.fuel--;
    g.fire = 1;
    applyStats(0, 5, 20, 0, 0);
    addLog("You light a fire. Warmth +20, sanity +5. It will guard the night.");
}

static void actHeal(void) {
    if (g.inv.medkit < 1) { addLog("No medkits left."); return; }
    g.ap--;
    g.inv.medkit--;
    applyStats(30, 0, 0, 0, 0);
    addLog("You patch yourself up. Health +30.");
}

static void actCraftOpen(void) {
    g.state = ST_CRAFT;
}

static void actCraftClothes(void) {
    if (g.inv.scrap < 3) { addLog("Need 3 scrap to craft clothes."); return; }
    g.ap--;
    applyInv(0, 0, 0, 0, 1, 0, -3);
    addLog("You stitch warm clothing from scrap. Clothes +1.");
    if (g.state == ST_CRAFT) g.state = ST_PLAY;
}

static void actCraftAmmo(void) {
    if (g.inv.scrap < 2) { addLog("Need 2 scrap to craft ammo."); return; }
    g.ap--;
    applyInv(0, 0, 0, 0, 0, 3, -2);
    addLog("You file scrap into bullets. Ammo +3.");
    if (g.state == ST_CRAFT) g.state = ST_PLAY;
}

/* --- day cycle --- */
static void endDay(void) {
    /* night: cold, hunger, thirst, sanity drain */
    int nightCold = g.fire ? 8 : 16;
    if (g.inv.clothes > 0) nightCold = (int)(nightCold * 0.6f);
    applyStats(0, 0, -nightCold, -22, -28);

    if (g.st.food <= 0)  { applyStats(-12, 0, 0, 0, 0); addLog("Starving! Health -12."); }
    if (g.st.water <= 0) { applyStats(-15, 0, 0, 0, 0); addLog("Dehydrated! Health -15."); }
    if (g.st.temp < 25)  { applyStats(-10, 0, 0, 0, 0); addLog("Hypothermia! Health -10."); }
    if (g.st.temp > 85)  { applyStats(-6, 0, 0, 0, 0);  addLog("Overheating! Health -6."); }

    int sanityDrain = 4;
    if (g.st.temp < 30) sanityDrain += 6;
    if (g.st.health < 30) sanityDrain += 5;
    applyStats(0, -sanityDrain, 0, 0, 0);

    /* slow recovery when well fed and hydrated */
    if (g.st.food > 50 && g.st.water > 50 && g.st.temp >= 35 && g.st.temp <= 75)
        applyStats(4, 0, 0, 0, 0);

    if (g.st.health <= 0) { g.overReason = 1; g.state = ST_OVER; return; }
    if (g.st.sanity <= 0) { g.overReason = 2; g.state = ST_OVER; return; }

    /* next morning */
    g.day++;
    g.ap = MAX_AP;
    g.fire = 0;
    g.weather = (Weather)randInt(0, 4);
    int wTemp = 0;
    switch (g.weather) {
        case W_CLEAR:  wTemp = 5;  break;
        case W_CLOUDY: wTemp = 0;  break;
        case W_RAIN:   wTemp = -8; break;
        case W_SNOW:   wTemp = -15; break;
        case W_STORM:  wTemp = -10; break;
    }
    if (wTemp < 0 && g.inv.clothes > 0) wTemp = (int)(wTemp * 0.6f);
    applyStats(0, 0, wTemp, 0, 0);
    addLog("Day %d. Weather: %s.", g.day, WEATHER_NAME[g.weather]);

    /* occasional morning event */
    if (randInt(0, 100) < 30) triggerRandomEvent();
}

/* ------------------------------------------------------------------ */
/* Drawing helpers                                                     */
/* ------------------------------------------------------------------ */
static Color C_BG     = { 22, 24, 29, 255 };
static Color C_PANEL  = { 33, 36, 44, 255 };
static Color C_EDGE   = { 55, 60, 72, 255 };
static Color C_AMBER  = { 232, 164, 62, 255 };
static Color C_TEXT   = { 214, 210, 200, 255 };
static Color C_DIM    = { 130, 128, 122, 255 };

static int btn(Rectangle r, const char *text, int fontSize, Color base, bool enabled) {
    Vector2 m = GetMousePosition();
    bool hover = enabled && CheckCollisionPointRec(m, r);
    Color fill = hover ? ColorBrightness(base, 0.25f) : base;
    if (!enabled) fill = (Color){ 40, 42, 48, 255 };
    DrawRectangleRec(r, fill);
    DrawRectangleLinesEx(r, 1.5f, enabled ? C_AMBER : C_EDGE);
    int tw = MeasureText(text, fontSize);
    DrawText(text, (int)(r.x + (r.width - tw) / 2),
             (int)(r.y + (r.height - fontSize) / 2), fontSize,
             enabled ? C_TEXT : C_DIM);
    return enabled && hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static void drawBar(int x, int y, int w, int h, float val, Color col, const char *label) {
    DrawText(label, x, y - 2, 14, C_DIM);
    DrawRectangle(x, y + 14, w, h, (Color){ 18, 19, 23, 255 });
    DrawRectangle(x + 1, y + 15, (int)((w - 2) * val / 100.0f), h - 2, col);
    DrawRectangleLines(x, y + 14, w, h, C_EDGE);
    char buf[16];
    sprintf(buf, "%d", (int)(val + 0.5f));
    DrawText(buf, x + w + 8, y + 12, 15, C_TEXT);
}

static Color tempColor(float t) {
    if (t < 25) return (Color){ 90, 130, 220, 255 };   /* freezing */
    if (t < 35) return (Color){ 120, 170, 220, 255 };  /* cold */
    if (t <= 75) return (Color){ 235, 150, 70, 255 };  /* normal */
    return (Color){ 220, 90, 60, 255 };                /* overheating */
}

/* ------------------------------------------------------------------ */
/* Scene: ruined city + campfire + weather                             */
/* ------------------------------------------------------------------ */
static void drawScene(Rectangle r, float t) {
    BeginScissorMode((int)r.x, (int)r.y, (int)r.width, (int)r.height);

    /* sky by weather */
    Color skyTop = (Color){ 30, 32, 44, 255 };
    Color skyBot = (Color){ 70, 58, 52, 255 };
    if (g.weather == W_SNOW)  { skyTop = (Color){ 58, 62, 74, 255 }; skyBot = (Color){ 110, 112, 118, 255 }; }
    if (g.weather == W_RAIN)  { skyTop = (Color){ 34, 38, 48, 255 }; skyBot = (Color){ 60, 62, 66, 255 }; }
    if (g.weather == W_STORM) { skyTop = (Color){ 40, 52, 40, 255 }; skyBot = (Color){ 80, 90, 60, 255 }; }
    DrawRectangleRec(r, skyTop);
    for (int i = 0; i < 40; i++) {
        float f = i / 40.0f;
        Color c = { (unsigned char)(skyTop.r + (skyBot.r - skyTop.r) * f),
                    (unsigned char)(skyTop.g + (skyBot.g - skyTop.g) * f),
                    (unsigned char)(skyTop.b + (skyBot.b - skyTop.b) * f), 255 };
        DrawRectangle((int)r.x, (int)(r.y + r.height * 0.55f * f),
                      (int)r.width, (int)(r.height * 0.55f / 40.0f) + 1, c);
    }
    /* dim sun/moon */
    DrawCircle((int)(r.x + r.width * 0.78f), (int)(r.y + r.height * 0.22f), 22,
               g.weather == W_CLEAR ? (Color){ 226, 190, 120, 160 } : (Color){ 150, 150, 150, 60 });

    /* ruined skyline */
    int baseY = (int)(r.y + r.height * 0.78f);
    Color bld = (Color){ 16, 17, 22, 255 };
    int xs[] = { 0, 60, 130, 210, 280, 360, 430, 500, 570 };
    int hs[] = { 90, 140, 70, 120, 60, 150, 95, 130, 75 };
    int ws[] = { 55, 65, 75, 66, 76, 65, 66, 66, 90 };
    for (int i = 0; i < 9; i++) {
        int bx = (int)r.x + xs[i] * ((int)r.width / 660);
        int bw = ws[i] * ((int)r.width / 660);
        int bh = hs[i];
        DrawRectangle(bx, baseY - bh, bw, bh, bld);
        /* broken top */
        DrawRectangle(bx + bw / 3, baseY - bh - 10, bw / 4, 10, bld);
        /* windows */
        for (int wy = baseY - bh + 12; wy < baseY - 12; wy += 18)
            for (int wx = bx + 8; wx < bx + bw - 8; wx += 16)
                if ((wx * 7 + wy * 13) % 5 == 0)
                    DrawRectangle(wx, wy, 6, 8, (Color){ 90, 80, 50, 120 });
    }
    /* ground */
    DrawRectangle((int)r.x, baseY, (int)r.width, (int)(r.y + r.height - baseY), (Color){ 44, 40, 36, 255 });
    DrawRectangle((int)r.x, baseY, (int)r.width, 3, (Color){ 60, 55, 48, 255 });

    /* campfire */
    if (g.fire) {
        int fx = (int)(r.x + r.width * 0.30f), fy = baseY + 14;
        DrawRectangle(fx - 14, fy + 6, 28, 5, (Color){ 70, 50, 35, 255 });       /* logs */
        for (int i = 0; i < 5; i++) {
            float fl = sinf(t * 9 + i * 1.7f) * 3;
            int fh = 16 + i * 4 + (int)fl;
            Color fc = i < 2 ? (Color){ 250, 220, 120, 230 } : (Color){ 240, 130, 40, 200 };
            DrawRectangle(fx - 6 + i * 3, fy - fh, 5, fh, fc);
        }
        DrawCircle(fx, fy - 24, 26 + (int)(sinf(t * 6) * 3), (Color){ 250, 180, 80, 36 });
    }

    /* weather particles */
    if (g.weather == W_RAIN || g.weather == W_STORM) {
        for (int i = 0; i < 40; i++) {
            float px = fmodf(i * 97.3f + t * 260, (float)r.width);
            float py = fmodf(i * 53.7f + t * 420, (float)r.height);
            DrawLine((int)(r.x + px), (int)(r.y + py),
                     (int)(r.x + px) - 3, (int)(r.y + py) + 10,
                     (Color){ 140, 160, 190, 110 });
        }
    } else if (g.weather == W_SNOW) {
        for (int i = 0; i < 34; i++) {
            float px = fmodf(i * 83.1f + sinf(t + i) * 14 + t * 30, (float)r.width);
            float py = fmodf(i * 61.3f + t * 60, (float)r.height);
            DrawRectangle((int)(r.x + px), (int)(r.y + py), 3, 3, (Color){ 230, 235, 240, 170 });
        }
    }
    EndScissorMode();
    DrawRectangleLinesEx(r, 2, C_EDGE);
}

/* ------------------------------------------------------------------ */
/* HUD: header, stats, inventory, log                                  */
/* ------------------------------------------------------------------ */
static void drawHeader(void) {
    DrawRectangle(0, 0, SCREEN_W, 56, C_PANEL);
    DrawRectangle(0, 55, SCREEN_W, 1, C_EDGE);
    DrawText("DOOMSDAY SURVIVAL", 16, 16, 22, C_AMBER);
    char dayBuf[32];
    sprintf(dayBuf, "DAY %d", g.day);
    int dw = MeasureText(dayBuf, 24);
    DrawText(dayBuf, (SCREEN_W - dw) / 2, 15, 24, C_TEXT);
    char right[128];
    sprintf(right, "%s   |   ACTION POINTS: %d/%d", WEATHER_NAME[g.weather], g.ap, MAX_AP);
    DrawText(right, SCREEN_W - MeasureText(right, 16) - 16, 20, 16, C_DIM);
}

static void drawStats(void) {
    int x = 16, y = 68;
    drawBar(x, y, 190, 12, g.st.health, (Color){ 110, 170, 90, 255 }, "HEALTH");
    y += 40;
    drawBar(x, y, 190, 12, g.st.sanity, (Color){ 130, 140, 210, 255 }, "SANITY");
    y += 40;
    drawBar(x, y, 190, 12, g.st.temp, tempColor(g.st.temp), "BODY TEMP");
    y += 40;
    drawBar(x, y, 190, 12, g.st.food, (Color){ 200, 180, 90, 255 }, "FULLNESS");
    y += 40;
    drawBar(x, y, 190, 12, g.st.water, (Color){ 90, 150, 220, 255 }, "HYDRATION");
    y += 40;
    char buf[64];
    sprintf(buf, "Temp: %.1f C", 34.0f + g.st.temp * 0.06f);
    DrawText(buf, x, y, 14, C_DIM);
}

static void drawInventory(void) {
    int x = 16, y = 296;
    DrawRectangle(8, 272, 284, 260, C_PANEL);
    DrawRectangleLines(8, 272, 284, 260, C_EDGE);
    DrawText("SUPPLIES", x, y - 22, 18, C_AMBER);
    const char *names[7] = { "Food", "Water", "Medkit", "Fuel", "Clothes", "Ammo", "Scrap" };
    int vals[7] = { g.inv.food, g.inv.water, g.inv.medkit, g.inv.fuel,
                    g.inv.clothes, g.inv.ammo, g.inv.scrap };
    for (int i = 0; i < 7; i++) {
        int iy = y + i * 30;
        DrawText(names[i], x, iy, 16, C_TEXT);
        char buf[16];
        sprintf(buf, "x %d", vals[i]);
        DrawText(buf, x + 190, iy, 16, vals[i] > 0 ? C_AMBER : C_DIM);
    }
    if (g.fire) DrawText("* Fire is burning tonight *", x, y + 7 * 30, 13, (Color){ 240, 150, 60, 255 });
}

static void drawLog(void) {
    DrawRectangle(308, 296, 644, 116, C_PANEL);
    DrawRectangleLines(308, 296, 644, 116, C_EDGE);
    int start = g.logN > MAX_LOG ? g.logN - MAX_LOG : 0;
    for (int i = 0; i < MAX_LOG; i++) {
        int idx = start + i;
        if (idx >= g.logN) break;
        DrawText(g.log[idx % MAX_LOG], 320, 306 + i * 21, 14,
                 idx == g.logN - 1 ? C_TEXT : C_DIM);
    }
}

static void drawActions(void) {
    int bw = 152, bh = 48, gap = 8;
    int x0 = 314, y0 = 424;
    bool can = g.ap > 0 && g.state == ST_PLAY;
    if (btn((Rectangle){ x0, y0, bw, bh }, "SEARCH", 16, (Color){ 60, 70, 50, 255 }, can)) actSearch();
    if (btn((Rectangle){ x0 + bw + gap, y0, bw, bh }, "EAT", 16, (Color){ 70, 62, 40, 255 }, can && g.inv.food > 0)) actEat();
    if (btn((Rectangle){ x0 + 2 * (bw + gap), y0, bw, bh }, "DRINK", 16, (Color){ 45, 60, 80, 255 }, can && g.inv.water > 0)) actDrink();
    if (btn((Rectangle){ x0 + 3 * (bw + gap), y0, bw, bh }, "REST", 16, (Color){ 55, 55, 75, 255 }, can)) actRest();
    int y1 = y0 + bh + gap;
    if (btn((Rectangle){ x0, y1, bw, bh }, "MAKE FIRE", 16, (Color){ 80, 50, 30, 255 }, can && g.inv.fuel > 0)) actFire();
    if (btn((Rectangle){ x0 + bw + gap, y1, bw, bh }, "HEAL", 16, (Color){ 80, 40, 40, 255 }, can && g.inv.medkit > 0)) actHeal();
    if (btn((Rectangle){ x0 + 2 * (bw + gap), y1, bw, bh }, "CRAFT", 16, (Color){ 50, 60, 60, 255 }, can)) actCraftOpen();
    if (btn((Rectangle){ x0 + 3 * (bw + gap), y1, bw, bh }, "END DAY", 16, (Color){ 90, 70, 40, 255 }, g.state == ST_PLAY)) endDay();
}

/* ------------------------------------------------------------------ */
/* Event / craft / menu / game-over screens                            */
/* ------------------------------------------------------------------ */
static void drawEventScreen(void) {
    const Event *e = &EVENTS[g.curEvent];
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 0, 170 });
    Rectangle box = { 130, 130, 700, 280 };
    DrawRectangleRec(box, C_PANEL);
    DrawRectangleLinesEx(box, 2, C_AMBER);
    DrawText(e->title, 160, 156, 26, C_AMBER);
    DrawText(e->desc, 160, 200, 17, C_TEXT);
    if (e->hasChoice) {
        if (btn((Rectangle){ 160, 290, 300, 56 }, e->optA, 18, (Color){ 60, 70, 50, 255 }, true))
            applyEventChoice(0);
        if (btn((Rectangle){ 500, 290, 300, 56 }, e->optB, 18, (Color){ 80, 50, 40, 255 }, true))
            applyEventChoice(1);
    } else {
        if (btn((Rectangle){ 330, 290, 300, 56 }, e->optA, 18, (Color){ 60, 70, 50, 255 }, true))
            applyEventChoice(0);
    }
    DrawText("Choose wisely.", 160, 370, 13, C_DIM);
}

static void drawCraftScreen(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 0, 170 });
    Rectangle box = { 230, 150, 500, 240 };
    DrawRectangleRec(box, C_PANEL);
    DrawRectangleLinesEx(box, 2, C_AMBER);
    DrawText("CRAFTING", 260, 176, 24, C_AMBER);
    DrawText("Clothes: 3 scrap  ->  warmth at night", 260, 224, 16, C_TEXT);
    DrawText("Ammo:    2 scrap  ->  3 bullets", 260, 254, 16, C_TEXT);
    bool can = g.ap > 0;
    if (btn((Rectangle){ 260, 300, 200, 48 }, "CLOTHES", 16, (Color){ 60, 70, 50, 255 }, can && g.inv.scrap >= 3)) actCraftClothes();
    if (btn((Rectangle){ 500, 300, 200, 48 }, "AMMO", 16, (Color){ 80, 50, 40, 255 }, can && g.inv.scrap >= 2)) actCraftAmmo();
    if (btn((Rectangle){ 400, 356, 160, 26 }, "BACK", 13, C_PANEL, true)) g.state = ST_PLAY;
}

static void drawMenu(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, C_BG);
    DrawText("DOOMSDAY", (SCREEN_W - MeasureText("DOOMSDAY", 54)) / 2, 120, 54, C_AMBER);
    DrawText("SURVIVAL", (SCREEN_W - MeasureText("SURVIVAL", 54)) / 2, 180, 54, C_TEXT);
    DrawText("The world ended. Endure.", (SCREEN_W - MeasureText("The world ended. Endure.", 18)) / 2, 260, 18, C_DIM);
    if (g.bestDay > 1) {
        char b[48]; sprintf(b, "Best run: %d days", g.bestDay);
        DrawText(b, (SCREEN_W - MeasureText(b, 16)) / 2, 300, 16, C_DIM);
    }
    if (btn((Rectangle){ (SCREEN_W - 260) / 2, 340, 260, 56 }, "START SURVIVING", 18,
            (Color){ 60, 70, 50, 255 }, true)) startGame();
    DrawText("Search supplies, manage stats, survive the nights.",
             (SCREEN_W - MeasureText("Search supplies, manage stats, survive the nights.", 14)) / 2, 430, 14, C_DIM);
}

static void drawGameOver(void) {
    if (g.day > g.bestDay) g.bestDay = g.day;
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 10, 8, 8, 235 });
    const char *title = g.overReason == 1 ? "YOU DIED" : "LOST TO MADNESS";
    Color tc = g.overReason == 1 ? (Color){ 200, 70, 60, 255 } : (Color){ 130, 100, 200, 255 };
    DrawText(title, (SCREEN_W - MeasureText(title, 48)) / 2, 150, 48, tc);
    char b[64]; sprintf(b, "You survived %d day%s.", g.day, g.day == 1 ? "" : "s");
    DrawText(b, (SCREEN_W - MeasureText(b, 20)) / 2, 230, 20, C_TEXT);
    sprintf(b, "Best: %d days", g.bestDay);
    DrawText(b, (SCREEN_W - MeasureText(b, 16)) / 2, 262, 16, C_DIM);
    if (btn((Rectangle){ (SCREEN_W - 220) / 2, 320, 220, 52 }, "TRY AGAIN", 18,
            (Color){ 60, 70, 50, 255 }, true)) { startGame(); }
    if (btn((Rectangle){ (SCREEN_W - 220) / 2, 390, 220, 40 }, "MAIN MENU", 15, C_PANEL, true)) {
        g.state = ST_MENU;
    }
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */
int main(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE);
    InitWindow(SCREEN_W, SCREEN_H, "Doomsday Survival");
    SetTargetFPS(60);
    srand((unsigned)time(NULL));
    g.state = ST_MENU;

    while (!WindowShouldClose()) {
        float t = (float)GetTime();

        BeginDrawing();
        ClearBackground(C_BG);

        if (g.state == ST_MENU) drawMenu();
        else if (g.state == ST_OVER) drawGameOver();
        else {
            /* play / event / craft share the world view */
            Rectangle scene = { 300, 66, 652, 220 };
            drawHeader();
            drawStats();
            drawInventory();
            drawScene(scene, t);
            drawLog();
            drawActions();
            if (g.state == ST_EVENT) drawEventScreen();
            if (g.state == ST_CRAFT) drawCraftScreen();
        }

        EndDrawing();
    }
    CloseWindow();
    return 0;
}
