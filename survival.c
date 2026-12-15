/*
 * DOOMSDAY SURVIVAL - a post-apocalyptic survival game
 * Build: make    Run: ./survival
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
#define MAX_LOG 6

typedef enum { ST_MENU, ST_PLAY, ST_EVENT, ST_CRAFT, ST_OVER,
               ST_SEARCH, ST_EAT, ST_DRINK, ST_GEAR } GState;
typedef enum { W_CLEAR, W_CLOUDY, W_RAIN, W_SNOW, W_STORM } Weather;

typedef struct { float health, sanity, temp, food, water; } Stats;

/* food: 0 canned, 1 snack, 2 meal | drink: 0 water, 1 soda, 2 coffee */
typedef struct {
    int food[3];
    int drink[3];
    int medkit, fuel, cloth, ammo, scrap, blanket, shelter;
} Inv;

typedef struct {
    GState state;
    int day, ap;
    Stats st;
    Inv inv;
    Weather weather;
    int fire;
    char log[MAX_LOG][96];
    int logN;
    int curEvent, curLoc;
    int overReason;
    int bestDay;
} Game;

static Game g;

/* lootable items */
typedef enum { IT_CANNED, IT_SNACK, IT_MEAL, IT_WATER, IT_SODA, IT_COFFEE,
               IT_MEDKIT, IT_FUEL, IT_CLOTH, IT_AMMO, IT_SCRAP, IT_COUNT } Item;
typedef struct { Item item; int weight; } LootEntry;
typedef struct {
    const char *name, *desc;
    const LootEntry *loot; int lootN; int risk;
} Location;

static const char *WEATHER_NAME[5] = { "CLEAR", "CLOUDY", "RAIN", "SNOW", "STORM" };

/* ---- random events ---- */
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

static const Event EVENTS[] = {
    { "SUPPLY CACHE", "You find a sealed emergency cache under a collapsed truck.",
      0, "TAKE IT", "Cache taken: +2 food, +2 water, +1 fuel.",
      0,0,0,0,0, 2,2,0,1,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "BLIZZARD", "A freezing blizzard hits. The wind cuts through everything.",
      0, "SHELTER", "You hunker down. Body temp drops sharply.",
      0,0,-18,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "RAIDERS", "Armed raiders demand your backpack.",
      1, "FIGHT", "You open fire and drive them off. Ammo -2, you take a wound.",
      -10,5,0,0,0, 0,0,0,0,0,-2,0,
      "HIDE", "You hold your breath in the shadows. Sanity -8.",
      0,-8,0,0,0, 0,0,0,0,0,0,0 },
    { "INFECTED ATTACK", "Infected burst from an alley, snarling, right at you!",
      1, "FIGHT", "You swing wildly and survive. Ammo -1.",
      -5,0,0,0,0, 0,0,0,0,0,-1,0,
      "FLEE", "You escape, but drop supplies while running. Food -1, water -1.",
      0,-4,0,0,0, -1,-1,0,0,0,0,0 },
    { "LOST SURVIVOR", "A wounded survivor begs for a share of your food.",
      1, "SHARE", "They thank you and share rumors of a safe zone. Sanity +15.",
      0,15,0,0,0, -1,0,0,0,0,0,0,
      "IGNORE", "You walk past. Their cries haunt you. Sanity -8.",
      0,-8,0,0,0, 0,0,0,0,0,0,0 },
    { "RADIATION STORM", "A green storm rolls in. Geiger counters click wildly.",
      0, "ENDURE", "You suffer radiation sickness. Health -12.",
      -12,0,0,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "PEACEFUL DREAM", "For once, you dream of the world before. It feels real.",
      0, "WAKE UP", "Restful sleep. Sanity +15, health +5.",
      5,15,0,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "STRANGE NOISES", "Scratching and moaning come from the walls all night.",
      0, "STAY CALM", "You barely sleep. Sanity -8.",
      0,-8,0,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "BROKEN GEAR", "Your pack strap snaps and some scrap falls into a drain.",
      0, "FIX IT", "Scrap -1.",
      0,0,0,0,0, 0,0,0,0,0,0,-1, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "MEDICAL KIT", "You pry open a first-aid locker in a ruined clinic.",
      0, "TAKE IT", "Medkit +1.",
      0,0,0,0,0, 0,0,1,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "ABANDONED MARKET", "An abandoned supermarket, shelves half intact.",
      1, "SEARCH SLOWLY", "You pick through carefully: +2 food, +1 water, +1 scrap.",
      0,0,0,0,0, 2,1,0,0,0,0,1,
      "GRAB AND RUN", "You grab fast but trigger an alarm... infected! Health -8.",
      -8,0,0,0,0, 1,0,0,0,0,0,0 },
    { "BITTER COLD", "Temperature plummets. Frost forms on your eyelashes.",
      0, "ENDURE", "Body temp -10.",
      0,0,-10,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "SURVIVOR'S DIARY", "You find a diary. The last entry: 'Keep going. Someone must.'",
      0, "KEEP IT", "His words give you strength. Sanity +10.",
      0,10,0,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "FERAL DOGS", "A pack of feral dogs surrounds your position, growling.",
      1, "THROW FOOD", "You toss them a ration. Food -1, they scatter.",
      0,0,0,0,0, -1,0,0,0,0,0,0,
      "STAND GROUND", "You scare most off, but one bites you. Health -8.",
      -8,-4,0,0,0, 0,0,0,0,0,0,0 },
    { "HIDDEN STASH", "Beneath the floorboards you find a survivor's hidden stash!",
      0, "TAKE IT", "Jackpot! +2 food, +1 water, +1 medkit, +1 scrap.",
      0,5,0,0,0, 2,1,1,0,0,0,1, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
    { "NIGHTMARE", "The old world comes back in your dreams - and it hurts.",
      0, "WAKE UP", "You wake up shaking. Sanity -10.",
      0,-10,0,0,0, 0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0 },
};
#define EVENT_COUNT ((int)(sizeof(EVENTS)/sizeof(EVENTS[0])))

/* ---- location loot tables ---- */
static const LootEntry LOOT_SUPERMARKET[] = {
    { IT_CANNED, 28 }, { IT_SNACK, 24 }, { IT_WATER, 22 }, { IT_SODA, 14 }, { IT_MEAL, 12 },
};
static const LootEntry LOOT_GASSTATION[] = {
    { IT_FUEL, 30 }, { IT_AMMO, 16 }, { IT_SNACK, 18 }, { IT_WATER, 16 }, { IT_SCRAP, 20 },
};
static const LootEntry LOOT_COMMUNITY[] = {
    { IT_SCRAP, 26 }, { IT_CLOTH, 24 }, { IT_CANNED, 16 }, { IT_WATER, 14 },
    { IT_MEAL, 8 }, { IT_AMMO, 12 },
};
static const LootEntry LOOT_CLINIC[] = {
    { IT_MEDKIT, 34 }, { IT_WATER, 22 }, { IT_CANNED, 14 }, { IT_SCRAP, 16 }, { IT_COFFEE, 14 },
};
static const LootEntry LOOT_WAREHOUSE[] = {
    { IT_SCRAP, 24 }, { IT_AMMO, 18 }, { IT_CANNED, 18 }, { IT_FUEL, 16 },
    { IT_CLOTH, 14 }, { IT_WATER, 10 },
};
static const Location LOCATIONS[] = {
    { "SUPERMARKET", "Shelves of food and drinks. Picking through the aisles.",
      LOOT_SUPERMARKET, 5, 35 },
    { "GAS STATION", "Pumps and a convenience store. Fuel and supplies.",
      LOOT_GASSTATION, 5, 40 },
    { "ABANDONED COMMUNITY", "Houses and apartments. Scrap, cloth and odds and ends.",
      LOOT_COMMUNITY, 6, 45 },
    { "RUINED CLINIC", "A damaged medical center. Medicine if you are lucky.",
      LOOT_CLINIC, 5, 50 },
    { "WAREHOUSE", "A big logistics depot. Mixed crates of everything.",
      LOOT_WAREHOUSE, 6, 40 },
};
#define LOC_COUNT ((int)(sizeof(LOCATIONS)/sizeof(LOCATIONS[0])))

/* ---- helpers ---- */
static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo; if (v > hi) return hi; return v;
}
static int randInt(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

static void addLog(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    vsnprintf(g.log[g.logN % MAX_LOG], 96, fmt, ap);
    va_end(ap); g.logN++;
}
static void applyStats(int h, int s, int t, int f, int w) {
    g.st.health = clampf(g.st.health + h, 0, 100);
    g.st.sanity = clampf(g.st.sanity + s, 0, 100);
    g.st.temp   = clampf(g.st.temp + t, 0, 100);
    g.st.food   = clampf(g.st.food + f, 0, 100);
    g.st.water  = clampf(g.st.water + w, 0, 100);
}
/* classic event deltas: food->canned, water->water, clothes->cloth */
static void applyInv(int food, int water, int med, int fuel,
                     int cloth, int ammo, int scrap) {
    int *f = g.inv.food, *d = g.inv.drink;
    f[0] += food; if (f[0] < 0) f[0] = 0;
    d[0] += water; if (d[0] < 0) d[0] = 0;
    g.inv.medkit += med;  if (g.inv.medkit < 0) g.inv.medkit = 0;
    g.inv.fuel   += fuel; if (g.inv.fuel   < 0) g.inv.fuel   = 0;
    g.inv.cloth  += cloth; if (g.inv.cloth < 0) g.inv.cloth = 0;
    g.inv.ammo   += ammo; if (g.inv.ammo   < 0) g.inv.ammo  = 0;
    g.inv.scrap  += scrap; if (g.inv.scrap < 0) g.inv.scrap = 0;
}
static void addItem(Item it, int qty) {
    switch (it) {
        case IT_CANNED: g.inv.food[0]  += qty; break;
        case IT_SNACK:  g.inv.food[1]  += qty; break;
        case IT_MEAL:   g.inv.food[2]  += qty; break;
        case IT_WATER:  g.inv.drink[0] += qty; break;
        case IT_SODA:   g.inv.drink[1] += qty; break;
        case IT_COFFEE: g.inv.drink[2] += qty; break;
        case IT_MEDKIT: g.inv.medkit += qty; break;
        case IT_FUEL:   g.inv.fuel   += qty; break;
        case IT_CLOTH:  g.inv.cloth  += qty; break;
        case IT_AMMO:   g.inv.ammo   += qty; break;
        case IT_SCRAP:  g.inv.scrap  += qty; break;
        default: break;
    }
}
static const char *itemName(Item it) {
    switch (it) {
        case IT_CANNED: return "canned food"; case IT_SNACK: return "snack";
        case IT_MEAL: return "hot meal"; case IT_WATER: return "water";
        case IT_SODA: return "soda"; case IT_COFFEE: return "coffee";
        case IT_MEDKIT: return "medkit"; case IT_FUEL: return "fuel";
        case IT_CLOTH: return "cloth"; case IT_AMMO: return "ammo";
        case IT_SCRAP: return "scrap"; default: return "?";
    }
}
static Item pickWeighted(const LootEntry *t, int n) {
    int total = 0; for (int i = 0; i < n; i++) total += t[i].weight;
    int r = randInt(0, total - 1);
    for (int i = 0; i < n; i++) { r -= t[i].weight; if (r < 0) return t[i].item; }
    return t[0].item;
}

/* ---- game flow ---- */
static void startGame(void) {
    int best = g.bestDay;
    memset(&g, 0, sizeof(g));
    g.bestDay = best;
    g.state = ST_PLAY; g.day = 1; g.ap = MAX_AP;
    g.st.health = 100; g.st.sanity = 100; g.st.temp = 55;
    g.st.food = 70; g.st.water = 70;
    g.inv.food[0] = 3; g.inv.drink[0] = 3; g.inv.medkit = 1;
    g.inv.fuel = 2; g.inv.cloth = 0; g.inv.ammo = 2; g.inv.scrap = 2;
    g.weather = W_CLEAR;
    addLog("Day 1. The world ended a year ago. You must endure.");
}
static void triggerEvent(int idx) { g.curEvent = idx; g.state = ST_EVENT; }
static void triggerRandomEvent(void) { triggerEvent(randInt(0, EVENT_COUNT - 1)); }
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
static void actSearchOpen(void) { g.state = ST_SEARCH; }
static void actSearchAt(int loc) {
    const Location *L = &LOCATIONS[loc];
    g.ap--; g.curLoc = loc;
    char foundList[128] = "";
    int n = randInt(1, 3);
    for (int i = 0; i < n; i++) {
        Item it = pickWeighted(L->loot, L->lootN);
        int qty = (randInt(0, 100) < 20) ? 2 : 1;
        addItem(it, qty);
        if (foundList[0]) strcat(foundList, ", ");
        strcat(foundList, itemName(it));
        if (qty > 1) { char tmp[16]; sprintf(tmp, " x%d", qty); strcat(foundList, tmp); }
    }
    addLog("At the %s: %s.", L->name, foundList);
    g.state = ST_PLAY;
    if (randInt(0, 100) < L->risk) triggerRandomEvent();
}
static void actEatOpen(void) { g.state = ST_EAT; }
static void actEatFood(int t) {
    if (g.inv.food[t] < 1) return;
    g.ap--; g.inv.food[t]--;
    if (t == 0)      { applyStats(0, 2, 0, 35, 0); addLog("You eat canned food. Fullness +35."); }
    else if (t == 1) { applyStats(0, 8, 0, 15, 0); addLog("You eat a snack. Fullness +15, sanity +8."); }
    else             { applyStats(0, 5, 6, 50, 0); addLog("A hot meal! Fullness +50, sanity +5, warm."); }
}
static void actDrinkOpen(void) { g.state = ST_DRINK; }
static void actDrinkItem(int t) {
    if (g.inv.drink[t] < 1) return;
    g.ap--; g.inv.drink[t]--;
    if (t == 0)      { applyStats(0, 0, 0, 0, 40); addLog("You drink clean water. Hydration +40."); }
    else if (t == 1) { applyStats(0, 6, 0, 0, 25); addLog("Soda. Hydration +25, sanity +6."); }
    else             { applyStats(0, 12, 15, 0, 20); addLog("Hot coffee. Hydration +20, sanity +12, warm."); }
}
static void actRest(void) {
    g.ap--; applyStats(5, 15, 0, 0, 0);
    addLog("You rest against a wall. Sanity +15, health +5.");
}
static void actFire(void) {
    if (g.inv.fuel < 1) { addLog("No fuel to burn."); return; }
    g.ap--; g.inv.fuel--; g.fire = 1;
    applyStats(0, 5, 20, 0, 0);
    addLog("You light a fire. Warmth +20, sanity +5. It will guard the night.");
}
static void actHeal(void) {
    if (g.inv.medkit < 1) { addLog("No medkits left."); return; }
    g.ap--; g.inv.medkit--; applyStats(30, 0, 0, 0, 0);
    addLog("You patch yourself up. Health +30.");
}
static void actCraftOpen(void) { g.state = ST_CRAFT; }
static void actGearOpen(void) { g.state = ST_GEAR; }

/* --- crafting recipes --- */
static void craftClothes(void) {
    if (g.inv.scrap < 3) return;
    g.ap--; g.inv.scrap -= 3; g.inv.cloth++;
    addLog("You stitch warm clothing from scrap. Clothes +1.");
    if (g.state == ST_CRAFT) g.state = ST_PLAY;
}
static void craftAmmo(void) {
    if (g.inv.scrap < 2) return;
    g.ap--; g.inv.scrap -= 2; g.inv.ammo += 3;
    addLog("You file scrap into bullets. Ammo +3.");
    if (g.state == ST_CRAFT) g.state = ST_PLAY;
}
static void craftBlanket(void) {
    if (g.inv.scrap < 2 || g.inv.cloth < 1) return;
    g.ap--; g.inv.scrap -= 2; g.inv.cloth--; g.inv.blanket++;
    addLog("You sew a blanket from cloth and scrap. Blanket +1.");
    if (g.state == ST_CRAFT) g.state = ST_PLAY;
}
static void craftMedkit(void) {
    if (g.inv.scrap < 2 || g.inv.cloth < 1) return;
    g.ap--; g.inv.scrap -= 2; g.inv.cloth--; g.inv.medkit++;
    addLog("You improvise a medkit from cloth and scrap. Medkit +1.");
    if (g.state == ST_CRAFT) g.state = ST_PLAY;
}
static void craftMeal(void) {
    if (g.inv.food[0] < 1 || g.inv.fuel < 1) return;
    g.ap--; g.inv.food[0]--; g.inv.fuel--; g.inv.food[2]++;
    addLog("You cook a proper meal. Hot Meal +1.");
    if (g.state == ST_CRAFT) g.state = ST_PLAY;
}
static void craftCoffee(void) {
    if (g.inv.drink[0] < 1 || g.inv.fuel < 1) return;
    g.ap--; g.inv.drink[0]--; g.inv.fuel--; g.inv.drink[2]++;
    addLog("You brew hot coffee. Coffee +1.");
    if (g.state == ST_CRAFT) g.state = ST_PLAY;
}
static void craftShelter(void) {
    if (g.inv.scrap < 5 || g.inv.shelter > 0) return;
    g.ap--; g.inv.scrap -= 5; g.inv.shelter = 1;
    addLog("You build a sturdy shelter. It will soften the night cold.");
    if (g.state == ST_CRAFT) g.state = ST_PLAY;
}

/* --- day cycle (balanced: health/sanity stable, slower drains) --- */
static int nightColdAmount(void) {
    int base = g.fire ? 7 : 14;
    float reduce = 1.0f;
    reduce -= clampf(g.inv.cloth * 0.12f, 0, 0.42f);   /* clothes up to -42% */
    if (g.inv.blanket > 0) reduce -= 0.12f;
    if (g.inv.shelter > 0) reduce -= 0.20f;
    if (reduce < 0.30f) reduce = 0.30f;
    return (int)(base * reduce + 0.5f);
}
static void endDay(void) {
    int nightCold = nightColdAmount();
    applyStats(0, 0, -nightCold, -12, -14);

    if (g.st.food <= 0)  { applyStats(-8, 0, 0, 0, 0); addLog("Starving! Health -8."); }
    if (g.st.water <= 0) { applyStats(-10, 0, 0, 0, 0); addLog("Dehydrated! Health -10."); }
    if (g.st.temp < 25)  { applyStats(-8, 0, 0, 0, 0); addLog("Hypothermia! Health -8."); }
    if (g.st.temp > 85)  { applyStats(-5, 0, 0, 0, 0); addLog("Overheating! Health -5."); }

    int sanityDrain = 3;
    if (g.st.temp < 30) sanityDrain += 4;
    if (g.st.health < 30) sanityDrain += 3;
    applyStats(0, -sanityDrain, 0, 0, 0);

    /* recovery when well fed, hydrated and comfortable */
    if (g.st.food > 50 && g.st.water > 50 && g.st.temp >= 35 && g.st.temp <= 75)
        applyStats(5, 3, 0, 0, 0);

    if (g.st.health <= 0) { g.overReason = 1; g.state = ST_OVER; return; }
    if (g.st.sanity <= 0) { g.overReason = 2; g.state = ST_OVER; return; }

    g.day++; g.ap = MAX_AP; g.fire = 0;
    g.weather = (Weather)randInt(0, 4);
    int wTemp = 0;
    switch (g.weather) {
        case W_CLEAR:  wTemp = 5;  break;
        case W_CLOUDY: wTemp = 0;  break;
        case W_RAIN:   wTemp = -8; break;
        case W_SNOW:   wTemp = -15; break;
        case W_STORM:  wTemp = -10; break;
    }
    if (wTemp < 0) {
        float r = 1.0f - clampf(g.inv.cloth * 0.10f, 0, 0.35f);
        if (g.inv.shelter > 0) r -= 0.10f;
        if (r < 0.4f) r = 0.4f;
        wTemp = (int)(wTemp * r);
    }
    applyStats(0, 0, wTemp, 0, 0);
    addLog("Day %d. Weather: %s.", g.day, WEATHER_NAME[g.weather]);
    if (randInt(0, 100) < 25) triggerRandomEvent();
}

/* ---- drawing helpers ---- */
static Color C_BG    = { 22, 24, 29, 255 };
static Color C_PANEL = { 33, 36, 44, 255 };
static Color C_EDGE  = { 55, 60, 72, 255 };
static Color C_AMBER = { 232, 164, 62, 255 };
static Color C_TEXT  = { 214, 210, 200, 255 };
static Color C_DIM   = { 130, 128, 122, 255 };

static char g_tip[160];
static bool g_tipShow;

static int btn(Rectangle r, const char *text, int fontSize, Color base, bool enabled, const char *tip) {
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
    if (hover && tip && tip[0]) { g_tipShow = true; snprintf(g_tip, sizeof(g_tip), "%s", tip); }
    return enabled && hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
static void drawTooltip(void) {
    if (!g_tipShow) return;
    Vector2 m = GetMousePosition();
    int fs = 13, tw = MeasureText(g_tip, fs);
    int bw = tw + 16, bh = fs + 12;
    float x = m.x + 14, y = m.y + 16;
    if (x + bw > SCREEN_W) x = SCREEN_W - bw - 4;
    if (y + bh > SCREEN_H) y = m.y - bh - 8;
    if (x < 4) x = 4; if (y < 4) y = 4;
    DrawRectangle((int)x, (int)y, bw, bh, (Color){ 12, 12, 16, 240 });
    DrawRectangleLines((int)x, (int)y, bw, bh, C_AMBER);
    DrawText(g_tip, (int)x + 8, (int)y + 6, fs, C_TEXT);
}
static void drawBar(int x, int y, int w, int h, float val, Color col, const char *label) {
    DrawText(label, x, y - 2, 14, C_DIM);
    DrawRectangle(x, y + 14, w, h, (Color){ 18, 19, 23, 255 });
    DrawRectangle(x + 1, y + 15, (int)((w - 2) * val / 100.0f), h - 2, col);
    DrawRectangleLines(x, y + 14, w, h, C_EDGE);
    char buf[16]; sprintf(buf, "%d", (int)(val + 0.5f));
    DrawText(buf, x + w + 8, y + 12, 15, C_TEXT);
}
static Color tempColor(float t) {
    if (t < 25) return (Color){ 90, 130, 220, 255 };
    if (t < 35) return (Color){ 120, 170, 220, 255 };
    if (t <= 75) return (Color){ 235, 150, 70, 255 };
    return (Color){ 220, 90, 60, 255 };
}

/* ---- scene ---- */
static void drawScene(Rectangle r, float t) {
    BeginScissorMode((int)r.x, (int)r.y, (int)r.width, (int)r.height);
    Color skyTop = (Color){ 30, 32, 44, 255 }, skyBot = (Color){ 70, 58, 52, 255 };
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
    DrawCircle((int)(r.x + r.width * 0.78f), (int)(r.y + r.height * 0.22f), 22,
               g.weather == W_CLEAR ? (Color){ 226, 190, 120, 160 } : (Color){ 150, 150, 150, 60 });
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
        DrawRectangle(bx + bw / 3, baseY - bh - 10, bw / 4, 10, bld);
        for (int wy = baseY - bh + 12; wy < baseY - 12; wy += 18)
            for (int wx = bx + 8; wx < bx + bw - 8; wx += 16)
                if ((wx * 7 + wy * 13) % 5 == 0)
                    DrawRectangle(wx, wy, 6, 8, (Color){ 90, 80, 50, 120 });
    }
    DrawRectangle((int)r.x, baseY, (int)r.width, (int)(r.y + r.height - baseY), (Color){ 44, 40, 36, 255 });
    DrawRectangle((int)r.x, baseY, (int)r.width, 3, (Color){ 60, 55, 48, 255 });
    if (g.fire) {
        int fx = (int)(r.x + r.width * 0.30f), fy = baseY + 14;
        DrawRectangle(fx - 14, fy + 6, 28, 5, (Color){ 70, 50, 35, 255 });
        for (int i = 0; i < 5; i++) {
            float fl = sinf(t * 9 + i * 1.7f) * 3;
            int fh = 16 + i * 4 + (int)fl;
            Color fc = i < 2 ? (Color){ 250, 220, 120, 230 } : (Color){ 240, 130, 40, 200 };
            DrawRectangle(fx - 6 + i * 3, fy - fh, 5, fh, fc);
        }
        DrawCircle(fx, fy - 24, 26 + (int)(sinf(t * 6) * 3), (Color){ 250, 180, 80, 36 });
    }
    if (g.weather == W_RAIN || g.weather == W_STORM) {
        for (int i = 0; i < 40; i++) {
            float px = fmodf(i * 97.3f + t * 260, (float)r.width);
            float py = fmodf(i * 53.7f + t * 420, (float)r.height);
            DrawLine((int)(r.x + px), (int)(r.y + py), (int)(r.x + px) - 3, (int)(r.y + py) + 10,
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

/* ---- HUD ---- */
static void drawHeader(void) {
    DrawRectangle(0, 0, SCREEN_W, 56, C_PANEL);
    DrawRectangle(0, 55, SCREEN_W, 1, C_EDGE);
    DrawText("DOOMSDAY SURVIVAL", 16, 16, 22, C_AMBER);
    char dayBuf[32]; sprintf(dayBuf, "DAY %d", g.day);
    DrawText(dayBuf, (SCREEN_W - MeasureText(dayBuf, 24)) / 2, 15, 24, C_TEXT);
    char right[128];
    sprintf(right, "%s   |   ACTION POINTS: %d/%d", WEATHER_NAME[g.weather], g.ap, MAX_AP);
    DrawText(right, SCREEN_W - MeasureText(right, 16) - 16, 20, 16, C_DIM);
}
static void drawStats(void) {
    int x = 16, y = 68;
    drawBar(x, y, 190, 12, g.st.health, (Color){ 110, 170, 90, 255 }, "HEALTH"); y += 40;
    drawBar(x, y, 190, 12, g.st.sanity, (Color){ 130, 140, 210, 255 }, "SANITY"); y += 40;
    drawBar(x, y, 190, 12, g.st.temp, tempColor(g.st.temp), "BODY TEMP"); y += 40;
    drawBar(x, y, 190, 12, g.st.food, (Color){ 200, 180, 90, 255 }, "FULLNESS"); y += 40;
    drawBar(x, y, 190, 12, g.st.water, (Color){ 90, 150, 220, 255 }, "HYDRATION"); y += 40;
    char buf[64]; sprintf(buf, "Temp: %.1f C", 34.0f + g.st.temp * 0.06f);
    DrawText(buf, x, y, 14, C_DIM);
}
static void invRow(int x, int y, const char *name, int val) {
    DrawText(name, x, y, 13, C_TEXT);
    char buf[16]; sprintf(buf, "x%d", val);
    DrawText(buf, x + 108, y, 13, val > 0 ? C_AMBER : C_DIM);
}
static void drawInventory(void) {
    int x = 16, y = 296;
    DrawRectangle(8, 272, 284, 260, C_PANEL);
    DrawRectangleLines(8, 272, 284, 260, C_EDGE);
    DrawText("SUPPLIES", x, y - 22, 18, C_AMBER);
    /* GEAR button in the panel header */
    if (btn((Rectangle){ 214, 276, 72, 22 }, "GEAR", 12, (Color){ 50, 60, 60, 255 }, true,
            "View your clothing, blanket and shelter warmth.")) actGearOpen();

    int lx = 16, rx = 152;
    DrawText("FOOD", lx, y - 2, 12, C_DIM);
    invRow(lx, y + 14, "Canned Food", g.inv.food[0]);
    invRow(lx, y + 32, "Snack", g.inv.food[1]);
    invRow(lx, y + 50, "Hot Meal", g.inv.food[2]);
    DrawText("WATER", lx, y + 72, 12, C_DIM);
    invRow(lx, y + 88, "Clean Water", g.inv.drink[0]);
    invRow(lx, y + 106, "Soda", g.inv.drink[1]);
    invRow(lx, y + 124, "Coffee", g.inv.drink[2]);

    DrawText("GEAR", rx, y - 2, 12, C_DIM);
    invRow(rx, y + 14, "Medkit", g.inv.medkit);
    invRow(rx, y + 32, "Fuel", g.inv.fuel);
    invRow(rx, y + 50, "Clothes", g.inv.cloth);
    invRow(rx, y + 68, "Ammo", g.inv.ammo);
    invRow(rx, y + 86, "Scrap", g.inv.scrap);
    invRow(rx, y + 104, "Blanket", g.inv.blanket);
    invRow(rx, y + 122, "Shelter", g.inv.shelter);
    if (g.fire) DrawText("* Fire burning tonight *", lx, y + 150, 12, (Color){ 240, 150, 60, 255 });
}
static void drawLog(void) {
    DrawRectangle(308, 296, 644, 116, C_PANEL);
    DrawRectangleLines(308, 296, 644, 116, C_EDGE);
    int start = g.logN > MAX_LOG ? g.logN - MAX_LOG : 0;
    for (int i = 0; i < MAX_LOG; i++) {
        int idx = start + i;
        if (idx >= g.logN) break;
        DrawText(g.log[idx % MAX_LOG], 320, 306 + i * 18, 13,
                 idx == g.logN - 1 ? C_TEXT : C_DIM);
    }
}
static void drawActions(void) {
    int bw = 152, bh = 48, gap = 8;
    int x0 = 314, y0 = 424;
    bool can = g.ap > 0 && g.state == ST_PLAY;
    if (btn((Rectangle){ x0, y0, bw, bh }, "SEARCH", 16, (Color){ 60, 70, 50, 255 }, can,
            "Pick a location to scavenge. Costs 1 AP.")) actSearchOpen();
    if (btn((Rectangle){ x0 + bw + gap, y0, bw, bh }, "EAT", 16, (Color){ 70, 62, 40, 255 }, can && (g.inv.food[0]+g.inv.food[1]+g.inv.food[2]) > 0,
            "Choose a food to eat. Costs 1 AP.")) actEatOpen();
    if (btn((Rectangle){ x0 + 2 * (bw + gap), y0, bw, bh }, "DRINK", 16, (Color){ 45, 60, 80, 255 }, can && (g.inv.drink[0]+g.inv.drink[1]+g.inv.drink[2]) > 0,
            "Choose a drink. Costs 1 AP.")) actDrinkOpen();
    if (btn((Rectangle){ x0 + 3 * (bw + gap), y0, bw, bh }, "REST", 16, (Color){ 55, 55, 75, 255 }, can,
            "Sanity +15, Health +5. Costs 1 AP.")) actRest();
    int y1 = y0 + bh + gap;
    if (btn((Rectangle){ x0, y1, bw, bh }, "MAKE FIRE", 16, (Color){ 80, 50, 30, 255 }, can && g.inv.fuel > 0,
            "Warmth +20, Sanity +5. Burns 1 fuel, guards the night.")) actFire();
    if (btn((Rectangle){ x0 + bw + gap, y1, bw, bh }, "HEAL", 16, (Color){ 80, 40, 40, 255 }, can && g.inv.medkit > 0,
            "Health +30. Uses 1 medkit.")) actHeal();
    if (btn((Rectangle){ x0 + 2 * (bw + gap), y1, bw, bh }, "CRAFT", 16, (Color){ 50, 60, 60, 255 }, can,
            "Craft clothes, ammo, blankets, meals and more.")) actCraftOpen();
    if (btn((Rectangle){ x0 + 3 * (bw + gap), y1, bw, bh }, "END DAY", 16, (Color){ 90, 70, 40, 255 }, g.state == ST_PLAY,
            "Sleep. The night drains food, water and warmth.")) endDay();
}

/* ---- overlay screens ---- */
static void drawEventScreen(void) {
    const Event *e = &EVENTS[g.curEvent];
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 0, 170 });
    Rectangle box = { 130, 130, 700, 280 };
    DrawRectangleRec(box, C_PANEL);
    DrawRectangleLinesEx(box, 2, C_AMBER);
    DrawText(e->title, 160, 156, 26, C_AMBER);
    DrawText(e->desc, 160, 200, 17, C_TEXT);
    if (e->hasChoice) {
        if (btn((Rectangle){ 160, 290, 300, 56 }, e->optA, 18, (Color){ 60, 70, 50, 255 }, true, e->resA))
            applyEventChoice(0);
        if (btn((Rectangle){ 500, 290, 300, 56 }, e->optB, 18, (Color){ 80, 50, 40, 255 }, true, e->resB))
            applyEventChoice(1);
    } else {
        if (btn((Rectangle){ 330, 290, 300, 56 }, e->optA, 18, (Color){ 60, 70, 50, 255 }, true, e->resA))
            applyEventChoice(0);
    }
    DrawText("Hover an option to preview its outcome.", 160, 370, 13, C_DIM);
}
static void drawCraftScreen(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 0, 170 });
    Rectangle box = { 180, 90, 600, 380 };
    DrawRectangleRec(box, C_PANEL);
    DrawRectangleLinesEx(box, 2, C_AMBER);
    DrawText("CRAFTING", 210, 112, 24, C_AMBER);
    char res[64]; sprintf(res, "Scrap: %d   Cloth: %d   Fuel: %d", g.inv.scrap, g.inv.cloth, g.inv.fuel);
    DrawText(res, 400, 118, 14, C_DIM);
    bool can = g.ap > 0;
    int cx = 210, cy = 150, cw = 270, ch = 40, gx = 10, gy = 8;
    struct { const char *name, *tip; bool ok; void (*fn)(void); } recipes[] = {
        { "Clothes (3 scrap)", "Warm clothing: softens night cold. Costs 3 scrap.", can && g.inv.scrap >= 3, craftClothes },
        { "Ammo (2 scrap)", "3 bullets. Costs 2 scrap.", can && g.inv.scrap >= 2, craftAmmo },
        { "Blanket (2 scrap + 1 cloth)", "Extra warmth at night. Costs 2 scrap + 1 cloth.", can && g.inv.scrap >= 2 && g.inv.cloth >= 1, craftBlanket },
        { "Medkit (2 scrap + 1 cloth)", "A healing kit. Costs 2 scrap + 1 cloth.", can && g.inv.scrap >= 2 && g.inv.cloth >= 1, craftMedkit },
        { "Cook Meal (1 canned + 1 fuel)", "A hot meal: +50 fullness. Costs 1 canned + 1 fuel.", can && g.inv.food[0] >= 1 && g.inv.fuel >= 1, craftMeal },
        { "Brew Coffee (1 water + 1 fuel)", "Hot coffee: warmth and sanity. Costs 1 water + 1 fuel.", can && g.inv.drink[0] >= 1 && g.inv.fuel >= 1, craftCoffee },
        { "Build Shelter (5 scrap)", "A sturdy shelter: big night-cold reduction. Costs 5 scrap.", can && g.inv.scrap >= 5 && g.inv.shelter == 0, craftShelter },
    };
    int n = (int)(sizeof(recipes)/sizeof(recipes[0]));
    for (int i = 0; i < n; i++) {
        int col = i % 2, row = i / 2;
        Rectangle r = { cx + col * (cw + gx), cy + row * (ch + gy), cw, ch };
        if (btn(r, recipes[i].name, 13, (Color){ 55, 62, 55, 255 }, recipes[i].ok, recipes[i].tip))
            recipes[i].fn();
    }
    if (btn((Rectangle){ 400, 424, 160, 30 }, "BACK", 14, C_PANEL, true, "")) g.state = ST_PLAY;
}
static void drawSearchScreen(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 0, 170 });
    Rectangle box = { 180, 90, 600, 380 };
    DrawRectangleRec(box, C_PANEL);
    DrawRectangleLinesEx(box, 2, C_AMBER);
    DrawText("WHERE DO YOU SEARCH?", 210, 112, 24, C_AMBER);
    DrawText("Each place holds different supplies. Costs 1 AP.", 210, 146, 14, C_DIM);
    bool can = g.ap > 0;
    int cx = 210, cy = 176, cw = 270, ch = 52, gx = 10, gy = 10;
    for (int i = 0; i < LOC_COUNT; i++) {
        int col = i % 2, row = i / 2;
        Rectangle r = { cx + col * (cw + gx), cy + row * (ch + gy), cw, ch };
        char tip[160]; snprintf(tip, sizeof(tip), "%s  (risk %d%%)", LOCATIONS[i].desc, LOCATIONS[i].risk);
        if (btn(r, LOCATIONS[i].name, 15, (Color){ 60, 70, 50, 255 }, can, tip)) actSearchAt(i);
    }
    if (btn((Rectangle){ 400, 424, 160, 30 }, "BACK", 14, C_PANEL, true, "")) g.state = ST_PLAY;
}

static void drawGearScreen(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 0, 170 });
    Rectangle box = { 180, 90, 600, 380 };
    DrawRectangleRec(box, C_PANEL);
    DrawRectangleLinesEx(box, 2, C_AMBER);
    DrawText("YOUR GEAR", 210, 112, 24, C_AMBER);
    DrawText("Warmth gear you own. Each piece softens the night cold.", 210, 146, 14, C_DIM);

    int y = 186;
    struct { const char *name, *desc; int have; } gear[] = {
        { "Clothes", "Layered warm clothing. Each piece reduces night cold by ~12%.", g.inv.cloth },
        { "Blanket", "A thick blanket. Reduces night cold by 12%.", g.inv.blanket },
        { "Shelter", "A sturdy shelter. Reduces night cold by 20%.", g.inv.shelter },
    };
    for (int i = 0; i < 3; i++) {
        bool have = gear[i].have > 0;
        DrawRectangle(210, y, 540, 56, have ? (Color){ 45, 52, 45, 255 } : (Color){ 36, 38, 42, 255 });
        DrawRectangleLines(210, y, 540, 56, have ? C_AMBER : C_EDGE);
        DrawText(gear[i].name, 226, y + 8, 16, have ? C_TEXT : C_DIM);
        char cnt[32]; sprintf(cnt, have ? "OWNED x%d" : "NOT OWNED", gear[i].have);
        DrawText(cnt, 226, y + 30, 12, have ? C_AMBER : C_DIM);
        DrawText(gear[i].desc, 360, y + 20, 12, C_DIM);
        y += 64;
    }
    if (btn((Rectangle){ 400, 424, 160, 30 }, "BACK", 14, C_PANEL, true, "")) g.state = ST_PLAY;
}

static void drawEatScreen(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 0, 170 });
    Rectangle box = { 230, 140, 500, 260 };
    DrawRectangleRec(box, C_PANEL);
    DrawRectangleLinesEx(box, 2, C_AMBER);
    DrawText("EAT SOMETHING", 260, 162, 22, C_AMBER);
    struct { const char *name; int qty; const char *tip; void (*fn)(int); } foods[] = {
        { "Canned Food", g.inv.food[0], "Fullness +35, sanity +2.", actEatFood },
        { "Snack", g.inv.food[1], "Fullness +15, sanity +8.", actEatFood },
        { "Hot Meal", g.inv.food[2], "Fullness +50, sanity +5, warmth +6.", actEatFood },
    };
    for (int i = 0; i < 3; i++) {
        char buf[96]; sprintf(buf, "%s  (x%d)", foods[i].name, foods[i].qty);
        bool ok = foods[i].qty > 0 && g.ap > 0;
        if (btn((Rectangle){ 260, 200 + i * 56, 440, 44 }, buf, 15,
                (Color){ 70, 62, 40, 255 }, ok, foods[i].tip)) foods[i].fn(i);
    }
    if (btn((Rectangle){ 400, 360, 160, 30 }, "BACK", 14, C_PANEL, true, "")) g.state = ST_PLAY;
}
static void drawDrinkScreen(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 0, 170 });
    Rectangle box = { 230, 140, 500, 260 };
    DrawRectangleRec(box, C_PANEL);
    DrawRectangleLinesEx(box, 2, C_AMBER);
    DrawText("DRINK SOMETHING", 260, 162, 22, C_AMBER);
    struct { const char *name; int qty; const char *tip; void (*fn)(int); } drinks[] = {
        { "Clean Water", g.inv.drink[0], "Hydration +40.", actDrinkItem },
        { "Soda", g.inv.drink[1], "Hydration +25, sanity +6.", actDrinkItem },
        { "Coffee", g.inv.drink[2], "Hydration +20, sanity +12, warmth +15.", actDrinkItem },
    };
    for (int i = 0; i < 3; i++) {
        char buf[96]; sprintf(buf, "%s  (x%d)", drinks[i].name, drinks[i].qty);
        bool ok = drinks[i].qty > 0 && g.ap > 0;
        if (btn((Rectangle){ 260, 200 + i * 56, 440, 44 }, buf, 15,
                (Color){ 45, 60, 80, 255 }, ok, drinks[i].tip)) drinks[i].fn(i);
    }
    if (btn((Rectangle){ 400, 360, 160, 30 }, "BACK", 14, C_PANEL, true, "")) g.state = ST_PLAY;
}

/* ---- menu & game over ---- */
static void drawMenu(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, C_BG);
    DrawText("DOOMSDAY", (SCREEN_W - MeasureText("DOOMSDAY", 52)) / 2, 120, 52, C_AMBER);
    DrawText("SURVIVAL", (SCREEN_W - MeasureText("SURVIVAL", 52)) / 2, 176, 52, C_TEXT);
    DrawText("Scavenge. Craft. Endure.", (SCREEN_W - MeasureText("Scavenge. Craft. Endure.", 18)) / 2, 250, 18, C_DIM);
    char best[64]; sprintf(best, "Best run: %d days", g.bestDay);
    DrawText(best, (SCREEN_W - MeasureText(best, 16)) / 2, 286, 16, C_DIM);
    if (btn((Rectangle){ (SCREEN_W - 220) / 2, 330, 220, 56 }, "START", 22, (Color){ 60, 70, 50, 255 }, true,
            "Begin your survival.")) startGame();
    DrawText("A post-apocalyptic survival game", (SCREEN_W - MeasureText("A post-apocalyptic survival game", 13)) / 2, 420, 13, C_DIM);
}
static void drawGameOver(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 0, 0, 0, 200 });
    Rectangle box = { 230, 130, 500, 280 };
    DrawRectangleRec(box, C_PANEL);
    DrawRectangleLinesEx(box, 2, C_AMBER);
    const char *titles[] = { "", "YOU DIED", "YOUR MIND BROKE" };
    const char *descs[] = { "", "Your body gave out. The wasteland claims another.",
                            "The darkness won. You forgot why you survived." };
    DrawText(titles[g.overReason], (SCREEN_W - MeasureText(titles[g.overReason], 32)) / 2, 170, 32, C_AMBER);
    DrawText(descs[g.overReason], (SCREEN_W - MeasureText(descs[g.overReason], 14)) / 2, 220, 14, C_TEXT);
    char buf[64]; sprintf(buf, "You survived %d day%s.", g.day, g.day > 1 ? "s" : "");
    DrawText(buf, (SCREEN_W - MeasureText(buf, 18)) / 2, 256, 18, C_TEXT);
    sprintf(buf, "Best run: %d days", g.bestDay);
    DrawText(buf, (SCREEN_W - MeasureText(buf, 14)) / 2, 288, 14, C_DIM);
    if (btn((Rectangle){ 370, 330, 220, 46 }, "TRY AGAIN", 18, (Color){ 60, 70, 50, 255 }, true,
            "Start a new run.")) startGame();
}

/* ---- main ---- */
int main(void) {
    InitWindow(SCREEN_W, SCREEN_H, "Doomsday Survival");
    InitAudioDevice();
    SetTargetFPS(60);
    memset(&g, 0, sizeof(g));
    g.bestDay = 0;
    srand((unsigned)time(NULL));

    while (!WindowShouldClose()) {
        g_tipShow = false;
        float t = (float)GetTime();

        if (g.state == ST_PLAY && g.ap <= 0) {
            /* auto prompt: nothing left to do */
        }

        BeginDrawing();
        ClearBackground(C_BG);

        switch (g.state) {
            case ST_MENU: drawMenu(); break;
            case ST_PLAY:
                drawHeader();
                drawStats();
                drawInventory();
                drawScene((Rectangle){ 308, 68, 644, 216 }, t);
                drawLog();
                drawActions();
                break;
            case ST_EVENT: drawHeader(); drawStats(); drawInventory(); drawScene((Rectangle){ 308, 68, 644, 216 }, t); drawLog(); drawActions(); drawEventScreen(); break;
            case ST_CRAFT: drawHeader(); drawStats(); drawInventory(); drawScene((Rectangle){ 308, 68, 644, 216 }, t); drawLog(); drawActions(); drawCraftScreen(); break;
            case ST_SEARCH: drawHeader(); drawStats(); drawInventory(); drawScene((Rectangle){ 308, 68, 644, 216 }, t); drawLog(); drawActions(); drawSearchScreen(); break;
            case ST_EAT: drawHeader(); drawStats(); drawInventory(); drawScene((Rectangle){ 308, 68, 644, 216 }, t); drawLog(); drawActions(); drawEatScreen(); break;
            case ST_DRINK: drawHeader(); drawStats(); drawInventory(); drawScene((Rectangle){ 308, 68, 644, 216 }, t); drawLog(); drawActions(); drawDrinkScreen(); break;
            case ST_GEAR: drawHeader(); drawStats(); drawInventory(); drawScene((Rectangle){ 308, 68, 644, 216 }, t); drawLog(); drawActions(); drawGearScreen(); break;
            case ST_OVER: drawHeader(); drawStats(); drawInventory(); drawScene((Rectangle){ 308, 68, 644, 216 }, t); drawLog(); drawActions(); drawGameOver(); break;
            default: break;
        }

        if (g.state != ST_OVER && g.st.health <= 0) { g.overReason = 1; g.state = ST_OVER; }
        else if (g.state != ST_OVER && g.st.sanity <= 0) { g.overReason = 2; g.state = ST_OVER; }
        if (g.state == ST_OVER && g.day > g.bestDay) g.bestDay = g.day;

        drawTooltip();
        EndDrawing();
    }
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
