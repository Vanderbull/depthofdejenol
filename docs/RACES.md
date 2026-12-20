# Bloodlines of Dejenol — a unified race design

This document rediscovers the races that are scattered across the codebase and
wiki into a single, coherent design. The current sources disagree:

| Source | Races | Data |
|---|---|---|
| `data/races.json` | 6 (Human, Dwarf, Elf, Gnome, Hobbit, Half-Orc) | stat *tiers* (Average/Above/Below) |
| `gamedata.json` | 2 (Elf, Human) | `maxAge`, `start/min/max`, alignment, `guildEligibility` |
| `docs/FEATURES.md` + wiki `race-comparison-data.md` | 9 playable | lifespan, size, trait, alignments, lower bounds |
| `docs/playtest/races.csv` | 6 (same as `races.json`) | stat tiers |

The nine playable races (Human, Elf, Giant, Gnome, Dwarf, Ogre, Morloch, Osiri,
Troll) are the design basis. The six original races (`Hobbit`, `Half-Orc` in
`races.json`/`races.csv`) are treated as historical/legacy and noted per-race
below; they are not playable in the current build.

## The schema — every race is a Bloodline with 8 facets

1. **Lineage** — origin and identity (narrative).
2. **Vitality** — lifespan tier + `maxAge` (Short/Normal/Long).
3. **Build** — size (Small/Normal/Big/Very Big) + toughness (hard to hit /
   hard to kill).
4. **Nature** — one signature mechanical trait (the race's identity).
5. **Predisposition** — stat `start / min / max` per attribute.
   *`min`* = the wiki's racial lower bound (sourced). *`start`*/*`max`* are
   design proposals unless noted (Elf/Human have real values in `gamedata.json`).
6. **Affinity** — guild eligibility as a **matrix** (affinity/blocked), replacing
   the old hard "cannot be Warrior/Wizard" bans with a softer, readable rule.
7. **Resistances** — elemental/status resistances (or a stated penalty).
8. **Alignment** — allowed Good/Neutral/Evil.

Design rule: **one clear mechanical identity per race**, so a player can read the
race and know what it *does*, not just how it looks.

## The nine Bloodlines

> Legend: `min` values are sourced from the wiki lower-bound table (STR/INT/WIS/
> CON/CHA/DEX). `start`/`max` are design proposals except Elf & Human, which
> use `gamedata.json` (`start/min/max`). Affinity entries: `●` affinity,
> `○` restricted, `—` blocked.

| Race | Lineage | Vitality | Build | Nature (signature) | Predisposition (STR/INT/WIS/CON/CHA/DEX) | Affinity | Resistances | Alignment |
|---|---|---|---|---|---|---|---|---|
| **Human** | the common folk | Normal (maxAge 80) | Normal, balanced | **Quick Learners** — fastest skill/level gains | 10 / 10 / 10 / 10 / 10 / 10 (min 3/3/3/3/3/3, max 18) — from `gamedata.json` | ● all guilds | none natural | G/N/E |
| **Elf** | the old forest folk | Long (maxAge 500) | Small, low CON | **Spell Affinity** — excellent casters; resists Magic/Mind | 8 / 12 / 12 / 8 / 8 / 12 (min 3/7/7/3/3/3, max 18/20/20/18/18/18) — start from `gamedata.json` | ● Mage/Sorcerer/Wizard/Healer; ○ Warrior | Magic, Mind | G/N/E |
| **Giant** | the highland titans | Long (225) | Very Big; hard to kill, hard to hit | **Titan's Frame** — very high STR/CON; hard to hit *and* kill | 12 / 8 / 8 / 12 / 6 / 8 (min 12/4/3/9/2/3) | ● Warrior/Paladin; — Neutral/Evil | high toughness (HP) | Good only |
| **Gnome** | the underground tinkers | Long (300) | Normal | **Tinker's Mind** — high INT/CHA; artisan/lucky | 8 / 14 / 12 / 8 / 14 / 12 (min 4/7/5/3/9/6) | ● Scavenger/Thief/Ninja/artisan; — Warrior/Wizard | none specific | G/N/E |
| **Dwarf** | the deep-delvers | Medium (275) | Small; hard to hit | **Stonehide** — poison resistance; hard to hit | 12 / 8 / 14 / 12 / 6 / 10 (min 3/3/7/3/3/5) | ● all guilds (warrior/artisan) | Poison | G/N/E |
| **Ogre** | the brute clans | Medium (265) | Big; hard to kill | **Brute Force** — very high STR/CON; hard to kill | 14 / 8 / 8 / 14 / 8 / 10 (min 9/3/3/9/3/5) | ● Warrior/Paladin; — Neutral/Evil | high toughness (HP) | Good only |
| **Morloch** | the shadow folk | Medium | Normal | **Shadow** — low natural resistances (a penalty) | 10 / 8 / 12 / 8 / 4 / 10 (min 6/3/5/3/2/5) | ● versatile (any) | low resistances (penalty) | G/N/E |
| **Osiri** | the spectral/undead folk | Medium | Normal | **Vitality Resistance** — ~90% natural resistances across the board | 10 / 8 / 8 / 12 / 8 / 14 (min 5/3/3/7/3/10) | ● versatile (any) | high (~90% across the board) | G/N/E |
| **Troll** | the brute trolls | Medium | Normal | **Regrow** — regeneration; brute/artisan | 12 / 8 / 8 / 12 / 8 / 12 (min 6/3/3/6/3/6) | ● brute/artisan roles; — Warrior/Wizard | regeneration | G/N only (not Evil) |

### Legacy / original races (not playable in the current build)
- **Hobbit** (`races.json`/`races.csv`): small, charming, sneaky, escapes danger;
  Below STR/INT, Above DEX/CHA. Retained as lore; if reintroduced it maps to a
  "Sneak/Evade" Bloodline (Small build, high DEX/CHA, low STR/INT).
- **Half-Orc** (`races.json`/`races.csv`): strong but unintelligent; Above STR/
  CON, Below INT/WIS/CHA. Maps to a "Brute" Bloodline (Big build, high STR/CON,
  low INT/WIS/CHA) — close to Ogre but distinct (less CON, more DEX).

## What this redesign changes vs. the current code

- **Guild bans → affinities.** Gnome/Troll "cannot be Warrior/Wizard" and
  Giant/Ogre "not Neutral/Evil" become explicit `Affinity` entries (blocked vs
  restricted) so the character sheet and UI can show *why* and *how much*, not
  just a hard block.
- **One source of truth.** The 8-facet schema replaces the scatter of tiers
  (`races.json`/`races.csv`), `start/min/max` (`gamedata.json`), and prose
  (`FEATURES.md`/wiki) with a single documented per-race record.
- **Mechanical identity.** Each race leads with one signature trait (Quick
  Learners, Spell Affinity, Titan's Frame, Tinker's Mind, Stonehide, Brute Force,
  Shadow, Vitality Resistance, Regrow) so the race reads as a *choice*, not a
  stat spread.

## Open questions / to confirm before coding

- Are the proposed `start`/`max` values acceptable, or should they be derived
  from a formula (e.g. `start = min + f(race)`, `max` capped by race cap)?
- Should the 6 legacy races (Hobbit/Half-Orc) be reintroduced as playable
  Bloodlines, or stay lore-only?
- Does the wiki (`race-comparison-data.md`) need a matching update, or is this
  repo `docs/` the canonical home?

*Status: design proposal (documented). Not yet implemented in code.*