# Doomsday: Extreme Cold

A post-apocalyptic cold-survival game written in C with raylib.

The coldest winter in history is coming. Stockpile supplies, keep your group
alive, and see how many days you can endure before the extreme cold arrives.

## Features

- **Extreme-cold countdown**: a global timer counts down to the arrival of the
  lethal cold. Once it hits, nights become deadly.
- **Hour-based time**: every action costs action points *and* hours. Search a
  location, rest, or craft — the clock keeps moving, and night always comes.
- **Prologue scavenging phase**: start with extra action points to stockpile
  before Day 1 begins.
- **Location-based scavenging**: choose where to search — Supermarket,
  Pharmacy, Gas Station, Warehouse, or Apartment Block. Each has its own loot
  table, risk level, and time cost.
- **Survival stats**: Health, Sanity, Body Temperature, Fullness, Hydration.
- **Money & storage**: scavenge cash, trade at the market, and manage a
  limited storage capacity.
- **Companion system**: recruit survivors. They eat extra each night but slow
  sanity drain and help while scavenging. Keep their affinity up or they steal
  and leave.
- **Multiple food & drink types**: canned food, snacks, hot meals; water,
  soda, coffee.
- **Warmth gear & crafting**: clothes, blankets, shelters, thermal packs, and
  ammo — view owned gear in the GEAR panel.
- **Random events**: 16 choice-driven events — raiders, stranded families,
  supply caches, avalanches...
- **Weather system**: clear, cloudy, rain, snow, storms affect temperature.
- **Hover tooltips**: every button shows its stat effects before you click.
- **Score**: days survived, with best-run tracking.

## Build

Requires raylib 5.5 built from source (headers + `libraylib.a` in `~/raylib-5.5/src`).

```sh
make
./survival
```

Binary is ~1 MB (limit: 5 MB).

## Controls

Mouse only. Click action buttons; hover for stat previews. Press `Esc` to
close an overlay.
