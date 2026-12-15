# Doomsday Survival

A post-apocalyptic survival game written in C with raylib.

Scavenge supplies, craft gear, and endure the wasteland. How many days can you last?

## Features

- **Turn-based survival**: 3 action points per day, day/night cycle
- **Location-based scavenging**: choose where to search — Supermarket, Gas Station, Abandoned Community, Ruined Clinic, or Warehouse. Each location has its own loot table and risk level.
- **Survival stats**: Health, Sanity, Body Temperature, Fullness, Hydration
- **Multiple food & drink types**: canned food, snacks, hot meals; clean water, soda, coffee
- **Warmth gear**: clothes, blankets, and shelters reduce night cold — view them in the GEAR panel
- **Crafting**: clothes, ammo, blankets, medkits, cooked meals, coffee, and shelters
- **Random events**: 16 events with choices — raiders, blizzards, supply caches, survivors...
- **Hover tooltips**: every button shows its stat effects before you click
- **Weather system**: clear, cloudy, rain, snow, storms affect temperature
- **Score**: days survived, with best-run tracking

## Build

Requires raylib 5.5 built from source (headers + `libraylib.a` in `~/raylib-5.5/src`).

```sh
make
./survival
```

Binary is ~1.4 MB (limit: 5 MB).

## Controls

Mouse only. Click action buttons; hover for stat previews.
