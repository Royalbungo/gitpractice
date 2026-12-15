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
#define PROLOGUE_AP 6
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
    int prologue, prologueHint;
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
    g.state = ST_PLAY;
    g.prologue = 1; g.day = 0; g.ap = PROLOGUE_AP;
    g.st.health = 100; g.st.sanity = 100; g.st.temp = 55;
    g.st.food = 70; g.st.water = 70;
    g.inv.food[0] = 3; g.inv.drink[0] = 3; g.inv.medkit = 1;
    g.inv.fuel = 2; g.inv.cloth = 0; g.inv.ammo = 2; g.inv.scrap = 2;
    g.weather = W_CLEAR;
    addLog("PROLOGUE: The world ended a year ago. You are alone.");
    addLog("Scavenge supplies first - you have %d action points.", PROLOGUE_AP);
    addLog("When you are ready, press BEGIN SURVIVAL to start Day 1.");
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
/* weather temperature effect on the body (clothes and shelter soften it) */
static void applyWeatherTemp(void) {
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
    applyWeatherTemp();
    addLog("Day %d. Weather: %s.", g.day, WEATHER_NAME[g.weather]);
    if (randInt(0, 100) < 25) triggerRandomEvent();
}

/* leave the prologue and start the real survival */
static void beginSurvival(void) {
    g.prologue = 0;
    g.day = 1;
    g.ap = MAX_AP;
    g.weather = (Weather)randInt(0, 4);
    applyWeatherTemp();
    addLog("Day 1. The real fight begins. Weather: %s.", WEATHER_NAME[g.weather]);
}

/* ================= VISUAL STYLE ================= */
static Color C_BG1    = { 15, 17, 25, 255 };
static Color C_BG2    = { 27, 29, 40, 255 };
static Color C_PANEL  = { 30, 33, 45, 255 };
static Color C_PANEL2 = { 40, 44, 58, 255 };
static Color C_EDGE   = { 64, 70, 90, 255 };
static Color C_AMBER  = { 235, 168, 66, 255 };
static Color C_TEXT   = { 224, 220, 210, 255 };
static Color C_DIM    = { 140, 138, 132, 255 };
static Color C_DARK   = { 12, 13, 18, 255 };
static float flerp(float a, float b, float t) { return a + (b - a) * t; }

static float disp[5];     /* animated stat bar values */
static float hoverA[64];  /* per-button hover glow animation */
static float eventT = 0;  /* overlay slide-in progress */
static int prevState = ST_MENU;

static char g_tip[160];
static bool g_tipShow;

static void panel(Rectangle r) {
    DrawRectangleRounded(r, 0.06f, 10, C_PANEL);
    DrawRectangleRoundedLinesEx(r, 0.06f, 10, 1.5f, C_EDGE);
}
static void glowText(const char *text, int x, int y, int size, Color col) {
    DrawText(text, x + 2, y + 2, size, (Color){ 0, 0, 0, 120 });
    DrawText(text, x, y, size, col);
}
static int btn(Rectangle r, const char *text, int fontSize, Color base, bool enabled, const char *tip, int id) {
    if (id < 0 || id >= 64) id = 0;
    Vector2 m = GetMousePosition();
    bool hover = enabled && CheckCollisionPointRec(m, r);
    hoverA[id] = flerp(hoverA[id], hover ? 1.0f : 0.0f, 0.3f);
    float h = hoverA[id];
    Color fill = enabled ? ColorLerp(base, ColorBrightness(base, 0.4f), h)
                         : (Color){ 36, 38, 46, 255 };
    DrawRectangleRounded(r, 0.14f, 10, fill);
    if (enabled) {
        Color bc = h > 0.05f ? ColorAlpha(C_AMBER, 0.35f + 0.6f * h) : ColorAlpha(C_AMBER, 0.45f);
        DrawRectangleRoundedLinesEx(r, 0.14f, 10, 1.5f + h, bc);
    } else {
        DrawRectangleRoundedLinesEx(r, 0.14f, 10, 1.5f, C_EDGE);
    }
    int tw = MeasureText(text, fontSize);
    DrawText(text, (int)(r.x + (r.width - tw) / 2),
             (int)(r.y + (r.height - fontSize) / 2), fontSize, enabled ? C_TEXT : C_DIM);
    if (hover && tip && tip[0]) { g_tipShow = true; snprintf(g_tip, sizeof(g_tip), "%s", tip); }
    return enabled && hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}
static void drawTooltip(void) {
    if (!g_tipShow) return;
    Vector2 m = GetMousePosition();
    int fs = 13, tw = MeasureText(g_tip, fs);
    int bw = tw + 18, bh = fs + 14;
    float x = m.x + 14, y = m.y + 18;
    if (x + bw > SCREEN_W) x = SCREEN_W - bw - 4;
    if (y + bh > SCREEN_H) y = m.y - bh - 10;
    if (x < 4) x = 4; if (y < 4) y = 4;
    DrawRectangleRounded((Rectangle){ x, y, bw, bh }, 0.2f, 6, (Color){ 10, 10, 14, 245 });
    DrawRectangleRoundedLinesEx((Rectangle){ x, y, bw, bh }, 0.2f, 6, 1.5f, ColorAlpha(C_AMBER, 0.8f));
    DrawText(g_tip, (int)x + 9, (int)y + 7, fs, C_TEXT);
}
/* stat icons: 0 heart, 1 mind, 2 thermometer, 3 bowl, 4 droplet */
static void statIcon(int type, float x, float y, Color col) {
    switch (type) {
        case 0: /* heart */
            DrawCircle((int)(x + 3), (int)(y + 3), 3, col);
            DrawCircle((int)(x + 7), (int)(y + 3), 3, col);
            DrawTriangle((Vector2){ x, y + 4 }, (Vector2){ x + 10, y + 4 }, (Vector2){ x + 5, y + 11 }, col);
            break;
        case 1: /* mind: ring + dot */
            DrawCircleLines((int)(x + 5), (int)(y + 5), 5, col);
            DrawCircle((int)(x + 5), (int)(y + 5), 2, col);
            break;
        case 2: /* thermometer */
            DrawRectangleRounded((Rectangle){ x + 3, y, 4, 8 }, 0.5f, 2, col);
            DrawCircle((int)(x + 5), (int)(y + 9), 3, col);
            break;
        case 3: /* bowl */
            DrawCircleSector((Vector2){ x + 5, y + 3 }, 5, 0, 180, 12, col);
            DrawRectangle((int)x, (int)(y + 8), 10, 2, col);
            break;
        case 4: /* droplet */
            DrawTriangle((Vector2){ x + 5, y }, (Vector2){ x + 1, y + 6 }, (Vector2){ x + 9, y + 6 }, col);
            DrawCircle((int)(x + 5), (int)(y + 6), 4, col);
            break;
    }
}
static void drawBar(int x, int y, int w, float val, float dv, Color col, const char *label, int icon) {
    statIcon(icon, x, y - 3, col);
    DrawText(label, x + 16, y - 2, 13, C_DIM);
    char buf[16]; sprintf(buf, "%d", (int)(val + 0.5f));
    int tw = MeasureText(buf, 14);
    DrawText(buf, x + w - tw, y - 2, 14, C_TEXT);
    Rectangle tr = { x, y + 14, w, 12 };
    DrawRectangleRounded(tr, 0.5f, 6, C_DARK);
    float fw = (w - 2) * clampf(dv, 0, 100) / 100.0f;
    if (fw > 3) {
        DrawRectangleRounded((Rectangle){ x + 1, y + 15, fw, 10 }, 0.5f, 5, col);
        DrawRectangleRounded((Rectangle){ x + 1, y + 15, fw, 4 }, 0.5f, 3, ColorAlpha(ColorBrightness(col, 0.45f), 0.55f));
    }
    DrawRectangleRoundedLinesEx(tr, 0.5f, 6, 1, C_EDGE);
}
static Color tempColor(float t) {
    if (t < 25) return (Color){ 96, 140, 225, 255 };
    if (t < 35) return (Color){ 130, 175, 225, 255 };
    if (t <= 75) return (Color){ 240, 155, 70, 255 };
    return (Color){ 225, 92, 60, 255 };
}

/* ================= SCENE ================= */
static void drawScene(Rectangle r, float t) {
    BeginScissorMode((int)r.x, (int)r.y, (int)r.width, (int)r.height);

    /* sky gradient by weather */
    Color skyTop = { 26, 28, 42, 255 }, skyBot = { 74, 58, 50, 255 };
    switch (g.weather) {
        case W_CLOUDY: skyTop = (Color){ 34, 36, 46, 255 }; skyBot = (Color){ 66, 62, 60, 255 }; break;
        case W_RAIN:   skyTop = (Color){ 30, 34, 46, 255 }; skyBot = (Color){ 54, 58, 66, 255 }; break;
        case W_SNOW:   skyTop = (Color){ 56, 60, 74, 255 }; skyBot = (Color){ 116, 118, 126, 255 }; break;
        case W_STORM:  skyTop = (Color){ 34, 44, 38, 255 }; skyBot = (Color){ 70, 82, 58, 255 }; break;
        default: break;
    }
    DrawRectangleGradientV((int)r.x, (int)r.y, (int)r.width, (int)r.height, skyTop, skyBot);

    /* stars on clear nights */
    if (g.weather == W_CLEAR || g.weather == W_CLOUDY) {
        for (int i = 0; i < 46; i++) {
            float sx = r.x + fmodf(i * 137.5f, r.width);
            float sy = r.y + fmodf(i * 61.8f, r.height * 0.5f);
            float tw = 0.35f + 0.65f * fabsf(sinf(t * 1.6f + i * 2.1f));
            DrawCircle((int)sx, (int)sy, 1, ColorAlpha((Color){ 235, 235, 245, 255 }, tw * 0.7f));
        }
    }
    /* moon / sun disc */
    int mx = (int)(r.x + r.width * 0.80f), my = (int)(r.y + r.height * 0.20f);
    if (g.weather == W_CLEAR) {
        DrawCircleGradient(mx, my, 34, ColorAlpha((Color){ 240, 210, 140, 255 }, 0.5f), ColorAlpha((Color){ 240, 210, 140, 255 }, 0));
        DrawCircle(mx, my, 16, (Color){ 236, 214, 160, 255 });
        DrawCircle(mx - 5, my - 4, 3, (Color){ 214, 192, 140, 255 });
        DrawCircle(mx + 6, my + 5, 2, (Color){ 214, 192, 140, 255 });
    } else {
        DrawCircleGradient(mx, my, 30, ColorAlpha((Color){ 160, 160, 165, 255 }, 0.25f), ColorAlpha((Color){ 160, 160, 165, 255 }, 0));
        DrawCircle(mx, my, 13, (Color){ 150, 150, 155, 200 });
    }

    int baseY = (int)(r.y + r.height * 0.80f);

    /* far skyline silhouette */
    float sc = r.width / 660.0f;
    Color far = ColorLerp(skyBot, (Color){ 10, 11, 16, 255 }, 0.55f);
    int fx[] = { 0, 70, 150, 240, 330, 420, 520, 600 };
    int fh[] = { 60, 95, 55, 85, 50, 100, 65, 80 };
    for (int i = 0; i < 8; i++) {
        int bx = (int)(r.x + fx[i] * sc);
        int bw = (int)(60 * sc);
        DrawRectangle(bx, baseY - fh[i], bw, fh[i], far);
    }

    /* near ruined buildings */
    Color bld = (Color){ 18, 19, 26, 255 };
    Color bldLit = (Color){ 26, 27, 36, 255 };
    int xs[]  = { 0, 62, 132, 212, 282, 362, 432, 502, 572 };
    int hs[]  = { 92, 142, 72, 122, 62, 152, 96, 132, 76 };
    int ws[]  = { 56, 66, 76, 66, 78, 66, 66, 66, 90 };
    for (int i = 0; i < 9; i++) {
        int bx = (int)(r.x + xs[i] * sc);
        int bw = (int)(ws[i] * sc);
        int bh = hs[i];
        DrawRectangle(bx, baseY - bh, bw, bh, i % 2 ? bld : bldLit);
        /* broken roof notch */
        DrawRectangle(bx + bw / 3, baseY - bh - 9, bw / 4, 9, i % 2 ? bld : bldLit);
        /* jagged top edge */
        DrawRectangle(bx + bw - 10, baseY - bh - 5, 10, 5, skyBot);
        /* windows, some lit and flickering */
        for (int wy = baseY - bh + 12; wy < baseY - 12; wy += 17)
            for (int wx = bx + 7; wx < bx + bw - 8; wx += 15) {
                int seed = (wx * 7 + wy * 13) % 6;
                if (seed == 0) {
                    float fl = 0.5f + 0.5f * fabsf(sinf(t * 2.5f + wx));
                    DrawRectangle(wx, wy, 6, 8, ColorAlpha((Color){ 235, 180, 90, 255 }, 0.35f + 0.4f * fl));
                } else if (seed == 1) {
                    DrawRectangle(wx, wy, 6, 8, (Color){ 60, 62, 74, 255 });
                }
            }
    }

    /* ground */
    DrawRectangleGradientV((int)r.x, baseY, (int)r.width, (int)(r.y + r.height - baseY),
                           (Color){ 48, 43, 38, 255 }, (Color){ 30, 27, 24, 255 });
    DrawRectangle((int)r.x, baseY, (int)r.width, 2, (Color){ 66, 60, 52, 255 });
    /* rubble */
    for (int i = 0; i < 26; i++) {
        int gx = (int)r.x + (i * 53) % (int)r.width;
        int gy = baseY + 6 + (i * 29) % ((int)(r.y + r.height - baseY) - 8);
        DrawRectangle(gx, gy, 3 + i % 4, 2, (Color){ 70, 64, 56, 200 });
    }

    /* campfire */
    if (g.fire) {
        int fx2 = (int)(r.x + r.width * 0.30f), fy = baseY + 16;
        DrawCircleGradient(fx2, fy - 8, 40, ColorAlpha((Color){ 250, 170, 70, 255 }, 0.28f), ColorAlpha((Color){ 250, 170, 70, 255 }, 0));
        /* logs */
        DrawRectangleRounded((Rectangle){ fx2 - 16, fy + 4, 32, 6 }, 0.5f, 3, (Color){ 74, 52, 34, 255 });
        DrawRectangleRounded((Rectangle){ fx2 - 12, fy + 1, 24, 5 }, 0.5f, 3, (Color){ 90, 64, 42, 255 });
        /* flames */
        for (int i = 0; i < 5; i++) {
            float sway = sinf(t * 8 + i * 1.7f) * 3;
            int fh2 = 16 + i * 4 + (int)(sinf(t * 11 + i) * 3);
            Color fc = i < 2 ? (Color){ 252, 224, 130, 235 } : (Color){ 242, 132, 42, 210 };
            DrawRectangle(fx2 - 7 + i * 3, fy - fh2, 5, fh2, fc);
            DrawRectangle(fx2 - 7 + i * 3 + sway * 0.4, fy - fh2 - 3, 4, 4, fc);
        }
        /* rising sparks */
        for (int i = 0; i < 6; i++) {
            float sp = fmodf(t * 26 + i * 13, 46);
            float sx = fx2 + sinf(t * 3 + i * 2) * 7;
            DrawCircle((int)sx, (int)(fy - 12 - sp), 1.5f, ColorAlpha((Color){ 250, 190, 90, 255 }, 1 - sp / 46));
        }
    }

    /* weather particles */
    if (g.weather == W_RAIN || g.weather == W_STORM) {
        int n = g.weather == W_STORM ? 60 : 40;
        for (int i = 0; i < n; i++) {
            float px = fmodf(i * 97.3f + t * (g.weather == W_STORM ? 340 : 260), (float)r.width);
            float py = fmodf(i * 53.7f + t * (g.weather == W_STORM ? 500 : 420), (float)r.height);
            DrawLine((int)(r.x + px), (int)(r.y + py), (int)(r.x + px) - 3, (int)(r.y + py) + 11,
                     (Color){ 140, 162, 195, 110 });
        }
    } else if (g.weather == W_SNOW) {
        for (int i = 0; i < 36; i++) {
            float px = fmodf(i * 83.1f + sinf(t + i) * 16 + t * 30, (float)r.width);
            float py = fmodf(i * 61.3f + t * 62, (float)r.height);
            DrawCircle((int)(r.x + px), (int)(r.y + py), 1.6f, (Color){ 232, 236, 242, 175 });
        }
    }
    /* storm lightning flash */
    if (g.weather == W_STORM) {
        float cyc = fmodf(t, 3.7f);
        if (cyc < 0.14f) DrawRectangleRec(r, ColorAlpha(WHITE, 0.28f * (1 - cyc / 0.14f)));
    }

    /* soft vignette */
    DrawRectangleGradientV((int)r.x, (int)r.y, (int)r.width, 26, (Color){ 0, 0, 0, 90 }, (Color){ 0, 0, 0, 0 });
    DrawRectangleGradientV((int)r.x, (int)(r.y + r.height) - 26, (int)r.width, 26, (Color){ 0, 0, 0, 0 }, (Color){ 0, 0, 0, 110 });

    EndScissorMode();
    DrawRectangleRoundedLinesEx(r, 0.04f, 10, 2, C_EDGE);
}

/* ================= HUD ================= */
static void weatherIcon(float x, float y) {
    Color cl = (Color){ 150, 155, 168, 255 };
    switch (g.weather) {
        case W_CLEAR:
            DrawCircleGradient((int)x, (int)y, 9, ColorAlpha(C_AMBER, 0.5f), ColorAlpha(C_AMBER, 0));
            DrawCircle((int)x, (int)y, 5, C_AMBER);
            break;
        case W_CLOUDY:
            DrawCircle((int)(x - 3), (int)y, 4, cl);
            DrawCircle((int)(x + 2), (int)(y - 2), 5, cl);
            DrawCircle((int)(x + 5), (int)y + 1, 4, cl);
            break;
        case W_RAIN:
            DrawCircle((int)(x - 3), (int)(y - 2), 4, cl);
            DrawCircle((int)(x + 2), (int)(y - 4), 5, cl);
            DrawCircle((int)(x + 5), (int)(y - 1), 4, cl);
            DrawLine((int)(x - 3), (int)(y + 4), (int)(x - 5), (int)(y + 9), (Color){ 120, 160, 220, 255 });
            DrawLine((int)(x + 3), (int)(y + 4), (int)(x + 1), (int)(y + 9), (Color){ 120, 160, 220, 255 });
            break;
        case W_SNOW:
            DrawCircle((int)(x - 3), (int)(y - 2), 4, cl);
            DrawCircle((int)(x + 2), (int)(y - 4), 5, cl);
            DrawCircle((int)(x + 5), (int)(y - 1), 4, cl);
            DrawCircle((int)(x - 3), (int)(y + 7), 1.5f, WHITE);
            DrawCircle((int)(x + 2), (int)(y + 9), 1.5f, WHITE);
            DrawCircle((int)(x + 6), (int)(y + 6), 1.5f, WHITE);
            break;
        case W_STORM:
            DrawCircle((int)(x - 3), (int)(y - 2), 4, cl);
            DrawCircle((int)(x + 2), (int)(y - 4), 5, cl);
            DrawCircle((int)(x + 5), (int)(y - 1), 4, cl);
            DrawTriangle((Vector2){ x + 1, y + 3 }, (Vector2){ x + 5, y + 3 }, (Vector2){ x + 1, y + 10 }, C_AMBER);
            break;
    }
}
static void drawHeader(void) {
    DrawRectangleGradientV(0, 0, SCREEN_W, 56, C_PANEL2, C_PANEL);
    DrawRectangle(0, 54, SCREEN_W, 2, ColorAlpha(C_AMBER, 0.4f));
    glowText("DOOMSDAY SURVIVAL", 16, 17, 22, C_AMBER);
    if (g.prologue) {
        int dw = MeasureText("PROLOGUE", 24);
        glowText("PROLOGUE", (SCREEN_W - dw) / 2, 16, 24, C_AMBER);
    } else {
        char dayBuf[32]; sprintf(dayBuf, "DAY %d", g.day);
        int dw = MeasureText(dayBuf, 24);
        glowText(dayBuf, (SCREEN_W - dw) / 2, 16, 24, C_TEXT);
    }
    /* weather */
    weatherIcon(SCREEN_W - 210, 28);
    DrawText(WEATHER_NAME[g.weather], SCREEN_W - 196, 21, 15, C_DIM);
    /* AP pips (prologue grants extra points) */
    int nPips = g.prologue ? PROLOGUE_AP : MAX_AP;
    int sp = nPips > 3 ? 14 : 18;
    int px0 = SCREEN_W - 24 - (nPips - 1) * sp;
    DrawText("AP", px0 - 28, 21, 14, C_DIM);
    for (int i = 0; i < nPips; i++) {
        int px = px0 + i * sp;
        if (i < g.ap) { DrawCircleGradient(px, 28, 7, ColorAlpha(C_AMBER, 0.6f), ColorAlpha(C_AMBER, 0)); DrawCircle(px, 28, 4.5f, C_AMBER); }
        else DrawCircleLines(px, 28, 4.5f, C_EDGE);
    }
}
static void drawStats(void) {
    int x = 16, y = 66;
    drawBar(x, y, 190, g.st.health, disp[0], (Color){ 112, 176, 92, 255 }, "HEALTH", 0); y += 38;
    drawBar(x, y, 190, g.st.sanity, disp[1], (Color){ 138, 146, 218, 255 }, "SANITY", 1); y += 38;
    drawBar(x, y, 190, g.st.temp, disp[2], tempColor(g.st.temp), "BODY TEMP", 2); y += 38;
    drawBar(x, y, 190, g.st.food, disp[3], (Color){ 208, 184, 92, 255 }, "FULLNESS", 3); y += 38;
    drawBar(x, y, 190, g.st.water, disp[4], (Color){ 96, 156, 226, 255 }, "HYDRATION", 4); y += 38;
    char buf[64]; sprintf(buf, "Body: %.1f C", 34.0f + g.st.temp * 0.06f);
    DrawText(buf, x, y, 13, C_DIM);
}
static void invChip(int x, int y, Color c) {
    DrawRectangleRounded((Rectangle){ x, y, 9, 9 }, 0.3f, 2, c);
    DrawRectangleRoundedLinesEx((Rectangle){ x, y, 9, 9 }, 0.3f, 2, 1, ColorAlpha(C_EDGE, 0.9f));
}
static void invRow(int x, int y, const char *name, int val, Color chip) {
    invChip(x, y + 1, chip);
    DrawText(name, x + 15, y, 13, val > 0 ? C_TEXT : C_DIM);
    char buf[16]; sprintf(buf, "x%d", val);
    DrawText(buf, x + 112, y, 13, val > 0 ? C_AMBER : C_DIM);
}
static void drawInventory(void) {
    Rectangle p = { 8, 272, 284, 260 };
    panel(p);
    DrawText("SUPPLIES", 16, 278, 17, C_AMBER);
    if (btn((Rectangle){ 214, 276, 72, 22 }, "GEAR", 12, (Color){ 52, 62, 62, 255 }, true,
            "View your clothing, blanket and shelter warmth.", 8)) actGearOpen();

    int lx = 16, rx = 152, y = 300;
    DrawText("FOOD", lx, y - 4, 11, C_DIM);
    invRow(lx, y + 12, "Canned Food", g.inv.food[0], (Color){ 208, 184, 92, 255 });
    invRow(lx, y + 30, "Snack", g.inv.food[1], (Color){ 226, 150, 80, 255 });
    invRow(lx, y + 48, "Hot Meal", g.inv.food[2], (Color){ 226, 110, 70, 255 });
    DrawText("DRINKS", lx, y + 70, 11, C_DIM);
    invRow(lx, y + 86, "Clean Water", g.inv.drink[0], (Color){ 96, 156, 226, 255 });
    invRow(lx, y + 104, "Soda", g.inv.drink[1], (Color){ 150, 110, 200, 255 });
    invRow(lx, y + 122, "Coffee", g.inv.drink[2], (Color){ 150, 105, 70, 255 });

    DrawText("GEAR & TOOLS", rx, y - 4, 11, C_DIM);
    invRow(rx, y + 12, "Medkit", g.inv.medkit, (Color){ 210, 80, 80, 255 });
    invRow(rx, y + 30, "Fuel", g.inv.fuel, (Color){ 110, 170, 90, 255 });
    invRow(rx, y + 48, "Clothes", g.inv.cloth, (Color){ 90, 170, 170, 255 });
    invRow(rx, y + 66, "Ammo", g.inv.ammo, (Color){ 160, 160, 165, 255 });
    invRow(rx, y + 84, "Scrap", g.inv.scrap, (Color){ 175, 170, 150, 255 });
    invRow(rx, y + 102, "Blanket", g.inv.blanket, (Color){ 120, 130, 200, 255 });
    invRow(rx, y + 120, "Shelter", g.inv.shelter, (Color){ 100, 160, 110, 255 });
    if (g.fire) DrawText("* Fire burning tonight *", lx, y + 148, 12, (Color){ 242, 150, 60, 255 });
}
static void drawLog(void) {
    Rectangle p = { 308, 296, 644, 116 };
    panel(p);
    int start = g.logN > MAX_LOG ? g.logN - MAX_LOG : 0;
    for (int i = 0; i < MAX_LOG; i++) {
        int idx = start + i;
        if (idx >= g.logN) break;
        bool latest = idx == g.logN - 1;
        DrawCircle(322, 310 + i * 17, 2, latest ? C_AMBER : ColorAlpha(C_AMBER, 0.35f));
        DrawText(g.log[idx % MAX_LOG], 332, 304 + i * 17, 13, latest ? C_TEXT : C_DIM);
    }
}
static void drawActions(void) {
    int bw = 152, bh = 48, gap = 8;
    int x0 = 314, y0 = 424;
    bool can = g.ap > 0 && g.state == ST_PLAY;
    if (btn((Rectangle){ x0, y0, bw, bh }, "SEARCH", 16, (Color){ 62, 74, 50, 255 }, can,
            "Pick a location to scavenge. Costs 1 AP.", 0)) actSearchOpen();
    if (btn((Rectangle){ x0 + bw + gap, y0, bw, bh }, "EAT", 16, (Color){ 74, 64, 40, 255 }, can && (g.inv.food[0]+g.inv.food[1]+g.inv.food[2]) > 0,
            "Choose a food to eat. Costs 1 AP.", 1)) actEatOpen();
    if (btn((Rectangle){ x0 + 2 * (bw + gap), y0, bw, bh }, "DRINK", 16, (Color){ 45, 62, 84, 255 }, can && (g.inv.drink[0]+g.inv.drink[1]+g.inv.drink[2]) > 0,
            "Choose a drink. Costs 1 AP.", 2)) actDrinkOpen();
    if (btn((Rectangle){ x0 + 3 * (bw + gap), y0, bw, bh }, "REST", 16, (Color){ 56, 56, 78, 255 }, can,
            "Sanity +15, Health +5. Costs 1 AP.", 3)) actRest();
    int y1 = y0 + bh + gap;
    if (btn((Rectangle){ x0, y1, bw, bh }, "MAKE FIRE", 16, (Color){ 84, 52, 30, 255 }, can && g.inv.fuel > 0,
            "Warmth +20, Sanity +5. Burns 1 fuel, guards the night.", 4)) actFire();
    if (btn((Rectangle){ x0 + bw + gap, y1, bw, bh }, "HEAL", 16, (Color){ 84, 40, 40, 255 }, can && g.inv.medkit > 0,
            "Health +30. Uses 1 medkit.", 5)) actHeal();
    if (btn((Rectangle){ x0 + 2 * (bw + gap), y1, bw, bh }, "CRAFT", 16, (Color){ 50, 62, 62, 255 }, can,
            "Craft clothes, ammo, blankets, meals and more.", 6)) actCraftOpen();
    if (g.prologue) {
        Rectangle bs = { x0 + 3 * (bw + gap), y1, bw, bh };
        bool go = btn(bs, "BEGIN SURVIVAL", 14, (Color){ 70, 92, 55, 255 }, g.state == ST_PLAY,
                "Start Day 1 with fresh action points. You can begin anytime.", 7);
        float pulse = 0.5f + 0.5f * sinf(GetTime() * 2.4f);
        DrawRectangleRoundedLinesEx(bs, 0.14f, 10, 1 + pulse, ColorAlpha(C_AMBER, 0.25f + 0.3f * pulse));
        if (go) beginSurvival();
    } else {
        if (btn((Rectangle){ x0 + 3 * (bw + gap), y1, bw, bh }, "END DAY", 16, (Color){ 94, 72, 40, 255 }, g.state == ST_PLAY,
                "Sleep. The night drains food, water and warmth.", 7)) endDay();
    }
}

/* ================= OVERLAY SCREENS ================= */
static void dimBg(float alpha) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, ColorAlpha(BLACK, alpha));
}
/* card with slide-in; returns offset y */
static float card(Rectangle r, const char *title, const char *sub) {
    float oy = (1.0f - eventT) * 36.0f;
    Rectangle rr = { r.x, r.y + oy, r.width, r.height };
    DrawRectangleRounded(rr, 0.05f, 12, ColorAlpha(C_PANEL, eventT));
    DrawRectangleRoundedLinesEx(rr, 0.05f, 12, 2, ColorAlpha(C_AMBER, 0.85f * eventT));
    /* header strip */
    DrawRectangleRounded((Rectangle){ rr.x, rr.y, rr.width, 46 }, 0.3f, 12, ColorAlpha(C_PANEL2, eventT));
    DrawRectangle((int)rr.x, (int)(rr.y + 44), (int)rr.width, 2, ColorAlpha(C_AMBER, 0.5f * eventT));
    glowText(title, (int)rr.x + 24, (int)rr.y + 12, 21, C_AMBER);
    if (sub && sub[0]) DrawText(sub, (int)rr.x + 24, (int)rr.y + 56, 13, C_DIM);
    return oy;
}
static void drawEventScreen(void) {
    const Event *e = &EVENTS[g.curEvent];
    dimBg(0.62f * eventT);
    card((Rectangle){ 130, 130, 700, 280 }, e->title, NULL);
    float oy = (1.0f - eventT) * 36.0f;
    DrawText(e->desc, 160, (int)(200 + oy), 17, C_TEXT);
    if (e->hasChoice) {
        if (btn((Rectangle){ 160, 290 + oy, 300, 56 }, e->optA, 18, (Color){ 62, 74, 50, 255 }, true, e->resA, 50))
            applyEventChoice(0);
        if (btn((Rectangle){ 500, 290 + oy, 300, 56 }, e->optB, 18, (Color){ 84, 52, 40, 255 }, true, e->resB, 51))
            applyEventChoice(1);
    } else {
        if (btn((Rectangle){ 330, 290 + oy, 300, 56 }, e->optA, 18, (Color){ 62, 74, 50, 255 }, true, e->resA, 50))
            applyEventChoice(0);
    }
    DrawText("Hover an option to preview its outcome.", 160, (int)(372 + oy), 13, C_DIM);
}
static void drawCraftScreen(void) {
    dimBg(0.62f * eventT);
    char res[64]; sprintf(res, "Scrap: %d   Cloth: %d   Fuel: %d", g.inv.scrap, g.inv.cloth, g.inv.fuel);
    float oy = card((Rectangle){ 180, 90, 600, 380 }, "CRAFTING", res);
    bool can = g.ap > 0;
    int cx = 210, cy = 164, cw = 270, ch = 40, gx = 10, gy = 8;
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
        Rectangle r = { cx + col * (cw + gx), cy + row * (ch + gy) + oy, cw, ch };
        if (btn(r, recipes[i].name, 13, (Color){ 56, 64, 56, 255 }, recipes[i].ok, recipes[i].tip, 10 + i))
            recipes[i].fn();
    }
    if (btn((Rectangle){ 400, 424 + oy, 160, 30 }, "BACK", 14, C_PANEL2, true, "", 17)) g.state = ST_PLAY;
}
static void drawSearchScreen(void) {
    dimBg(0.62f * eventT);
    float oy = card((Rectangle){ 180, 90, 600, 380 }, "WHERE DO YOU SEARCH?", "Each place holds different supplies. Costs 1 AP.");
    bool can = g.ap > 0;
    int cx = 210, cy = 176, cw = 270, ch = 52, gx = 10, gy = 10;
    for (int i = 0; i < LOC_COUNT; i++) {
        int col = i % 2, row = i / 2;
        Rectangle r = { cx + col * (cw + gx), cy + row * (ch + gy) + oy, cw, ch };
        char tip[160]; snprintf(tip, sizeof(tip), "%s  (risk %d%%)", LOCATIONS[i].desc, LOCATIONS[i].risk);
        if (btn(r, LOCATIONS[i].name, 15, (Color){ 62, 74, 50, 255 }, can, tip, 20 + i)) actSearchAt(i);
    }
    if (btn((Rectangle){ 400, 424 + oy, 160, 30 }, "BACK", 14, C_PANEL2, true, "", 25)) g.state = ST_PLAY;
}
static void drawGearScreen(void) {
    dimBg(0.62f * eventT);
    float oy = card((Rectangle){ 180, 90, 600, 380 }, "YOUR GEAR", "Warmth gear you own. Each piece softens the night cold.");
    int y = 186;
    struct { const char *name, *desc; int have; Color c; } gear[] = {
        { "Clothes", "Layered warm clothing. Each piece reduces night cold by ~12%.", g.inv.cloth, (Color){ 90, 170, 170, 255 } },
        { "Blanket", "A thick blanket. Reduces night cold by 12%.", g.inv.blanket, (Color){ 120, 130, 200, 255 } },
        { "Shelter", "A sturdy shelter. Reduces night cold by 20%.", g.inv.shelter, (Color){ 100, 160, 110, 255 } },
    };
    for (int i = 0; i < 3; i++) {
        bool have = gear[i].have > 0;
        Rectangle gr = { 210, y + i * 64 + oy, 540, 56 };
        DrawRectangleRounded(gr, 0.1f, 8, have ? (Color){ 46, 54, 46, 255 } : (Color){ 36, 38, 42, 255 });
        DrawRectangleRoundedLinesEx(gr, 0.1f, 8, 1.5f, have ? ColorAlpha(C_AMBER, 0.7f) : C_EDGE);
        invChip(226, (int)gr.y + 10, gear[i].c);
        DrawText(gear[i].name, 244, (int)gr.y + 8, 16, have ? C_TEXT : C_DIM);
        char cnt[32]; sprintf(cnt, have ? "OWNED x%d" : "NOT OWNED", gear[i].have);
        DrawText(cnt, 244, (int)gr.y + 30, 12, have ? C_AMBER : C_DIM);
        DrawText(gear[i].desc, 372, (int)gr.y + 20, 12, C_DIM);
    }
    if (btn((Rectangle){ 400, 424 + oy, 160, 30 }, "BACK", 14, C_PANEL2, true, "", 38)) g.state = ST_PLAY;
}
static void drawEatScreen(void) {
    dimBg(0.62f * eventT);
    float oy = card((Rectangle){ 230, 140, 500, 260 }, "EAT SOMETHING", NULL);
    struct { const char *name; int qty; const char *tip; Color c; } foods[] = {
        { "Canned Food", g.inv.food[0], "Fullness +35, sanity +2.", (Color){ 208, 184, 92, 255 } },
        { "Snack", g.inv.food[1], "Fullness +15, sanity +8.", (Color){ 226, 150, 80, 255 } },
        { "Hot Meal", g.inv.food[2], "Fullness +50, sanity +5, warmth +6.", (Color){ 226, 110, 70, 255 } },
    };
    for (int i = 0; i < 3; i++) {
        char buf[96]; sprintf(buf, "%s  (x%d)", foods[i].name, foods[i].qty);
        bool ok = foods[i].qty > 0 && g.ap > 0;
        Rectangle br = { 260, 200 + i * 56 + oy, 440, 44 };
        if (btn(br, buf, 15, (Color){ 74, 64, 40, 255 }, ok, foods[i].tip, 30 + i)) actEatFood(i);
    }
    if (btn((Rectangle){ 400, 360 + oy, 160, 30 }, "BACK", 14, C_PANEL2, true, "", 33)) g.state = ST_PLAY;
}
static void drawDrinkScreen(void) {
    dimBg(0.62f * eventT);
    float oy = card((Rectangle){ 230, 140, 500, 260 }, "DRINK SOMETHING", NULL);
    struct { const char *name; int qty; const char *tip; } drinks[] = {
        { "Clean Water", g.inv.drink[0], "Hydration +40." },
        { "Soda", g.inv.drink[1], "Hydration +25, sanity +6." },
        { "Coffee", g.inv.drink[2], "Hydration +20, sanity +12, warmth +15." },
    };
    for (int i = 0; i < 3; i++) {
        char buf[96]; sprintf(buf, "%s  (x%d)", drinks[i].name, drinks[i].qty);
        bool ok = drinks[i].qty > 0 && g.ap > 0;
        if (btn((Rectangle){ 260, 200 + i * 56 + oy, 440, 44 }, buf, 15,
                (Color){ 45, 62, 84, 255 }, ok, drinks[i].tip, 34 + i)) actDrinkItem(i);
    }
    if (btn((Rectangle){ 400, 360 + oy, 160, 30 }, "BACK", 14, C_PANEL2, true, "", 37)) g.state = ST_PLAY;
}

/* ================= MENU & GAME OVER ================= */
static void drawMenu(float t) {
    /* animated backdrop scene */
    drawScene((Rectangle){ 0, 0, SCREEN_W, SCREEN_H }, t);
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, ColorAlpha((Color){ 8, 9, 14, 255 }, 0.66f));

    int ty = 118;
    glowText("DOOMSDAY", (SCREEN_W - MeasureText("DOOMSDAY", 54)) / 2, ty, 54, C_AMBER);
    glowText("SURVIVAL", (SCREEN_W - MeasureText("SURVIVAL", 54)) / 2, ty + 58, 54, C_TEXT);
    DrawRectangle((SCREEN_W - 240) / 2, ty + 128, 240, 2, ColorAlpha(C_AMBER, 0.6f));
    const char *tag = "Scavenge. Craft. Endure.";
    DrawText(tag, (SCREEN_W - MeasureText(tag, 18)) / 2, ty + 140, 18, C_DIM);
    char best[64]; sprintf(best, "Best run: %d days", g.bestDay);
    DrawText(best, (SCREEN_W - MeasureText(best, 15)) / 2, ty + 168, 15, ColorAlpha(C_AMBER, 0.8f));

    float pulse = 0.5f + 0.5f * sinf(t * 2.4f);
    Rectangle sb = { (SCREEN_W - 220) / 2, 356, 220, 56 };
    if (btn(sb, "START", 22, (Color){ 62, 74, 50, 255 }, true, "Start with a prologue scavenging phase.", 40)) startGame();
    if (hoverA[40] < 0.05f)
        DrawRectangleRoundedLinesEx(sb, 0.14f, 10, 1 + pulse, ColorAlpha(C_AMBER, 0.25f + 0.3f * pulse));

    DrawText("A post-apocalyptic survival game", (SCREEN_W - MeasureText("A post-apocalyptic survival game", 13)) / 2, 448, 13, C_DIM);
}
static void drawGameOver(void) {
    dimBg(0.72f);
    /* red vignette */
    DrawRectangleGradientV(0, 0, SCREEN_W, 90, ColorAlpha((Color){ 120, 20, 20, 255 }, 0.35f), ColorAlpha((Color){ 120, 20, 20, 255 }, 0));
    DrawRectangleGradientV(0, SCREEN_H - 90, SCREEN_W, 90, ColorAlpha((Color){ 120, 20, 20, 255 }, 0), ColorAlpha((Color){ 120, 20, 20, 255 }, 0.35f));

    float oy = (1.0f - eventT) * 36.0f;
    Rectangle box = { 230, 130 + oy, 500, 280 };
    DrawRectangleRounded(box, 0.05f, 12, C_PANEL);
    DrawRectangleRoundedLinesEx(box, 0.05f, 12, 2, ColorAlpha((Color){ 210, 90, 70, 255 }, 0.9f));
    const char *titles[] = { "", "YOU DIED", "YOUR MIND BROKE" };
    const char *descs[] = { "", "Your body gave out. The wasteland claims another.",
                            "The darkness won. You forgot why you survived." };
    int tw = MeasureText(titles[g.overReason], 32);
    glowText(titles[g.overReason], (SCREEN_W - tw) / 2, (int)(168 + oy), 32, (Color){ 226, 100, 76, 255 });
    int dw = MeasureText(descs[g.overReason], 14);
    DrawText(descs[g.overReason], (SCREEN_W - dw) / 2, (int)(218 + oy), 14, C_TEXT);
    char buf[64];
    if (g.day == 0) sprintf(buf, "You fell during the prologue.");
    else sprintf(buf, "You survived %d day%s.", g.day, g.day > 1 ? "s" : "");
    int bw2 = MeasureText(buf, 18);
    DrawText(buf, (SCREEN_W - bw2) / 2, (int)(254 + oy), 18, C_TEXT);
    sprintf(buf, "Best run: %d days", g.bestDay);
    int bw3 = MeasureText(buf, 14);
    DrawText(buf, (SCREEN_W - bw3) / 2, (int)(286 + oy), 14, C_DIM);
    if (btn((Rectangle){ 370, 330 + oy, 220, 46 }, "TRY AGAIN", 18, (Color){ 62, 74, 50, 255 }, true,
            "Start a new run.", 41)) startGame();
}

/* ================= MAIN ================= */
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

        /* animate overlay slide-in */
        bool overlay = g.state != ST_PLAY && g.state != ST_MENU;
        eventT = flerp(eventT, overlay ? 1.0f : 0.0f, 0.22f);
        if (g.state != prevState) {
            if (g.state == ST_EVENT || g.state == ST_CRAFT || g.state == ST_SEARCH ||
                g.state == ST_EAT || g.state == ST_DRINK || g.state == ST_GEAR || g.state == ST_OVER)
                eventT = 0;
            prevState = g.state;
        }
        /* prologue: hint once when out of action points */
        if (g.prologue && g.ap <= 0 && !g.prologueHint) {
            g.prologueHint = 1;
            addLog("Out of action points. Press BEGIN SURVIVAL to start Day 1.");
        }
        /* animate stat bars */
        disp[0] = flerp(disp[0], g.st.health, 0.18f);
        disp[1] = flerp(disp[1], g.st.sanity, 0.18f);
        disp[2] = flerp(disp[2], g.st.temp, 0.18f);
        disp[3] = flerp(disp[3], g.st.food, 0.18f);
        disp[4] = flerp(disp[4], g.st.water, 0.18f);

        BeginDrawing();
        ClearBackground(C_BG1);

        switch (g.state) {
            case ST_MENU: drawMenu(t); break;
            case ST_PLAY:
                DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, C_BG1, C_BG2);
                drawHeader();
                drawStats();
                drawInventory();
                drawScene((Rectangle){ 308, 68, 644, 216 }, t);
                drawLog();
                drawActions();
                break;
            default: {
                DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, C_BG1, C_BG2);
                drawHeader();
                drawStats();
                drawInventory();
                drawScene((Rectangle){ 308, 68, 644, 216 }, t);
                drawLog();
                drawActions();
                switch (g.state) {
                    case ST_EVENT: drawEventScreen(); break;
                    case ST_CRAFT: drawCraftScreen(); break;
                    case ST_SEARCH: drawSearchScreen(); break;
                    case ST_EAT: drawEatScreen(); break;
                    case ST_DRINK: drawDrinkScreen(); break;
                    case ST_GEAR: drawGearScreen(); break;
                    case ST_OVER: drawGameOver(); break;
                    default: break;
                }
            } break;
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
