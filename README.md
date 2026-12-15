# Doomsday Survival

A post-apocalyptic turn-based survival game written in C with [raylib](https://www.raylib.com/).

The world ended a year ago. Scavenge supplies, ration food and water, keep your
body warm, and hold on to your sanity. Every choice matters. Survive as many
days as you can.

## Features

- **Survival stats** — health, sanity, body temperature, fullness and hydration,
  all tracked with live bars.
- **Stockpile supplies** — food, water, medkits, fuel, clothes, ammo and scrap.
  Search the ruins to find more; craft clothes and ammo from scrap.
- **Random events** — 16 encounters (raiders, blizzards, supply caches, lost
  survivors, feral dogs...), many with a meaningful choice between two options.
- **Day/night cycle** — spend 3 action points per day, then end the day and
  endure the cold, hunger and thirst of the night.
- **Weather system** — clear, cloudy, rain, snow and storm, each affecting your
  body temperature.
- **Game over & restart** — die from injury or lose yourself to madness; your
  best run is tracked.

## Build

Requires a local raylib build (headers + `libraylib.a`) at `~/raylib-5.5`.

```sh
make        # builds ./survival
./survival  # run it
```

If you build raylib from source:

```sh
cd ~/raylib-5.5/src && make PLATFORM=PLATFORM_DESKTOP
```

## How to play

- **SEARCH** — scavenge the ruins for random supplies (may trigger events).
- **EAT / DRINK** — restore fullness and hydration.
- **REST** — recover sanity and a little health.
- **MAKE FIRE** — burn fuel for warmth; a fire softens the night cold.
- **HEAL** — use a medkit to restore health.
- **CRAFT** — turn scrap into warm clothes or bullets.
- **END DAY** — advance to the next morning; the night drains your stats.

Keep your health and sanity above zero. When either hits zero, the run ends.
