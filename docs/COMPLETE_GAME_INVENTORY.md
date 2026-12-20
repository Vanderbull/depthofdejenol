# Complete Game Content & Feature Inventory (depthofdejenol)

**Purpose:** the exhaustive pool of what the finished game contains — every sound, music
track, entity, algorithm, the minimap, and the views — so the version roadmaps can
**pick tasks out of this plan**. This is an inventory, not a to-do list; each section is
a pool of candidate work. The per-version `ROADMAP_vX.Y.Z.md` files select a slice of
it (see §7). Grounded in `src/`, `data/`, `resources/`; original-Mordor bulk data is
mapped by source file (decoding noted where binary).

Counts are as surveyed on the working tree. "(unverified)" marks anything not directly
read; everything else was read from the repo.

---

## 1. Audio (all under `resources/audio/ogg/*.ogg`; 86 files total; no legacy wav —
`resources/waves/` is empty, and `SoundEffects` falls back to ogg)

Music is played by filename (`audioManager::playMusic(QString)` — there is no music
enum; the track name *is* the key). SFX go through `SoundEffects::Type` → a name
category → a file.

### 1.1 Music tracks (15 — the large files, ~1.2–4.1 MB)
| Track (file) | Bytes | Notes |
|---|---|---|
| `themesc.ogg` | 4,117,117 | theme |
| `main.ogg` | 2,429,587 | main |
| `mainsc.ogg` | 2,512,782 | main (sc) |
| `gen3.ogg` | 2,025,005 | gen3 |
| `gen3sc.ogg` | 1,989,967 | gen3 (sc) |
| `gen2.ogg` | 1,514,793 | gen2 |
| `gen2sc.ogg` | 1,515,022 | gen2 (sc) |
| `gen3general.ogg` | 1,430,156 | gen3 general |
| `city.ogg` | 1,378,593 | city |
| `citysc.ogg` | 1,397,881 | city (sc) |
| `intro.ogg` | 1,359,242 | intro |
| `introsc.ogg` | 1,349,162 | intro (sc) |
| `generalsc.ogg` | 1,352,505 | general (sc) |
| `dungeonsc.ogg` | 1,291,837 | dungeon (sc) |
| `dungeon.ogg` | 1,241,287 | dungeon |

(`sc` = likely a variant/sequel cut; exact intent unverified.)

### 1.2 SFX event types (15 — `SoundEffects::Type`) → name category → file
`SoundEffects.cpp` maps each type to one of three **name categories**, which resolve to
`resources/audio/ogg/<name>.ogg`:

| Type | → name | | Type | → name |
|---|---|---|---|---|
| Hit | `gen2sc` | | Trap | `gen3sc` |
| Miss | `gen3sc` | | DoorOpen | `gen2sc` |
| CriticalHit | `gen2sc` | | SecretDoor | `gen3general` |
| SpellCast | `gen3general` | | Stairs | `gen2sc` |
| Death | `gen3sc` | | Rest | `gen3general` |
| Victory | `gen2sc` | | Gold | `gen2sc` |
| LevelUp | `gen3general` | | Click | `gen3sc` |
| Error | `gen3sc` | | | |

So the 15 events collapse to 3 category sounds (`gen2sc`, `gen3sc`, `gen3general` —
which are themselves large files, so they double as generic beds/tails). Note: the
finer per-event SFX bank below is played by **name** (`play(name)` / `availableSounds()`),
not via the `Type` enum.

### 1.3 SFX bank (71 short named `.ogg`, ~4–25 KB — each is an event/action sound)
`HIT, MESSAGE, BUG, SWING, HELP, SLICE, WARRIOR, CHIT, BIRDDIE, SHOCK, BSTAB, OUCH,
BYE, DEMON, POISON, HELLO, BUGDIE, DI-HUMAN, BIRD, BLACKOUT, SNAKE, MAGE, GOBLIN,
BETTER, WATER, KILL, EXTING, FOUND, WATERD, DROWN, PARAL, SPIT, RIP, STEAL, OPEN,
MYTHIC, YEECH, FEAR, FALL, DOG, FIRE, DRAGON, LYCAN, UNDEAD, DIE, DISEASE, DI-UNDEA,
GIANT, COLD, PLANTATT, DRAIN, WADE, DEVIL, TELEPORT, SLIMETR, DSTSLAM, MAGIC2,
MAKELEV, ASMO, MAGIC, DI-ANIM, EXPLOS, SLIME, DI-DEMON, WITHER, MOAN, STONE, WATER1,
FOG, RAISE, SCURRY`

(These map to the original Mordor one-word vocal/action cues; which are actually wired
wherever `play(name)` is called is unverified — the `Type` enum only uses the 3
categories above.)

---

## 2. Entities (data-driven)

### 2.1 Structured data (`data/*.json`) — enumerable now
| File | Contents | Count |
|---|---|---|
| `gamedata.json` | Races (Elf, Human), Guilds (Nomad, Paladin, Warrior, Villain, Mage, Ninja), GuildMasters (Goch, Tuadar, Ge'nal, Shadowblade) | 2 / 6 / 4 |
| `data/bestiary.json` | monsters by category | **401** monsters, **18** categories |
| `data/guilds.json` | guilds (+description + `skills_taught`) | **9** |
| `data/races.json` | races | **9** (Human, Elf, Giant, Gnome, Dwarf, Ogre, Morloch, Osiri, Troll) |
| `data/levels.json` | levels + XP formula `xpForLevel(n)=round(30*n^1.2)` | **20** |
| `data/spells.json` | spells by school (18 keys) | **18** schools |
| `data/journal.json` | sample log entry (format example, not seed data) | 1 (sample) |
| `data/monster_research_data.json` | *(unverified — did not parse; not valid JSON as found)* | — |

`bestiary.json` categories (18): Animals, Demons, Devils, Dragons, Elementals, Giants,
Humanoids, Indigini, Insects, Lycanthropes, Mages, Mythicals, Reptiles, Slimes, Thieves,
Undead, Warriors, Water-Dwellers.

### 2.2 Original Mordor data (`data/`) — the bulk; decoded via `decode.sh` / `game_data_loader`
17 `.cs`, 15 `.MDR`, 1 `.lua`, 4 `.csv`, 1 `.hex`/`.HEX`, 1 `.bin`, 1 `.js`, 3 `.txt`,
plus `characters/`, `saves/`, `game_data_loader/`, `scripts/`, `events-json/`.
The `.cs`/`.MDR` pair maps 1:1 by number to domains (filenames grounded):

| File | Domain (entities) |
|---|---|
| `DATA01Game.cs` / `MDATA1.MDR` (+`StaticValues.cs`) | game constants / static values |
| `DATA02Spells.cs` / `MDATA2.MDR` | spells (full list beyond the 18 schools in `spells.json`) |
| `DATA03Items.cs` / `MDATA3.MDR` (+`MDATA3.csv`) | items / inventory |
| `DATA04Characters.cs` / `MDATA4.MDR` | character templates / NPCs |
| `DATA05Monsters.cs` / `MDATA5.MDR` (+`MonsterData.lua`, `bestiary.json`) | monsters (401 in JSON; full list here) |
| `DATA06GeneralStore.cs` / `MDATA6.MDR` | general store / shop stock |
| `DATA07Guildmasters.cs` / `MDATA7.MDR` | guild masters (4 in `gamedata.json`) |
| `DATA08Automap.cs` / `MDATA8.MDR` | automap / level data |
| `DATA09GuildLogs.cs` / `MDATA9.MDR` | guild logs |
| `DATA10DungeonState.cs` / `MDATA10.MDR` | dungeon state |
| `DATA11DungeonMap.cs` / `MDATA11.MDR` (+`MDATA11.HEX`/`.bin`/`.csv`, `decode.sh`, `MDATA11_Analysis.txt`, `MDATA11_Header_Control.csv`, `MDATA11_Lairs_Teleporters.csv`, `MDATA11_Room_Data.csv`, `MDATA11.txt`) | dungeon maps / rooms / lairs / teleporters (decoded by `decode.sh` via hex→bin + little-endian reader) |
| `DATA12PartyGroups.cs` / `MDATA12.MDR` | party / groups |
| `DATA13Library.cs` / `MDATA13.MDR` | library |
| `DATA14HallOfRecords.cs` / `MDATA14.MDR` | hall of records (high scores) |
| `DATA15Confinement.cs` / `MDATA15.MDR` | confinement |

Other support: `IMordorDataFile.cs` (data-file interface), `MonsterData.lua`, and the
`game_data_loader`/`scripts`/`events-json` extractors. **Honest scope note:** the JSON
above is the structured subset; the full per-row entity lists (every item, character,
NPC, monster, map tile) live in the binary `.MDR`/`.cs` and are recovered by running
`decode.sh` / `game_data_loader`. Enumerating every MDR row end-to-end is itself a task
(not done here).

---

## 3. Algorithms (by domain; source files grounded in survey + `CODE_DOCS`/`modules/*`)

- **Combat:** `TurnEngine` (turn order/initiative) · `CombatActions` (action resolution
  + skill checks) · `MonsterAI` (decision-making) · `EncounterBuilder` (encounter/spawn
  generation) · `VictoryReward` (XP/loot, `round(30*n^1.2)`) · `CombatDeathHandler`
  (death/respawn/resurrection).
- **Dungeon:** `DungeonFloorGenerator` (seeded proc-gen rooms/corridors + connectivity
  BFS) · `DungeonLevelState` · `DoorAndSearch` (`checkSkill`, `tryPickLock`,
  `searchForSecretDoors/Traps`, disarm) · `DungeonDialog` (room interaction) ·
  minimap reveal logic.
- **Progression/leveling:** `levels.json` formula · `LevelTable` · `AgingRules` ·
  `GoldSinks` · `ItemProgression` · `Character`/`Party` growth.
- **Items/spells:** `ItemDatabase`/`ItemProgression` · `SpellMechanics`/`SpellBook`
  (schools, slots) · `SpellCastingDialog`.
- **Quests:** `QuestChain`/`QuestChainDriver`/board · skill-based rewards.
- **Guilds:** `GuildsDialog` (ranks/quests/benefits — 6.2f) · guildmasters data.
- **Endgame:** `BossEncounter` (boss spawns/telegraph) · `Endgame` (NG+/Abyss) ·
  `AbyssThemes` · `DeathRecovery` · `AchievementSystem`.
- **Support/infra:** `gameStateManager` (save/load, autosave, event wiring) ·
  `EventManager` (tick/events) · `ResourceManifest`/`game_resources` (data loading) ·
  `ReleaseInfo` (version/update) · `PartyManager` · `audioManager`/`SoundEffects`
  (playback/mixing) · `ResolutionScaler` · `NetworkManager` (TCP/IPC; Lua RCE fixed).

---

## 4. Minimap

- `src/dungeon_dialog/DungeonMinimap.{h,cpp}` — the dungeon minimap: explored/fog,
  revealed secret doors (after `Detection`), stairs/exit marking, room shapes.
- `src/dungeon_dialog/MiniMapDialog.h` — minimap dialog/overlay.
- 6.2e target: fog/unexplored hiding, secret-door reveal post-Detection, stairs/exit
  clarity, automap integration.

## 5. Views / 3D

- **2D only.** The game renders the dungeon/minimap with Qt6 `QGraphicsView`/`Scene`/
  `Item` + `QPainter`; **there is no OpenGL/3D/3D view anywhere** (verified: no
  `opengl`/`QGLWidget`/`vertex` hits in `src/`). The "views" are the 2D dungeon view
  and the minimap. A true 3D view would be new scope (and the Bevy track is also 2D).

---

## 6. Coverage summary (what "every" means here)

- **Audio:** 15 music + 15 SFX event types (3 category files) + 71 named SFX bank —
  all enumerated above. ✅
- **Entities:** JSON subset fully enumerated (401 monsters/18 cats, 18 spell schools,
  20 levels, 6 races, 9+6 guilds, 4 masters, 2 gamedata races). Original `.MDR`/`.cs`
  bulk mapped by domain (§2.2) but **not** row-enumerated (needs `decode.sh`/
  `game_data_loader`) — that extraction is a task.
- **Algorithms:** enumerated by domain (§3). ✅
- **Minimap:** described (§4). ✅
- **3D:** none (2D) (§5). ✅

## 7. How the roadmap uses this

Each version's `ROADMAP_vX.Y.Z.md` picks a slice of the pools above and writes it as
Goal/Contents/Verify, pillar-tagged (see `FINISHED_GAME_PLAN.md`). Example task-extractions:
- *Audio:* add missing music/SFX, wire remaining `Type`s/sounds, replace `gen*sc` beds.
- *Entities:* fill `DATA0x`/`MDATAx` (items/characters/NPCs/store), finish MDR row
  extraction, balance bestiary/levels/spells.
- *Algorithms:* implement/refactor a named system (e.g. `DungeonFloorGenerator`
  connectivity, `DoorAndSearch` skill checks, `EncounterBuilder` depth scaling).
- *Minimap:* 6.2e fog/secret-door/stairs work.
- *3D:* N/A (or a new-scope decision if a 3D view is ever wanted).
