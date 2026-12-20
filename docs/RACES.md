# Bloodlines of Dejenol — a unified race design

This document rediscovers the races that are scattered across the codebase and
wiki into a single, coherent design. **All data sources now agree on the same nine
playable races**: Human, Elf, Giant, Gnome, Dwarf, Ogre, Morloch, Osiri, Troll.
The legacy `Hobbit` and `Half-Orc` (the old 6-race `races.json`/`races.csv`) have
been removed, and the four previously-missing races (Giant, Morloch, Osiri,
Troll) added.

Every value below is canonical from `data/MDATA1_races.csv` (min/max stats,
alignment, size, bonusPoints, maxAge, expFactor, resistances) and
`src/race_data/RaceData.cpp` (guild eligibility, start=min), mirrored into
`data/races.json`, `docs/playtest/races.csv` and `gamedata.json` (verified: same
9 rosters, matching maxAge/exp, guild blocks, alignment).

## The schema — every race is a Bloodline with 8 facets

1. **Lineage** — origin and identity (narrative).
2. **Vitality** — lifespan tier + `maxAge` + `expFactor` (Short/Normal/Long).
3. **Build** — size (Small/Normal/Big/Very Big) + toughness (hard to hit /
   hard to kill).
4. **Nature** — one signature mechanical trait (the race's identity).
5. **Predisposition** — stat `min` / `max` per attribute (`start = min`, per
   `RaceData.cpp`).
6. **Affinity** — guild eligibility as a **matrix** (blocked guilds listed),
   replacing old hard bans with an explicit, readable rule.
7. **Resistances** — elemental/status resistances (from `MDATA1_races.csv`).
8. **Alignment** — allowed Good/Neutral/Evil (all / Good only / G-E no Neutral).

Design rule: **one clear mechanical identity per race**, so a player can read the
race and know what it *does*, not just how it looks.

## The nine Bloodlines

> `min`/`max` are per STR/INT/WIS/CON/CHA/DEX. `start = min`. Affinity lists the
> guilds that are **blocked** (from `RaceData.cpp`); "all" = no guild blocked.
> Resistances are the `MDATA1_races.csv` res_ values.

| Race | Lineage | Vitality (maxAge / exp) | Build (size) | Nature (signature) | Predisposition min / max | Affinity (blocked guilds) | Resistances | Alignment |
|---|---|---|---|---|---|---|---|---|
| **Human** | the common folk | Normal 100 / 3 | Normal | **Quick Learners** — fastest skill/level gains | 4/4/4/6/5/6 / 17/18/18/17/18/18 | all (none) | none | all (G/N/E) |
| **Elf** | the old forest folk | Long 400 / 7 | Small | **Spell Affinity** — excellent casters; resists Magic/Mind | 3/7/7/3/3/3 / 15/20/20/16/18/18 | Villain | Mind, Magic | all (G/N/E) |
| **Giant** | the highland titans | Long 225 / 7 | Very Big | **Titan's Frame** — very high STR/CON; hard to hit *and* kill | 12/4/3/9/2/3 / 25/17/17/19/16/18 | Mage, Wizard, Thief | Fire, Cold, Electric, Poison, Disease, Spell | Good only |
| **Gnome** | the underground tinkers | Long 300 / 7 | Normal | **Tinker's Mind** — high INT/CHA; artisan/lucky | 4/7/5/3/9/6 / 17/19/19/17/22/18 | all (none) | Mind | all (G/N/E) |
| **Dwarf** | the deep-delvers | Medium 275 / 5 | Small | **Stonehide** — poison resistance; hard to hit | 3/3/7/3/3/5 / 18/18/19/19/17/18 | Mage, Sorcerer, Wizard | Fire, Cold, Poison, Disease, Spell | Good only |
| **Ogre** | the brute clans | Medium 265 / 6 | Big | **Brute Force** — very high STR/CON; hard to kill | 9/3/3/9/3/5 / 20/16/16/21/18/17 | all (none) | Fire, Cold, Poison, Weapon, Spell, Special | all (G/N/E) |
| **Morloch** | the shadow folk | Short 175 / 4 | Normal | **Shadow** — low natural resistances (a penalty) | 6/3/5/3/2/5 / 20/17/19/15/14/20 | all (none) | Fire, Cold, Electric, Mind, Magic, Spell, Special | G/E (no Neutral) |
| **Osiri** | the spectral/undead folk | Long 325 / 8 | Normal | **Vitality Resistance** — high natural resistances (~90%) | 5/3/3/7/3/10 / 17/18/17/19/18/22 | all (none) | Electric, Mind, Physical, Spell | Good only |
| **Troll** | the brute trolls | Medium 285 / 9 | Normal | **Regrow** — regeneration; brute/artisan | 6/3/3/6/3/6 / 20/18/18/19/17/20 | all (none) | Poison, Disease, Spell | all (G/N/E) |

### Legacy / original races (removed from the playable roster)
- **Hobbit** / **Half-Orc** — were in the old 6-race `races.json`/`races.csv`.
  Not playable in the current build and now removed from all csv/json sources.
  If reintroduced they map to a "Sneak/Evade" (Hobbit) or "Brute" (Half-Orc)
  Bloodline.

## What this redesign changes vs. the current code

- **One source of truth.** `MDATA1_races.csv` + `RaceData.cpp` (canonical) are
  mirrored into `races.json`, `races.csv` and `gamedata.json`, all with the same
  nine races and matching values (verified: maxAge/exp, guild blocks, alignment).
- **Guild bans → explicit affinity.** The code's blocked guilds (Giant: Mage/
  Wizard/Thief; Dwarf: Mage/Sorcerer/Wizard; Elf: Villain) are now listed per
  race in the Affinity facet and in `gamedata.json::guildEligibility`.
- **Mechanical identity.** Each race leads with one signature trait (Quick
  Learners, Spell Affinity, Titan's Frame, Tinker's Mind, Stonehide, Brute Force,
  Shadow, Vitality Resistance, Regrow) so the race reads as a *choice*, not a
  stat spread.

## Open questions / to confirm before coding

- Should the legacy Hobbit/Half-Orc ever be reintroduced as playable Bloodlines,
  or stay lore-only?
- Is this wiki page (mirrored by repo `docs/RACES.md`) canonical, or should the
  in-code `RaceData.cpp` remain the single runtime source of truth?

*Status: design + data sync (documented). The nine races are data-defined;
runtime code already carries all nine in `RaceData.cpp`.*