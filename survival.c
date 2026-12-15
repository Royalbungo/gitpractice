/*
 * DOOMSDAY: EXTREME COLD - a post-apocalyptic cold survival game
 * Build: make    Run: ./survival
 *
 * Scavenge supplies before the extreme cold arrives in 72 hours.
 * Time is measured in hours; every action costs time and action points.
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
#define MAX_LOG 4
#define COLD_HOURS 72
#define STORAGE_CAP 100
#define MAX_COMP 2
#define DAY_START 8
#define DAY_HOURS 12
#define COLD_AT (DAY_START + COLD_HOURS)

typedef enum { ST_MENU, ST_PLAY, ST_EVENT, ST_CRAFT, ST_OVER,
               ST_SEARCH, ST_EAT, ST_DRINK, ST_GEAR, ST_MARKET } GState;
typedef enum { W_CLEAR, W_CLOUDY, W_RAIN, W_SNOW, W_STORM } Weather;

typedef struct { float health, sanity, temp, food, water; } Stats;

/* food: 0 canned, 1 snack, 2 meal | drink: 0 water, 1 soda, 2 coffee */
typedef struct {
    int food[3];
    int drink[3];
    int medkit, fuel, cloth, ammo, scrap, blanket, shelter;
} Inv;

typedef struct { int active; char name[14]; int aff, health; } Companion;

typedef struct {
    GState state;
    int day, ap;
    int hour;          /* absolute hours; survival begins at hour 8 */
    int hoursLeft;     /* usable daylight hours remaining today */
    Stats st;
    Inv inv;
    int money;
    Companion comp[MAX_COMP];
    Weather weather;
    int fire;
    char log[MAX_LOG][96];
    int logN;
    int curEvent, curLoc;
    int overReason;
    int prologue, prologueHint, coldArrived;
} Game;

static Game g;
static int bestDay = 0;

/* lootable items */
typedef enum { IT_CANNED, IT_SNACK, IT_MEAL, IT_WATER, IT_SODA, IT_COFFEE,
               IT_MEDKIT, IT_FUEL, IT_CLOTH, IT_AMMO, IT_SCRAP, IT_CASH, IT_COUNT } Item;
typedef struct { Item item; int weight; } LootEntry;
typedef struct {
    const char *name, *desc;
    const LootEntry *loot; int lootN; int risk; int hours;
} Location;

static const char *WEATHER_NAME[5] = { "CLEAR", "CLOUDY", "RAIN", "SNOW", "STORM" };

/* cold dark palette */
#define C_BG1    (Color){ 11, 16, 32, 255 }
#define C_BG2    (Color){ 22, 30, 50, 255 }
#define C_PANEL  (Color){ 24, 33, 52, 255 }
#define C_PANEL2 (Color){ 31, 42, 66, 255 }
#define C_EDGE   (Color){ 56, 74, 105, 255 }
#define C_ICE    (Color){ 125, 211, 252, 255 }
#define C_ICE_D  (Color){ 56, 132, 196, 255 }
#define C_TEXT   (Color){ 226, 232, 240, 255 }
#define C_DIM    (Color){ 148, 163, 184, 255 }
#define C_AMBER  (Color){ 251, 191, 36, 255 }
#define C_RED    (Color){ 248, 113, 113, 255 }
#define C_GREEN  (Color){ 74, 222, 128, 255 }

static bool g_tipShow;
static char g_tip[160];

/* ---- random events ---- */
typedef struct {
    const char *title, *desc;
    int hasChoice;
    const char *optA, *resA;
    int aH, aS, aT, aF, aW;
    int aFood, aWater, aMed, aFuel, aClo, aAmmo, aScrap, aMoney, aComp;
    const char *optB, *resB;
    int bH, bS, bT, bF, bW;
    int bFood, bWater, bMed, bFuel, bClo, bAmmo, bScrap, bMoney, bComp;
} Event;

static const Event EVENTS[] = {
    { "SUPPLY CACHE", "You find a sealed emergency cache under a collapsed truck.",
      0, "TAKE IT", "Cache taken: +2 food, +2 water, +1 fuel.",
      0,0,0,0,0, 2,2,0,1,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "FROZEN HIKER", "A hiker collapsed in the snow, barely conscious. He holds out an empty hand.",
      1, "SHARE SUPPLIES", "You feed him. He thanks you with weak eyes. +10 sanity.",
      0,10,0,0,0, 1,1,0,0,0,0,0,0,0, "WALK AWAY", "You leave him behind. It weighs on you. -6 sanity.",
      0,-6,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "STRANDED FAMILY", "A family with two kids asks for shelter. They look hungry.",
      1, "LET THEM IN", "A survivor joins your group. They eat a lot.",
      0,4,0,0,0, 1,1,0,0,0,0,0,0,1, "TURN THEM AWAY", "You close the door. -8 sanity.",
      0,-8,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "RAIDERS", "Three raiders corner you, eyes on your pack.",
      1, "FIGHT THEM OFF", "Costly but rewarding: -15 health, +2 scrap, +$15.",
      0,-2,0,0,0, 0,0,0,0,0,1,2,15,0, "HIDE AND WAIT", "They move on. You stay shaken. -5 sanity.",
      0,-5,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "SMASHED VENDING MACHINE", "A vending machine lies smashed on the street. Snacks everywhere.",
      0, "PICK IT UP", "+2 snacks, +1 soda.",
      0,0,0,0,0, 2,1,0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "BURNING BARREL", "Someone left a burning barrel outside a shop. Warmth, and maybe loot.",
      1, "WARM YOUR HANDS", "The warmth sinks in. +15 body temperature.",
      0,0,15,0,0, 0,0,0,0,0,0,0,0,0, "RUMMAGE THE ASHES", "+2 scrap, +1 cloth, but the heat burns. -3 health.",
      0,0,0,0,0, 0,0,0,0,1,0,2,0,0 },
    { "SICK STRAY", "A mangy dog follows you, ribs showing. It does not bark, only whines.",
      1, "FEED IT", "You share a meal. Its tail wags. +8 sanity.",
      0,8,0,0,0, 1,0,0,0,0,0,0,0,0, "KEEP WALKING", "It stops following. -3 sanity.",
      0,-3,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "POLICE BLOCKADE", "A crashed police car blocks the road. A trauma kit sits in the back.",
      0, "TAKE THE KIT", "+1 medkit, +2 ammo.",
      0,0,0,0,0, 0,0,1,0,0,2,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "COLD SURGE", "An arctic wind rolls down the street. The temperature drops fast.",
      0, "BRACE IT", "-12 body temperature, -3 sanity.",
      0,-3,-12,0,0, 0,0,0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "DARK BUILDING", "A blacked-out building hums with generator noise. Someone is inside.",
      1, "SEARCH IT ANYWAY", "You find supplies in the dark, but it cost you. -8 health.",
      0,0,0,0,0, 0,0,0,0,0,1,2,0,0, "STAY OUT", "You respect the warning. +2 sanity.",
      0,2,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "HELI CRASH", "A helicopter went down on the ridge. The cargo hold is open.",
      0, "SALVAGE IT", "+2 medkits, +$20, but the sight haunts you. -5 sanity.",
      0,-5,0,0,0, 0,0,2,0,0,0,0,20,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "RATION NOTE", "A note taped to a fence: 'HIDDEN FOR WHOEVER NEEDS IT. STAY ALIVE.'",
      0, "TAKE THE BOX", "+2 canned food, +1 water.",
      0,0,0,0,0, 2,1,0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "FROZEN LAKE", "The lake is frozen solid. A shortcut, but the ice groans underfoot.",
      1, "CROSS IT", "You make it, but the ice gives once. -10 health, +$25 from a briefcase.",
      0,-8,0,0,0, 0,0,0,0,0,0,0,25,0, "GO AROUND", "The long way. Nothing gained, nothing lost.",
      0,0,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "SCAVENGER'S CAM", "A well-stocked camp, unattended. The owner could be anywhere.",
      1, "TRADE FAIRLY", "You leave $10 on a note and take supplies. +2 food, +2 water.",
      0,2,0,0,0, 2,2,0,0,0,0,0,-10,0, "STEAL IT", "You grab everything. -6 sanity, -5 health from the chase.",
      0,-6,0,0,0, 3,0,0,0,0,0,0,0,0 },
    { "RADIO SIGNAL", "A looping broadcast from the radio tower: 'Survivors gather here. We have heat.'",
      0, "LISTEN", "Hope is dangerous, but warm. +10 sanity.",
      0,10,0,0,0, 0,0,0,0,0,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0,0,0 },
    { "AVALANCHE DEBRIS", "An avalanche buried a supply truck. You dig through packed snow.",
      0, "DIG OUT", "+2 fuel, +2 cloth, frozen fingers. -5 health.",
      0,0,0,0,0, 0,0,0,2,2,0,0,0,0, "", "",
      0,0,0,0,0, 0,0,0,0,0,0,0,0,0 },
};
#define EVENT_N ((int)(sizeof(EVENTS) / sizeof(EVENTS[0])))

static const LootEntry LOOT_MARKET[] = {
    { IT_CANNED, 30 }, { IT_SNACK, 15 }, { IT_MEAL, 10 }, { IT_WATER, 25 },
    { IT_SODA, 8 }, { IT_COFFEE, 5 }, { IT_CASH, 7 },
};
static const LootEntry LOOT_PHARMACY[] = {
    { IT_MEDKIT, 35 }, { IT_WATER, 15 }, { IT_CASH, 15 }, { IT_SNACK, 5 },
    { IT_CLOTH, 5 }, { IT_SCRAP, 5 },
};
static const LootEntry LOOT_GAS[] = {
    { IT_FUEL, 30 }, { IT_SNACK, 15 }, { IT_WATER, 10 }, { IT_CASH, 20 },
    { IT_SCRAP, 10 }, { IT_AMMO, 5 },
};
static const LootEntry LOOT_WAREHOUSE[] = {
    { IT_SCRAP, 30 }, { IT_CLOTH, 20 }, { IT_CANNED, 15 }, { IT_FUEL, 10 },
    { IT_CASH, 10 }, { IT_AMMO, 10 }, { IT_MEDKIT, 5 },
};
static const LootEntry LOOT_APART[] = {
    { IT_CANNED, 15 }, { IT_WATER, 15 }, { IT_CLOTH, 15 }, { IT_CASH, 15 },
    { IT_MEDKIT, 5 }, { IT_AMMO, 10 }, { IT_SCRAP, 10 }, { IT_SNACK, 10 },
    { IT_COFFEE, 5 },
};

static const Location LOCATIONS[5] = {
    { "SUPERMARKET", "Shelves half picked, but the back rooms hold surprises.",
      LOOT_MARKET, 7, 1, 3 },
    { "PHARMACY", "Broken window. Pharmacists never came back.",
      LOOT_PHARMACY, 6, 1, 2 },
    { "GAS STATION", "Pumps dry, but the stockroom may not be.",
      LOOT_GAS, 6, 2, 2 },
    { "WAREHOUSE", "Heavy doors, heavy crates, heavier risk.",
      LOOT_WAREHOUSE, 7, 2, 4 },
    { "APARTMENT BLOCK", "Homes frozen in time. Every drawer hides something.",
      LOOT_APART, 9, 3, 3 },
};

/* ---- helpers ---- */
static float flerp(float a, float b, float t) { return a + (b - a) * t; }
static float fclamp(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}
static int randRange(int lo, int hi) { return lo + rand() % (hi - lo + 1); }

static void logAdd(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g.log[g.logN % MAX_LOG], 96, fmt, ap);
    va_end(ap);
    g.logN++;
}

static int storageUsed(void) {
    return g.inv.food[0] + g.inv.food[1] + g.inv.food[2] +
           g.inv.drink[0] + g.inv.drink[1] + g.inv.drink[2] +
           g.inv.medkit + g.inv.fuel + g.inv.cloth + g.inv.ammo + g.inv.scrap;
}

static void clampStats(void) {
    if (g.st.health > 100) g.st.health = 100;
    if (g.st.sanity > 100) g.st.sanity = 100;
    if (g.st.temp > 100) g.st.temp = 100;
    if (g.st.food > 100) g.st.food = 100;
    if (g.st.water > 100) g.st.water = 100;
    if (g.st.health < 0) g.st.health = 0;
    if (g.st.sanity < 0) g.st.sanity = 0;
    if (g.st.temp < 0) g.st.temp = 0;
    if (g.st.food < 0) g.st.food = 0;
    if (g.st.water < 0) g.st.water = 0;
}

/* give item; cash goes to money. Returns amount actually stored (0 if full). */
static int giveItem(Item it, int n) {
    if (it == IT_CASH) { g.money += n; return n; }
    int room = STORAGE_CAP - storageUsed();
    if (n > room) n = room;
    if (n <= 0) { logAdd("Storage full! Supplies left behind."); return 0; }
    switch (it) {
        case IT_CANNED: g.inv.food[0] += n; break;
        case IT_SNACK:  g.inv.food[1] += n; break;
        case IT_MEAL:   g.inv.food[2] += n; break;
        case IT_WATER:  g.inv.drink[0] += n; break;
        case IT_SODA:   g.inv.drink[1] += n; break;
        case IT_COFFEE: g.inv.drink[2] += n; break;
        case IT_MEDKIT: g.inv.medkit += n; break;
        case IT_FUEL:   g.inv.fuel += n; break;
        case IT_CLOTH:  g.inv.cloth += n; break;
        case IT_AMMO:   g.inv.ammo += n; break;
        case IT_SCRAP:  g.inv.scrap += n; break;
        default: break;
    }
    return n;
}

static const char *ITEM_NAME[IT_COUNT] = {
    "CANNED FOOD", "SNACKS", "HOT MEAL", "WATER", "SODA", "COFFEE",
    "MEDKIT", "FUEL", "CLOTH", "AMMO", "SCRAP", "CASH",
};

static int applyWeatherTemp(void) {
    int d = 0;
    switch (g.weather) {
        case W_CLEAR:  d = 5; break;
        case W_CLOUDY: d = 0; break;
        case W_RAIN:   d = -8; break;
        case W_SNOW:   d = -15; break;
        case W_STORM:  d = -10; break;
        default: break;
    }
    if (g.inv.shelter) d += 3;
    if (g.inv.cloth > 0) d += 2;
    if (g.coldArrived) d -= 6;
    g.st.temp += d;
    return d;
}

/* ---- game flow ---- */
static void gameOver(int reason) {
    g.state = ST_OVER;
    g.overReason = reason;
    if (g.day > bestDay) bestDay = g.day;
}

static void startGame(void) {
    memset(&g, 0, sizeof(g));
    g.state = ST_PLAY;
    g.prologue = 1;
    g.day = 0;
    g.ap = PROLOGUE_AP;
    g.hour = 0;
    g.hoursLeft = 999;
    g.weather = W_CLEAR;
    g.money = 25;
    g.st.health = 100; g.st.sanity = 100; g.st.temp = 80;
    g.st.food = 70; g.st.water = 70;
    logAdd("PROLOGUE: scavenge before the cold. %d action points.", PROLOGUE_AP);
    logAdd("Extreme cold arrives %d hours after Day 1 begins.", COLD_HOURS);
}

static void beginSurvival(void) {
    g.prologue = 0;
    g.day = 1;
    g.ap = MAX_AP;
    g.hour = DAY_START;
    g.hoursLeft = DAY_HOURS;
    g.weather = (Weather)(rand() % 5);
    logAdd("DAY 1 - weather: %s. Survive.", WEATHER_NAME[g.weather]);
}

static void maybeEvent(void) {
    if (rand() % 100 < 30) {
        g.curEvent = rand() % EVENT_N;
        g.state = ST_EVENT;
    }
}

static int compCount(void) {
    int n = 0;
    for (int i = 0; i < MAX_COMP; i++) if (g.comp[i].active) n++;
    return n;
}

static void applyEventChoice(int choice) {
    const Event *e = &EVENTS[g.curEvent];
    int h, s, t, f, w;
    int food, water, med, fuel, clo, ammo, scrap, money, comp;
    const char *res;
    if (choice == 0) {
        h = e->aH; s = e->aS; t = e->aT; f = e->aF; w = e->aW;
        food = e->aFood; water = e->aWater; med = e->aMed; fuel = e->aFuel;
        clo = e->aClo; ammo = e->aAmmo; scrap = e->aScrap; money = e->aMoney;
        comp = e->aComp; res = e->resA;
    } else {
        h = e->bH; s = e->bS; t = e->bT; f = e->bF; w = e->bW;
        food = e->bFood; water = e->bWater; med = e->bMed; fuel = e->bFuel;
        clo = e->bClo; ammo = e->bAmmo; scrap = e->bScrap; money = e->bMoney;
        comp = e->bComp; res = e->resB;
    }
    g.st.health += h; g.st.sanity += s; g.st.temp += t;
    g.st.food += f; g.st.water += w;
    giveItem(IT_CANNED, food); giveItem(IT_WATER, water);
    giveItem(IT_MEDKIT, med); giveItem(IT_FUEL, fuel);
    giveItem(IT_CLOTH, clo); giveItem(IT_AMMO, ammo);
    giveItem(IT_SCRAP, scrap);
    if (money) { g.money += money; if (money < 0) logAdd("You paid $%d.", -money); }
    if (comp) {
        for (int i = 0; i < MAX_COMP; i++) {
            if (!g.comp[i].active) {
                const char *names[] = { "MAYA", "OLEG", "JUN", "ASA", "REN", "KAI" };
                snprintf(g.comp[i].name, 14, "%s", names[rand() % 6]);
                g.comp[i].active = 1;
                g.comp[i].aff = 50;
                g.comp[i].health = 80;
                logAdd("%s joined your group.", g.comp[i].name);
                break;
            }
        }
    }
    clampStats();
    logAdd("%s", res);
    g.state = ST_PLAY;
    if (g.st.health <= 0) gameOver(1);
    else if (g.st.sanity <= 0) gameOver(2);
}

static void endDay(void);

static void doSearchAt(int loc) {
    const Location *L = &LOCATIONS[loc];
    int nc = compCount();
    g.ap--;
    g.hour += L->hours;
    g.hoursLeft -= L->hours;
    logAdd("Searched %s (%dh).", L->name, L->hours);
    /* loot rolls: base 2-3, companions help */
    int rolls = 2 + rand() % 2 + (nc > 0 ? 1 : 0);
    int gotFood = 0, gotWater = 0, gotCash = 0, gotOther = 0;
    for (int i = 0; i < rolls; i++) {
        int total = 0;
        for (int j = 0; j < L->lootN; j++) total += L->loot[j].weight;
        int pick = rand() % total, idx = 0;
        while (idx < L->lootN - 1 && pick >= L->loot[idx].weight) {
            pick -= L->loot[idx].weight;
            idx++;
        }
        Item it = L->loot[idx].item;
        int n = 1;
        if (it == IT_CANNED || it == IT_SNACK || it == IT_MEAL ||
            it == IT_WATER || it == IT_SODA) n = randRange(1, 2);
        if (it == IT_CASH) {
            int m = randRange(8, 35);
            g.money += m;
            gotCash += m;
            continue;
        }
        int stored = giveItem(it, n);
        if (stored > 0) {
            switch (it) {
                case IT_CANNED: case IT_SNACK: case IT_MEAL: gotFood += stored; break;
                case IT_WATER: case IT_SODA: case IT_COFFEE: gotWater += stored; break;
                default: gotOther++; break;
            }
        }
    }
    char buf[96];
    snprintf(buf, sizeof(buf), "Loot: +%d food, +%d water, +%d other, +$%d.",
             gotFood, gotWater, gotOther, gotCash);
    logAdd("%s", buf);

    /* risk: injury chance, companions make you careful */
    int riskChance = 10 + L->risk * 8;
    if (nc > 0) riskChance /= 2;
    if (rand() % 100 < riskChance) {
        int dmg = 5 + L->risk * 3;
        g.st.health -= dmg;
        logAdd("Injury while scavenging! -%d health.", dmg);
    }
    clampStats();

    if (g.st.health <= 0) { gameOver(1); return; }
    if (g.st.sanity <= 0) { gameOver(2); return; }

    if (g.hoursLeft <= 0 && !g.prologue) { endDay(); return; }
    maybeEvent();
}

/* ---- actions ---- */
static void doEat(int kind) {
    if (g.inv.food[kind] <= 0 || g.ap <= 0) return;
    g.inv.food[kind]--;
    g.ap--;
    int f = 0, s = 0, h = 0;
    switch (kind) {
        case 0: f = 18; break;                 /* canned */
        case 1: f = 10; s = 3; break;          /* snack */
        case 2: f = 30; s = 5; h = 3; break;   /* hot meal */
        default: break;
    }
    g.st.food += f; g.st.sanity += s; g.st.health += h;
    clampStats();
    logAdd("Ate %s. +%d food.", (const char *[]){"canned food","snacks","a hot meal"}[kind], f);
    if (g.ap <= 0 && !g.prologue && g.hoursLeft <= 0) endDay();
}

static void doDrink(int kind) {
    if (g.inv.drink[kind] <= 0 || g.ap <= 0) return;
    g.inv.drink[kind]--;
    g.ap--;
    int w = 0, s = 0;
    switch (kind) {
        case 0: w = 20; break;                 /* water */
        case 1: w = 12; s = 4; break;          /* soda */
        case 2: w = 8; s = 6; break;           /* coffee */
        default: break;
    }
    g.st.water += w; g.st.sanity += s;
    clampStats();
    logAdd("Drank %s. +%d water.", (const char *[]){"water","soda","coffee"}[kind], w);
    if (g.ap <= 0 && !g.prologue && g.hoursLeft <= 0) endDay();
}

static void doRest(void) {
    if (g.ap <= 0) return;
    g.ap--;
    g.hour += 2;
    g.hoursLeft -= 2;
    g.st.health += 8;
    g.st.sanity += 6;
    clampStats();
    logAdd("You rest briefly. +8 health, +6 sanity.");
    if (g.hoursLeft <= 0 && !g.prologue) { endDay(); return; }
    if (g.ap <= 0 && !g.prologue && g.hoursLeft <= 0) endDay();
}

static void doFire(void) {
    if (g.ap <= 0 || g.inv.fuel <= 0 || g.fire) return;
    g.ap--;
    g.inv.fuel--;
    g.fire = 1;
    g.st.temp += 8;
    clampStats();
    logAdd("You light a fire. It burns until nightfall. +8 temp.");
}

static void doHeal(void) {
    if (g.ap <= 0 || g.inv.medkit <= 0) return;
    g.ap--;
    g.inv.medkit--;
    g.st.health += 25;
    clampStats();
    logAdd("Used a medkit. +25 health.");
}

static void doGearView(void) { g.state = ST_GEAR; }

/* ---- crafting ---- */
typedef struct { const char *name, *desc; int cloth, scrap, fuel; } Recipe;
static const Recipe RECIPES[] = {
    { "BLANKET", "Warm bedding. Cuts night cold by 4.", 2, 0, 0 },
    { "SHELTER KIT", "Reinforced walls. Cuts night cold by 3.", 3, 2, 0 },
    { "AMMO x3", "Salvage rounds from scrap.", 0, 2, 0 },
    { "THERMAL PACK", "Chemical warmer. +12 body temperature now.", 1, 0, 1 },
};
#define RECIPE_N 4

static void doCraft(int i) {
    const Recipe *r = &RECIPES[i];
    if (g.ap <= 0) return;
    if (g.inv.cloth < r->cloth || g.inv.scrap < r->scrap || g.inv.fuel < r->fuel) return;
    g.ap--;
    g.hour += 1;
    g.hoursLeft -= 1;
    g.inv.cloth -= r->cloth;
    g.inv.scrap -= r->scrap;
    g.inv.fuel -= r->fuel;
    switch (i) {
        case 0: g.inv.blanket = 1; break;
        case 1: g.inv.shelter = 1; break;
        case 2: g.inv.ammo += 3; break;
        case 3: g.st.temp += 12; break;
        default: break;
    }
    clampStats();
    logAdd("Crafted: %s.", r->name);
    if (g.hoursLeft <= 0 && !g.prologue) endDay();
}

/* ---- market ---- */
typedef struct { const char *name; int cost; Item item; int n; } BuyEntry;
static const BuyEntry BUY_LIST[] = {
    { "CANNED FOOD", 12, IT_CANNED, 1 },
    { "SNACKS", 8, IT_SNACK, 1 },
    { "HOT MEAL", 18, IT_MEAL, 1 },
    { "WATER", 8, IT_WATER, 1 },
    { "SODA", 10, IT_SODA, 1 },
    { "COFFEE", 12, IT_COFFEE, 1 },
    { "MEDKIT", 25, IT_MEDKIT, 1 },
    { "FUEL", 15, IT_FUEL, 1 },
    { "CLOTH", 10, IT_CLOTH, 1 },
    { "SCRAP", 6, IT_SCRAP, 1 },
};
#define BUY_N ((int)(sizeof(BUY_LIST) / sizeof(BUY_LIST[0])))

static void doBuy(int i) {
    const BuyEntry *b = &BUY_LIST[i];
    if (g.money < b->cost) { logAdd("Not enough money."); return; }
    if (storageUsed() + b->n > STORAGE_CAP) { logAdd("Storage full!"); return; }
    g.money -= b->cost;
    giveItem(b->item, b->n);
    logAdd("Bought %s for $%d.", b->name, b->cost);
}

static int sellPrice(Item it) {
    switch (it) {
        case IT_CANNED: return 6;
        case IT_SNACK: return 3;
        case IT_MEAL: return 9;
        case IT_WATER: return 4;
        case IT_SODA: return 5;
        case IT_COFFEE: return 6;
        case IT_MEDKIT: return 12;
        case IT_FUEL: return 8;
        case IT_CLOTH: return 3;
        case IT_AMMO: return 2;
        case IT_SCRAP: return 4;
        default: return 0;
    }
}

static void doSell(Item it) {
    int have;
    switch (it) {
        case IT_CANNED: have = g.inv.food[0]; break;
        case IT_SNACK: have = g.inv.food[1]; break;
        case IT_MEAL: have = g.inv.food[2]; break;
        case IT_WATER: have = g.inv.drink[0]; break;
        case IT_SODA: have = g.inv.drink[1]; break;
        case IT_COFFEE: have = g.inv.drink[2]; break;
        case IT_MEDKIT: have = g.inv.medkit; break;
        case IT_FUEL: have = g.inv.fuel; break;
        case IT_CLOTH: have = g.inv.cloth; break;
        case IT_AMMO: have = g.inv.ammo; break;
        case IT_SCRAP: have = g.inv.scrap; break;
        default: return;
    }
    if (have <= 0) return;
    int price = sellPrice(it);
    switch (it) {
        case IT_CANNED: g.inv.food[0]--; break;
        case IT_SNACK: g.inv.food[1]--; break;
        case IT_MEAL: g.inv.food[2]--; break;
        case IT_WATER: g.inv.drink[0]--; break;
        case IT_SODA: g.inv.drink[1]--; break;
        case IT_COFFEE: g.inv.drink[2]--; break;
        case IT_MEDKIT: g.inv.medkit--; break;
        case IT_FUEL: g.inv.fuel--; break;
        case IT_CLOTH: g.inv.cloth--; break;
        case IT_AMMO: g.inv.ammo--; break;
        case IT_SCRAP: g.inv.scrap--; break;
        default: break;
    }
    g.money += price;
    logAdd("Sold %s for $%d.", ITEM_NAME[it], price);
}

static void doRecruit(void) {
    if (g.money < 70) { logAdd("Recruiting costs $70."); return; }
    for (int i = 0; i < MAX_COMP; i++) {
        if (!g.comp[i].active) {
            g.money -= 70;
            const char *names[] = { "MAYA", "OLEG", "JUN", "ASA", "REN", "KAI" };
            snprintf(g.comp[i].name, 14, "%s", names[rand() % 6]);
            g.comp[i].active = 1;
            g.comp[i].aff = 50;
            g.comp[i].health = 80;
            logAdd("%s joined for $70. They eat, but they keep you sane.", g.comp[i].name);
            return;
        }
    }
    logAdd("No room in your group.");
}

/* ---- night phase ---- */
static void endDay(void) {
    int nc = compCount();

    /* night cold */
    int cold = g.coldArrived ? 30 : 14;
    if (g.fire) cold -= g.coldArrived ? 8 : 7;
    if (g.inv.cloth > 0) cold -= 2;
    if (g.inv.blanket) cold -= 4;
    if (g.inv.shelter) cold -= 3;
    if (cold < 2) cold = 2;
    g.st.temp -= cold;
    logAdd("Night cold: -%d temperature.", cold);

    /* weather */
    int wd = applyWeatherTemp();
    if (wd) logAdd("Weather (%s): %+d temperature.", WEATHER_NAME[g.weather], wd);

    /* consumption: you + companions */
    g.st.food -= 12 + 6 * nc;
    g.st.water -= 14 + 7 * nc;
    if (nc) logAdd("Your group consumed extra supplies (-%d food, -%d water).",
                   6 * nc, 7 * nc);

    /* sanity */
    int sanDrain = 3 + (g.coldArrived ? 3 : 0) - 2 * nc;
    if (g.st.temp < 30) sanDrain += 3;
    if (g.st.temp <= 0) sanDrain += 4;
    if (sanDrain < 0) sanDrain = 0;
    g.st.sanity -= sanDrain;

    /* recovery when well fed, hydrated and warm */
    if (g.st.food > 50 && g.st.water > 50 && g.st.temp > 40) {
        g.st.health += 5;
        g.st.sanity += 3;
        logAdd("You rested well. +5 health, +3 sanity.");
    }

    /* companions through the night */
    for (int i = 0; i < MAX_COMP; i++) {
        Companion *c = &g.comp[i];
        if (!c->active) continue;
        c->health -= (g.st.temp < 30 ? 10 : 4) + (g.coldArrived ? 4 : 0);
        if (g.st.food > 40 && g.st.water > 40) c->aff += 2;
        else c->aff -= 3;
        if (c->aff < 25 && rand() % 100 < 30) {
            int steal = rand() % 3;
            int had = 0;
            if (steal == 0 && g.inv.food[0] > 0) { g.inv.food[0]--; had = 1; }
            else if (steal == 1 && g.inv.drink[0] > 0) { g.inv.drink[0]--; had = 1; }
            else if (steal == 2 && g.inv.scrap > 0) { g.inv.scrap--; had = 1; }
            if (had) logAdd("%s stole something in the night.", c->name);
        }
        if (c->health <= 0) {
            c->active = 0;
            logAdd("%s did not survive the night.", c->name);
        } else if (c->aff <= 0) {
            c->active = 0;
            logAdd("%s left in the night, fed up.", c->name);
        }
    }

    clampStats();
    if (g.st.health <= 0) { gameOver(1); return; }
    if (g.st.sanity <= 0) { gameOver(2); return; }

    /* advance clock to next morning */
    g.hour += 12;                    /* night */
    if (g.hoursLeft > 0) g.hour += g.hoursLeft;  /* unused daylight passes too */
    g.day++;
    g.ap = MAX_AP;
    g.hoursLeft = DAY_HOURS;
    g.fire = 0;
    g.weather = (Weather)(rand() % 5);

    /* cold arrival check */
    if (!g.coldArrived && g.hour >= COLD_AT) {
        g.coldArrived = 1;
        logAdd("THE EXTREME COLD HAS ARRIVED. Nights are lethal now.");
    }
    logAdd("DAY %d begins. Weather: %s.", g.day, WEATHER_NAME[g.weather]);
}

/* ---- draw helpers ---- */
static void drawPanel(Rectangle r, Color fill) {
    DrawRectangleRounded(r, 0.06f, 8, fill);
    DrawRectangleRoundedLinesEx(r, 0.06f, 8, 1.5f, C_EDGE);
}

static float hoverA[40];

static bool drawButton(int id, Rectangle r, const char *text, int fontSize,
                       Color base, bool enabled, const char *tip) {
    if (id >= 40) id = 39;
    Vector2 m = GetMousePosition();
    bool hover = enabled && CheckCollisionPointRec(m, r);
    hoverA[id] = flerp(hoverA[id], hover ? 1.0f : 0.0f, 0.3f);
    float h = hoverA[id];
    Color fill = enabled ? ColorLerp(base, ColorBrightness(base, 0.35f), h)
                         : (Color){ 30, 36, 50, 255 };
    DrawRectangleRounded(r, 0.14f, 10, fill);
    if (enabled) {
        Color bc = h > 0.05f ? ColorAlpha(C_ICE, 0.35f + 0.6f * h)
                             : ColorAlpha(C_ICE, 0.4f);
        DrawRectangleRoundedLinesEx(r, 0.14f, 10, 1.5f + h, bc);
    } else {
        DrawRectangleRoundedLinesEx(r, 0.14f, 10, 1.5f, C_EDGE);
    }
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
    int fs = 13;
    int tw = MeasureText(g_tip, fs);
    int th = fs + 12;
    float x = m.x + 14, y = m.y + 14;
    if (x + tw + 16 > SCREEN_W) x = m.x - tw - 22;
    if (y + th > SCREEN_H) y = m.y - th - 10;
    Rectangle r = { x, y, (float)tw + 16, (float)th };
    DrawRectangleRounded(r, 0.15f, 6, ColorAlpha((Color){ 8, 12, 24, 235 }, 0.95f));
    DrawRectangleRoundedLinesEx(r, 0.15f, 6, 1.0f, C_ICE_D);
    DrawText(g_tip, (int)x + 8, (int)y + 6, fs, C_TEXT);
}

static void drawBar(Rectangle r, float frac, Color col, const char *label,
                    int value, const char *tip) {
    DrawRectangleRounded(r, 0.5f, 6, (Color){ 15, 20, 34, 255 });
    float fw = r.width * fclamp(frac, 0.0f, 1.0f);
    if (fw > 2) DrawRectangleRounded((Rectangle){ r.x, r.y, fw, r.height }, 0.5f, 6, col);
    DrawRectangleRoundedLinesEx(r, 0.5f, 6, 1.0f, C_EDGE);
    char buf[48];
    snprintf(buf, sizeof(buf), "%s %d", label, value);
    DrawText(buf, (int)r.x + 6, (int)r.y + (r.height - 11) / 2, 11, C_TEXT);
    Vector2 m = GetMousePosition();
    if (tip && tip[0] && CheckCollisionPointRec(m, r)) {
        g_tipShow = true; snprintf(g_tip, sizeof(g_tip), "%s", tip);
    }
}

/* ---- scene ---- */
static void drawScene(Rectangle r) {
    /* sky gradient */
    Color top = g.coldArrived ? (Color){ 8, 12, 26, 255 } : (Color){ 16, 24, 44, 255 };
    Color bot = g.coldArrived ? (Color){ 26, 38, 62, 255 } : (Color){ 34, 46, 72, 255 };
    int bands = 24;
    for (int i = 0; i < bands; i++) {
        Color c = ColorLerp(top, bot, (float)i / (bands - 1));
        DrawRectangle((int)r.x, (int)(r.y + r.height * i / bands),
                      (int)r.width, (int)(r.height / bands) + 1, c);
    }
    float t = (float)GetTime();

    /* distant buildings */
    int n = 9;
    for (int i = 0; i < n; i++) {
        float bx = r.x + 10 + i * (r.width - 20) / n;
        float bw = (r.width - 20) / n - 6;
        float bh = 60 + ((i * 53) % 90);
        Rectangle b = { bx, r.y + r.height - 46 - bh, bw, bh + 46 };
        DrawRectangleRounded(b, 0.04f, 4, (Color){ 18, 26, 44, 255 });
        /* windows */
        for (int wy = 0; wy < 4; wy++) {
            for (int wx = 0; wx < 2; wx++) {
                bool lit = ((i * 7 + wy * 3 + wx) % 5) == 0;
                DrawRectangle((int)b.x + 6 + wx * ((int)b.width / 2),
                              (int)b.y + 8 + wy * 16, 8, 10,
                              lit ? (Color){ 250, 200, 110, 200 } : (Color){ 30, 40, 62, 255 });
            }
        }
    }
    /* snow ground */
    DrawRectangle((int)r.x, (int)(r.y + r.height - 46), (int)r.width, 46,
                  g.coldArrived ? (Color){ 150, 170, 200, 255 } : (Color){ 110, 130, 165, 255 });

    /* fire glow */
    if (g.fire) {
        float fx = r.x + r.width / 2, fy = r.y + r.height - 40;
        float fl = 0.7f + 0.3f * sinf(t * 9.0f);
        DrawCircle((int)fx, (int)fy, 26 * fl, ColorAlpha((Color){ 255, 140, 40, 90 }, 0.35f));
        DrawCircle((int)fx, (int)fy, 10 * fl, (Color){ 255, 190, 80, 255 });
        DrawCircle((int)fx, (int)(fy - 6), 6 * fl, (Color){ 255, 230, 140, 255 });
    }

    /* falling snow */
    int flakes = 55;
    for (int i = 0; i < flakes; i++) {
        float speed = 18.0f + (i % 7) * 6.0f;
        float fx = fmodf(i * 137.0f + t * (10.0f + (i % 5) * 4.0f), r.width);
        float fy = fmodf(i * 89.0f + t * speed, r.height);
        float size = 1.0f + (i % 3);
        DrawCircle((int)(r.x + fx), (int)(r.y + fy), size,
                   ColorAlpha(WHITE, 0.35f + (i % 4) * 0.12f));
    }

    /* cold arrived tint */
    if (g.coldArrived) {
        DrawRectangle((int)r.x, (int)r.y, (int)r.width, (int)r.height,
                      ColorAlpha((Color){ 90, 140, 220, 255 }, 30));
    }
    DrawRectangleRoundedLinesEx(r, 0.05f, 8, 1.5f, C_EDGE);
}

/* ---- header ---- */
static void drawHeader(void) {
    DrawRectangle(0, 0, SCREEN_W, 52, (Color){ 14, 20, 36, 255 });
    DrawRectangle(0, 51, SCREEN_W, 1, C_EDGE);

    DrawText("DOOMSDAY: EXTREME COLD", 12, 8, 14, C_ICE);
    if (g.prologue) {
        DrawText("PROLOGUE", 12, 28, 12, C_GREEN);
    } else {
        DrawText(TextFormat("DAY %d", g.day), 12, 28, 12, C_TEXT);
    }
    for (int i = 0; i < (g.prologue ? PROLOGUE_AP : MAX_AP); i++) {
        Rectangle pip = { 90 + i * 16, 30, 10, 10 };
        DrawRectangleRounded(pip, 0.3f, 4,
            i < g.ap ? C_GREEN : (Color){ 40, 50, 70, 255 });
    }

    /* clock */
    char clk[16];
    snprintf(clk, sizeof(clk), "%02d:00", g.hour % 24);
    int cw = MeasureText(clk, 20);
    DrawText(clk, (SCREEN_W - cw) / 2, 6, 20, C_TEXT);

    /* countdown */
    int left = COLD_AT - g.hour;
    if (left < 0) left = 0;
    const char *cd;
    Color cdc;
    if (g.coldArrived) { cd = "COLD HAS ARRIVED"; cdc = C_RED; }
    else if (left <= 12) { cd = TextFormat("COLD IN %dh", left); cdc = C_RED; }
    else { cd = TextFormat("COLD IN %dh", left); cdc = C_ICE; }
    int cwd = MeasureText(cd, 12);
    DrawText(cd, (SCREEN_W - cwd) / 2, 32, 12, cdc);

    /* weather + money */
    char right[64];
    snprintf(right, sizeof(right), "%s   $%d", WEATHER_NAME[g.weather], g.money);
    int rw = MeasureText(right, 13);
    DrawText(right, SCREEN_W - rw - 12, 10, 13, C_AMBER);
    DrawText(g.fire ? "FIRE LIT" : "NO FIRE", SCREEN_W - rw - 12, 30, 11,
             g.fire ? (Color){ 255, 160, 60, 255 } : C_DIM);
}

/* ---- log ---- */
static void drawLog(Rectangle r) {
    drawPanel(r, (Color){ 18, 25, 40, 255 });
    int first = g.logN - MAX_LOG;
    if (first < 0) first = 0;
    for (int i = 0; i < MAX_LOG; i++) {
        int idx = first + i;
        if (idx >= g.logN) break;
        DrawText(g.log[idx % MAX_LOG], (int)r.x + 10, (int)r.y + 8 + i * 18, 12,
                 i == MAX_LOG - 1 || idx == g.logN - 1 ? C_TEXT : C_DIM);
    }
}

/* ---- right resource panel ---- */
static void drawRightPanel(void) {
    Rectangle p = { 664, 60, 284, 468 };
    drawPanel(p, C_PANEL);

    DrawText("VITALS", 676, 68, 12, C_ICE);
    struct { const char *name; float v; Color c; const char *tip; } bars[5] = {
        { "HEALTH", g.st.health, C_GREEN, "Reach 0 and you die." },
        { "SANITY", g.st.sanity, (Color){ 167, 139, 250 }, "Cold and hunger erode sanity. Reach 0 and you break." },
        { "TEMP", g.st.temp, C_ICE, "Body temperature. Night cold drains it; fire, clothes and shelter protect." },
        { "FOOD", g.st.food, C_AMBER, "Hunger. Drains every night. Eat to restore." },
        { "WATER", g.st.water, (Color){ 96, 165, 250 }, "Hydration. Drains every night. Drink to restore." },
    };
    for (int i = 0; i < 5; i++) {
        Rectangle b = { 676, 86 + i * 26, 260, 18 };
        Color c = bars[i].c;
        if (i == 0 && bars[i].v < 30) c = C_RED;
        if (i == 2 && bars[i].v < 30) c = (Color){ 96, 165, 250 };
        drawBar(b, bars[i].v / 100.0f, c, bars[i].name, (int)bars[i].v, bars[i].tip);
    }

    /* storage + money */
    int used = storageUsed();
    Rectangle sb = { 676, 222, 260, 16 };
    drawBar(sb, used / (float)STORAGE_CAP, used > STORAGE_CAP * 0.85 ? C_RED : C_ICE_D,
            "STORAGE", used,
            TextFormat("Storage %d/%d. Food, water and materials take space.",
                       used, STORAGE_CAP));
    char mbuf[32];
    snprintf(mbuf, sizeof(mbuf), "MONEY  $%d", g.money);
    DrawText(mbuf, 676, 244, 12, C_AMBER);

    /* inventory grid */
    DrawText("INVENTORY", 676, 264, 12, C_ICE);
    Item grid[11] = { IT_CANNED, IT_SNACK, IT_MEAL, IT_WATER, IT_SODA, IT_COFFEE,
                      IT_MEDKIT, IT_FUEL, IT_CLOTH, IT_AMMO, IT_SCRAP };
    for (int i = 0; i < 11; i++) {
        int col = i % 3, row = i / 3;
        Rectangle chip = { 676 + col * 88, 282 + row * 30, 84, 26 };
        int cnt = 0;
        switch (grid[i]) {
            case IT_CANNED: cnt = g.inv.food[0]; break;
            case IT_SNACK: cnt = g.inv.food[1]; break;
            case IT_MEAL: cnt = g.inv.food[2]; break;
            case IT_WATER: cnt = g.inv.drink[0]; break;
            case IT_SODA: cnt = g.inv.drink[1]; break;
            case IT_COFFEE: cnt = g.inv.drink[2]; break;
            case IT_MEDKIT: cnt = g.inv.medkit; break;
            case IT_FUEL: cnt = g.inv.fuel; break;
            case IT_CLOTH: cnt = g.inv.cloth; break;
            case IT_AMMO: cnt = g.inv.ammo; break;
            case IT_SCRAP: cnt = g.inv.scrap; break;
            default: break;
        }
        DrawRectangleRounded(chip, 0.18f, 6, cnt > 0 ? C_PANEL2 : (Color){ 20, 26, 42, 255 });
        DrawRectangleRoundedLinesEx(chip, 0.18f, 6, 1.0f, cnt > 0 ? C_EDGE : (Color){ 36, 44, 62, 255 });
        char label[24];
        snprintf(label, sizeof(label), "%s x%d", ITEM_NAME[grid[i]], cnt);
        DrawText(label, (int)chip.x + 6, (int)chip.y + 7, 10, cnt > 0 ? C_TEXT : C_DIM);
        Vector2 m = GetMousePosition();
        if (CheckCollisionPointRec(m, chip)) {
            g_tipShow = true;
            snprintf(g_tip, sizeof(g_tip), "%s: %d in storage", ITEM_NAME[grid[i]], cnt);
        }
    }

    /* companions */
    DrawText("COMPANIONS", 676, 416, 12, C_ICE);
    int any = 0;
    for (int i = 0; i < MAX_COMP; i++) {
        Companion *c = &g.comp[i];
        if (!c->active) continue;
        any = 1;
        Rectangle card = { 676, 434 + (i ? 52 : 0), 260, 48 };
        drawPanel(card, C_PANEL2);
        DrawText(c->name, (int)card.x + 8, (int)card.y + 5, 12, C_TEXT);
        drawBar((Rectangle){ card.x + 8, card.y + 20, 120, 10 }, c->aff / 100.0f,
                c->aff > 40 ? C_GREEN : C_RED, "AFF", c->aff,
                "Affinity. Feed them and stay warm to keep it up. Low affinity means they steal or leave.");
        drawBar((Rectangle){ card.x + 134, card.y + 20, 120, 10 }, c->health / 100.0f,
                c->health > 40 ? (Color){ 96, 165, 250 } : C_RED, "HP", c->health,
                "Companion health. The cold hurts them. If it reaches 0, they die.");
    }
    if (!any) {
        DrawText("None. Recruit at the market ($70).", 676, 438, 11, C_DIM);
        DrawText("Each adds night hunger but slows sanity drain.", 676, 454, 10, C_DIM);
    }
}

/* ---- action bar ---- */
static void drawActions(void) {
    Rectangle base = { 12, 428, 640, 100 };
    const char *row1[5] = { "SEARCH", "EAT", "DRINK", "REST", "FIRE" };
    const char *row2[5] = { "HEAL", "CRAFT", "MARKET", "GEAR", "END DAY" };
    const char *tips1[5] = {
        "Scavenge a location. Costs 1 AP plus several hours.",
        "Consume food to restore hunger.",
        "Consume water to restore hydration.",
        "Rest 2 hours: +8 health, +6 sanity.",
        "Burn 1 fuel for warmth until nightfall.",
    };
    const char *tips2[5] = {
        "Use a medkit: +25 health.",
        "Craft blankets, shelters and more from materials.",
        "Buy and sell supplies with money.",
        "View clothing and equipment.",
        "Sleep until morning. Night brings cold and danger.",
    };
    float bw = 121, bh = 44, gap = 8;
    for (int i = 0; i < 5; i++) {
        Rectangle r1 = { base.x + i * (bw + gap), base.y, bw, bh };
        Rectangle r2 = { base.x + i * (bw + gap), base.y + 52, bw, bh };
        bool en1 = g.ap > 0;
        bool en2 = g.ap > 0;
        if (i == 1) en1 = en1 && (g.inv.food[0] + g.inv.food[1] + g.inv.food[2] > 0);
        if (i == 2) en1 = en1 && (g.inv.drink[0] + g.inv.drink[1] + g.inv.drink[2] > 0);
        if (i == 4) en1 = en1 && g.inv.fuel > 0 && !g.fire;
        if (i == 0) en2 = en2 && g.inv.medkit > 0;
        if (i == 4 && g.prologue) en2 = true;

        bool click = false;
        if (i == 4 && g.prologue) {
            /* pulsing BEGIN SURVIVAL button */
            float pulse = 0.5f + 0.5f * sinf(GetTime() * 4.0f);
            Color bc = ColorLerp((Color){ 22, 74, 46, 255 }, (Color){ 34, 120, 70, 255 }, pulse);
            if (drawButton(30 + i, r2, "BEGIN SURVIVAL", 12, bc, true,
                           "Start Day 1. The extreme cold countdown begins."))
                click = true;
            if (click) beginSurvival();
            continue;
        }
        if (drawButton(i, r1, row1[i], 13, C_PANEL2, en1, tips1[i])) {
            if (i == 0) g.state = ST_SEARCH;
            else if (i == 1) g.state = ST_EAT;
            else if (i == 2) g.state = ST_DRINK;
            else if (i == 3) doRest();
            else if (i == 4) doFire();
        }
        if (drawButton(20 + i, r2, row2[i], 13, C_PANEL2, en2, tips2[i])) {
            if (i == 0) doHeal();
            else if (i == 1) g.state = ST_CRAFT;
            else if (i == 2) g.state = ST_MARKET;
            else if (i == 3) doGearView();
            else if (i == 4) {
                if (g.hoursLeft <= 0 || g.ap <= 0) endDay();
                else endDay();
            }
        }
    }
}

static void drawPlayBase(void) {
    drawHeader();
    drawScene((Rectangle){ 12, 60, 640, 268 });
    drawLog((Rectangle){ 12, 336, 640, 84 });
    drawRightPanel();
}

static void drawPlay(void) {
    drawPlayBase();
    drawActions();
}

/* ---- overlays ---- */
static void drawOverlayBg(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, ColorAlpha((Color){ 4, 6, 12, 255 }, 190));
}

static void drawTextWrap(const char *text, Rectangle r, int fontSize, Color col) {
    int y = (int)r.y;
    char line[160];
    int lineLen = 0;
    const char *p = text;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p) break;
        const char *ws = p;
        while (*p && *p != ' ') p++;
        int wlen = (int)(p - ws);
        if (wlen > 150) wlen = 150;
        char test[160];
        memcpy(test, line, lineLen);
        test[lineLen] = ' ';
        memcpy(test + lineLen + 1, ws, wlen);
        test[lineLen + 1 + wlen] = 0;
        if (lineLen > 0 && MeasureText(test, fontSize) > r.width) {
            line[lineLen - 1] = 0;
            DrawText(line, (int)r.x, y, fontSize, col);
            y += fontSize + 3;
            lineLen = 0;
            if (y + fontSize > r.y + r.height) return;
            memcpy(line, ws, wlen);
            line[wlen] = 0;
            lineLen = wlen;
        } else {
            memcpy(line + lineLen, ws, wlen);
            lineLen += wlen;
            line[lineLen++] = ' ';
        }
    }
    if (lineLen > 0 && y + fontSize <= r.y + r.height) {
        line[lineLen - 1] = 0;
        DrawText(line, (int)r.x, y, fontSize, col);
    }
}

static void drawSearchOverlay(void) {
    drawOverlayBg();
    Rectangle p = { 100, 50, 760, 440 };
    drawPanel(p, C_PANEL);
    DrawText("CHOOSE A LOCATION", 120, 64, 16, C_ICE);
    DrawText("Each search costs 1 AP plus hours. Companions improve your odds.",
             120, 86, 11, C_DIM);

    for (int i = 0; i < 5; i++) {
        const Location *L = &LOCATIONS[i];
        int col = i % 3, row = i / 3;
        Rectangle card = { 120 + col * 244, 108 + row * 164, 232, 152 };
        Vector2 m = GetMousePosition();
        bool hover = CheckCollisionPointRec(m, card);
        bool enabled = g.ap > 0;
        Color fill = enabled ? (hover ? ColorBrightness(C_PANEL2, 0.12f) : C_PANEL2)
                             : (Color){ 26, 30, 42, 255 };
        DrawRectangleRounded(card, 0.07f, 8, fill);
        DrawRectangleRoundedLinesEx(card, 0.07f, 8, hover && enabled ? 2.0f : 1.2f,
                                    hover && enabled ? C_ICE : C_EDGE);
        DrawText(L->name, (int)card.x + 10, (int)card.y + 8, 13,
                 enabled ? C_TEXT : C_DIM);
        char meta[48];
        snprintf(meta, sizeof(meta), "RISK %d   TIME %dh", L->risk, L->hours);
        DrawText(meta, (int)card.x + 10, (int)card.y + 28, 10,
                 L->risk >= 3 ? C_RED : (L->risk == 2 ? C_AMBER : C_GREEN));
        drawTextWrap(L->desc, (Rectangle){ card.x + 10, card.y + 46, card.width - 20, 60 },
                     10, C_DIM);
        if (hover && enabled) {
            g_tipShow = true;
            snprintf(g_tip, sizeof(g_tip), "Search here: 1 AP, %d hours, risk %d.",
                     L->hours, L->risk);
        }
        if (hover && enabled && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            g.state = ST_PLAY;
            doSearchAt(i);
            return;
        }
    }
    if (drawButton(38, (Rectangle){ 700, 448, 140, 30 }, "CANCEL", 12, C_PANEL2, true, ""))
        g.state = ST_PLAY;
}

static void drawEatDrink(void) {
    drawOverlayBg();
    bool eat = g.state == ST_EAT;
    Rectangle p = { 250, 90, 460, 360 };
    drawPanel(p, C_PANEL);
    DrawText(eat ? "EAT SOMETHING" : "DRINK SOMETHING", 270, 104, 16, C_ICE);
    DrawText("Costs 1 AP.", 270, 126, 11, C_DIM);

    const char *names[3];
    const char *effects[3];
    int counts[3];
    if (eat) {
        names[0] = "CANNED FOOD"; names[1] = "SNACKS"; names[2] = "HOT MEAL";
        effects[0] = "+18 food"; effects[1] = "+10 food, +3 sanity"; effects[2] = "+30 food, +5 sanity, +3 health";
        counts[0] = g.inv.food[0]; counts[1] = g.inv.food[1]; counts[2] = g.inv.food[2];
    } else {
        names[0] = "WATER"; names[1] = "SODA"; names[2] = "COFFEE";
        effects[0] = "+20 water"; effects[1] = "+12 water, +4 sanity"; effects[2] = "+8 water, +6 sanity";
        counts[0] = g.inv.drink[0]; counts[1] = g.inv.drink[1]; counts[2] = g.inv.drink[2];
    }
    for (int i = 0; i < 3; i++) {
        Rectangle row = { 270, 150 + i * 64, 420, 54 };
        bool enabled = counts[i] > 0 && g.ap > 0;
        Color fill = enabled ? C_PANEL2 : (Color){ 26, 30, 42, 255 };
        DrawRectangleRounded(row, 0.12f, 8, fill);
        DrawRectangleRoundedLinesEx(row, 0.12f, 8, 1.2f, enabled ? C_EDGE : (Color){ 36, 44, 62, 255 });
        char label[64];
        snprintf(label, sizeof(label), "%s  x%d", names[i], counts[i]);
        DrawText(label, (int)row.x + 12, (int)row.y + 8, 13, enabled ? C_TEXT : C_DIM);
        DrawText(effects[i], (int)row.x + 12, (int)row.y + 30, 11, C_DIM);
        Vector2 m = GetMousePosition();
        if (enabled && CheckCollisionPointRec(m, row)) {
            DrawRectangleRoundedLinesEx(row, 0.12f, 8, 2.0f, C_ICE);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if (eat) doEat(i); else doDrink(i);
                g.state = ST_PLAY;
                return;
            }
        }
    }
    if (drawButton(37, (Rectangle){ 560, 408, 130, 28 }, "BACK", 12, C_PANEL2, true, ""))
        g.state = ST_PLAY;
}

static void drawCraft(void) {
    drawOverlayBg();
    Rectangle p = { 220, 70, 520, 400 };
    drawPanel(p, C_PANEL);
    DrawText("CRAFTING", 240, 84, 16, C_ICE);
    DrawText("Each recipe costs 1 AP and 1 hour.", 240, 106, 11, C_DIM);

    for (int i = 0; i < RECIPE_N; i++) {
        const Recipe *r = &RECIPES[i];
        Rectangle row = { 240, 130 + i * 66, 480, 56 };
        bool have = g.inv.cloth >= r->cloth && g.inv.scrap >= r->scrap && g.inv.fuel >= r->fuel;
        bool enabled = have && g.ap > 0;
        DrawRectangleRounded(row, 0.12f, 8, enabled ? C_PANEL2 : (Color){ 26, 30, 42, 255 });
        DrawRectangleRoundedLinesEx(row, 0.12f, 8, 1.2f, enabled ? C_EDGE : (Color){ 36, 44, 62, 255 });
        DrawText(r->name, (int)row.x + 12, (int)row.y + 7, 13, enabled ? C_TEXT : C_DIM);
        char mats[96];
        snprintf(mats, sizeof(mats), "%s  |  %s", r->desc,
                 TextFormat("cloth %d/%d  scrap %d/%d  fuel %d/%d",
                            g.inv.cloth, r->cloth, g.inv.scrap, r->scrap,
                            g.inv.fuel, r->fuel));
        drawTextWrap(mats, (Rectangle){ row.x + 12, row.y + 26, row.width - 24, 28 }, 10, C_DIM);
        Vector2 m = GetMousePosition();
        if (enabled && CheckCollisionPointRec(m, row)) {
            DrawRectangleRoundedLinesEx(row, 0.12f, 8, 2.0f, C_ICE);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                doCraft(i);
                g.state = ST_PLAY;
                return;
            }
        }
    }
    if (drawButton(36, (Rectangle){ 590, 430, 130, 28 }, "BACK", 12, C_PANEL2, true, ""))
        g.state = ST_PLAY;
}

static void drawGear(void) {
    drawOverlayBg();
    Rectangle p = { 280, 110, 400, 320 };
    drawPanel(p, C_PANEL);
    DrawText("GEAR & CLOTHING", 300, 124, 16, C_ICE);

    struct { const char *name; bool owned; const char *tip; } items[3] = {
        { "WINTER CLOTHES", g.inv.cloth > 0, "Cloth layers soften weather and night cold." },
        { "BLANKET", g.inv.blanket, "Crafted from 2 cloth. Cuts night cold by 4." },
        { "SHELTER KIT", g.inv.shelter, "Crafted from 3 cloth + 2 scrap. Cuts night cold by 3." },
    };
    for (int i = 0; i < 3; i++) {
        Rectangle row = { 300, 160 + i * 70, 360, 58 };
        DrawRectangleRounded(row, 0.12f, 8, items[i].owned ? C_PANEL2 : (Color){ 26, 30, 42, 255 });
        DrawRectangleRoundedLinesEx(row, 0.12f, 8, 1.2f, items[i].owned ? C_ICE_D : (Color){ 36, 44, 62, 255 });
        DrawText(items[i].name, (int)row.x + 12, (int)row.y + 8, 13,
                 items[i].owned ? C_TEXT : C_DIM);
        DrawText(items[i].owned ? "OWNED" : "NOT OWNED", (int)row.x + 12, (int)row.y + 30, 10,
                 items[i].owned ? C_GREEN : C_DIM);
        Vector2 m = GetMousePosition();
        if (CheckCollisionPointRec(m, row)) {
            g_tipShow = true;
            snprintf(g_tip, sizeof(g_tip), "%s", items[i].tip);
        }
    }
    if (drawButton(35, (Rectangle){ 540, 390, 120, 28 }, "BACK", 12, C_PANEL2, true, ""))
        g.state = ST_PLAY;
}

static void drawMarket(void) {
    drawOverlayBg();
    Rectangle p = { 100, 50, 760, 440 };
    drawPanel(p, C_PANEL);
    DrawText("MARKET", 120, 62, 16, C_ICE);
    DrawText(TextFormat("Money: $%d    Storage: %d/%d", g.money, storageUsed(), STORAGE_CAP),
             220, 66, 12, C_AMBER);

    /* buy column */
    DrawText("BUY", 120, 92, 12, C_TEXT);
    for (int i = 0; i < BUY_N; i++) {
        Rectangle row = { 120, 112 + i * 30, 320, 26 };
        bool can = g.money >= BUY_LIST[i].cost &&
                   storageUsed() + BUY_LIST[i].n <= STORAGE_CAP;
        DrawRectangleRounded(row, 0.16f, 6, can ? C_PANEL2 : (Color){ 26, 30, 42, 255 });
        DrawRectangleRoundedLinesEx(row, 0.16f, 6, 1.0f, can ? C_EDGE : (Color){ 36, 44, 62, 255 });
        DrawText(BUY_LIST[i].name, (int)row.x + 10, (int)row.y + 6, 11,
                 can ? C_TEXT : C_DIM);
        char price[16];
        snprintf(price, sizeof(price), "$%d", BUY_LIST[i].cost);
        DrawText(price, (int)row.x + row.width - 40, (int)row.y + 6, 11,
                 can ? C_AMBER : C_DIM);
        Vector2 m = GetMousePosition();
        if (can && CheckCollisionPointRec(m, row)) {
            DrawRectangleRoundedLinesEx(row, 0.16f, 6, 1.6f, C_ICE);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) doBuy(i);
        }
    }

    /* sell column */
    DrawText("SELL", 470, 92, 12, C_TEXT);
    Item sellable[11] = { IT_CANNED, IT_SNACK, IT_MEAL, IT_WATER, IT_SODA, IT_COFFEE,
                          IT_MEDKIT, IT_FUEL, IT_CLOTH, IT_AMMO, IT_SCRAP };
    int sy = 112;
    for (int i = 0; i < 11; i++) {
        int cnt = 0;
        switch (sellable[i]) {
            case IT_CANNED: cnt = g.inv.food[0]; break;
            case IT_SNACK: cnt = g.inv.food[1]; break;
            case IT_MEAL: cnt = g.inv.food[2]; break;
            case IT_WATER: cnt = g.inv.drink[0]; break;
            case IT_SODA: cnt = g.inv.drink[1]; break;
            case IT_COFFEE: cnt = g.inv.drink[2]; break;
            case IT_MEDKIT: cnt = g.inv.medkit; break;
            case IT_FUEL: cnt = g.inv.fuel; break;
            case IT_CLOTH: cnt = g.inv.cloth; break;
            case IT_AMMO: cnt = g.inv.ammo; break;
            case IT_SCRAP: cnt = g.inv.scrap; break;
            default: break;
        }
        if (cnt <= 0) continue;
        Rectangle row = { 470, sy, 370, 26 };
        DrawRectangleRounded(row, 0.16f, 6, C_PANEL2);
        DrawRectangleRoundedLinesEx(row, 0.16f, 6, 1.0f, C_EDGE);
        char label[48];
        snprintf(label, sizeof(label), "%s x%d", ITEM_NAME[sellable[i]], cnt);
        DrawText(label, (int)row.x + 10, (int)row.y + 6, 11, C_TEXT);
        char price[16];
        snprintf(price, sizeof(price), "$%d", sellPrice(sellable[i]));
        DrawText(price, (int)row.x + row.width - 40, (int)row.y + 6, 11, C_AMBER);
        Vector2 m = GetMousePosition();
        if (CheckCollisionPointRec(m, row)) {
            DrawRectangleRoundedLinesEx(row, 0.16f, 6, 1.6f, C_ICE);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) doSell(sellable[i]);
        }
        sy += 30;
    }

    /* recruit */
    bool canRec = g.money >= 70 && compCount() < MAX_COMP;
    if (drawButton(33, (Rectangle){ 470, 420, 370, 34 },
                   canRec ? "RECRUIT COMPANION  $70" : "RECRUIT COMPANION  $70 (unavailable)",
                   12, C_PANEL2, canRec,
                   "Hire a survivor. They eat extra each night but slow sanity drain and help while scavenging."))
        doRecruit();
    if (drawButton(34, (Rectangle){ 120, 420, 150, 34 }, "BACK", 12, C_PANEL2, true, ""))
        g.state = ST_PLAY;
}

static void drawEvent(void) {
    drawOverlayBg();
    const Event *e = &EVENTS[g.curEvent];
    Rectangle p = { 200, 110, 560, 320 };
    drawPanel(p, C_PANEL);
    DrawText("EVENT", 220, 124, 11, C_ICE);
    DrawText(e->title, 220, 142, 17, C_TEXT);
    drawTextWrap(e->desc, (Rectangle){ 220, 172, 520, 80 }, 12, C_DIM);

    if (e->hasChoice) {
        bool a = drawButton(10, (Rectangle){ 220, 280, 520, 44 }, e->optA, 13, C_PANEL2, true, "");
        bool b = drawButton(11, (Rectangle){ 220, 336, 520, 44 }, e->optB, 13, C_PANEL2, true, "");
        if (a) { applyEventChoice(0); return; }
        if (b) { applyEventChoice(1); return; }
    } else {
        if (drawButton(12, (Rectangle){ 380, 360, 200, 40 }, "OK", 14, C_PANEL2, true, "")) {
            applyEventChoice(0);
        }
    }
}

/* ---- game over ---- */
static void drawOver(void) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 8, 10, 20, 255 });
    /* falling snow on the over screen too */
    float t = (float)GetTime();
    for (int i = 0; i < 40; i++) {
        float fx = fmodf(i * 151.0f + t * (12.0f + (i % 5) * 5.0f), SCREEN_W);
        float fy = fmodf(i * 97.0f + t * (20.0f + (i % 7) * 8.0f), SCREEN_H);
        DrawCircle((int)fx, (int)fy, 1.0f + (i % 3), ColorAlpha(WHITE, 0.3f));
    }
    const char *title = "YOU DID NOT SURVIVE";
    const char *reason;
    switch (g.overReason) {
        case 1: reason = "Your body gave out. The cold claimed you."; break;
        case 2: reason = "Your mind broke. You walked into the storm."; break;
        default: reason = "The wastes took you."; break;
    }
    int tw = MeasureText(title, 30);
    DrawText(title, (SCREEN_W - tw) / 2, 140, 30, C_RED);
    int rw = MeasureText(reason, 14);
    DrawText(reason, (SCREEN_W - rw) / 2, 190, 14, C_DIM);

    char stats[64];
    if (g.prologue || g.day == 0) {
        snprintf(stats, sizeof(stats), "You died during the prologue.");
    } else {
        snprintf(stats, sizeof(stats), "Days survived: %d    Best: %d", g.day, bestDay);
    }
    int sw = MeasureText(stats, 16);
    DrawText(stats, (SCREEN_W - sw) / 2, 240, 16, C_TEXT);

    char money[48];
    snprintf(money, sizeof(money), "Money left: $%d    Storage: %d/%d",
             g.money, storageUsed(), STORAGE_CAP);
    int mw = MeasureText(money, 12);
    DrawText(money, (SCREEN_W - mw) / 2, 270, 12, C_AMBER);

    if (drawButton(2, (Rectangle){ (SCREEN_W - 220) / 2, 330, 220, 48 },
                   "TRY AGAIN", 16, (Color){ 30, 60, 90, 255 }, true, ""))
        startGame();
}

/* ---- menu ---- */
static void drawMenu(void) {
    /* night sky gradient */
    for (int i = 0; i < 24; i++) {
        Color c = ColorLerp((Color){ 8, 12, 26, 255 }, (Color){ 26, 38, 62, 255 },
                            (float)i / 23.0f);
        DrawRectangle(0, i * SCREEN_H / 24, SCREEN_W, SCREEN_H / 24 + 1, c);
    }
    float t = (float)GetTime();
    for (int i = 0; i < 60; i++) {
        float fx = fmodf(i * 137.0f + t * (10.0f + (i % 5) * 4.0f), SCREEN_W);
        float fy = fmodf(i * 89.0f + t * (18.0f + (i % 7) * 6.0f), SCREEN_H);
        DrawCircle((int)fx, (int)fy, 1.0f + (i % 3), ColorAlpha(WHITE, 0.35f));
    }
    /* skyline */
    for (int i = 0; i < 12; i++) {
        float bx = i * 80.0f;
        float bh = 80 + ((i * 47) % 100);
        DrawRectangle((int)bx, (int)(SCREEN_H - bh), 70, (int)bh,
                      (Color){ 16, 24, 42, 255 });
    }
    DrawRectangle(0, SCREEN_H - 30, SCREEN_W, 30, (Color){ 120, 140, 175, 255 });

    const char *title = "DOOMSDAY: EXTREME COLD";
    int tw = MeasureText(title, 36);
    DrawText(title, (SCREEN_W - tw) / 2, 110, 36, C_ICE);
    const char *sub = "The coldest winter in history is coming. Stockpile. Endure.";
    int sw = MeasureText(sub, 14);
    DrawText(sub, (SCREEN_W - sw) / 2, 160, 14, C_DIM);

    const char *howto =
        "Scavenge 5 locations for food, water, medicine and materials.\n"
        "Every action costs action points and hours. Night drains food, water and warmth.\n"
        "Extreme cold arrives 72 hours after Day 1 begins - then nights turn lethal.\n"
        "Spend money at the market, recruit companions, craft blankets and shelters.\n"
        "Keep health, sanity and body temperature above zero. How many days can you last?";
    int hy = 210;
    for (int i = 0; i < 5; i++) {
        const char *line = howto;
        for (int j = 0; j < i; j++) line = strchr(line, '\n') ? strchr(line, '\n') + 1 : line;
        int lw2 = MeasureText(line, 12);
        DrawText(line, (SCREEN_W - lw2) / 2, hy + i * 22, 12, C_TEXT);
    }

    float pulse = 0.5f + 0.5f * sinf(t * 3.0f);
    Color bc = ColorLerp((Color){ 30, 70, 110, 255 }, (Color){ 45, 100, 150, 255 }, pulse);
    if (drawButton(1, (Rectangle){ (SCREEN_W - 240) / 2, 380, 240, 52 },
                   "START SURVIVAL", 18, bc, true, ""))
        startGame();
    if (bestDay > 0) {
        char best[48];
        snprintf(best, sizeof(best), "Best run: %d days", bestDay);
        int bw = MeasureText(best, 12);
        DrawText(best, (SCREEN_W - bw) / 2, 450, 12, C_DIM);
    }
}

/* ---- main ---- */
int main(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(SCREEN_W, SCREEN_H, "Doomsday: Extreme Cold");
    SetTargetFPS(60);
    srand((unsigned)time(NULL));
    g.state = ST_MENU;

    while (!WindowShouldClose()) {
        /* escape closes overlays */
        if (IsKeyPressed(KEY_ESCAPE)) {
            if (g.state == ST_SEARCH || g.state == ST_EAT || g.state == ST_DRINK ||
                g.state == ST_CRAFT || g.state == ST_GEAR || g.state == ST_MARKET) {
                g.state = ST_PLAY;
            }
        }

        BeginDrawing();
        ClearBackground(C_BG1);
        g_tipShow = false;

        switch (g.state) {
            case ST_MENU:
                drawMenu();
                break;
            case ST_PLAY:
                drawPlay();
                break;
            case ST_SEARCH:
                drawPlayBase();
                drawSearchOverlay();
                break;
            case ST_EAT:
            case ST_DRINK:
                drawPlayBase();
                drawEatDrink();
                break;
            case ST_CRAFT:
                drawPlayBase();
                drawCraft();
                break;
            case ST_GEAR:
                drawPlayBase();
                drawGear();
                break;
            case ST_MARKET:
                drawPlayBase();
                drawMarket();
                break;
            case ST_EVENT:
                drawPlayBase();
                drawEvent();
                break;
            case ST_OVER:
                drawOver();
                break;
            default:
                break;
        }
        drawTooltip();
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
