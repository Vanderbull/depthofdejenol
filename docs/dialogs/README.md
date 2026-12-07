# Dialogs

Every modal/overlay dialog in the game, documented at the same depth as `GUILDS_DIALOG.md`.
Each entry states purpose, the live state it owns, where its data comes from, the exact
widget tree, a per-method responsibility table, the data flow into/out of `gameStateManager`,
signal/slot wiring, edge cases and failure modes, and integration/verification notes.

All paths are relative to the repository root. Build with `qmake6 blacklands.pro && make -j$(nproc)`.

## Index

### Combat / overlay
| Dialog | File | Lines | Notes |
|---|---|---|---|
| ArenaDialog | `src/arena_dialog/ArenaDialog.cpp` | 685 | 10-wave arena, real `TurnEngine`/`CombatActions`/`MonsterAI` |
| HelpLessonDialog | `src/helplesson/helplesson.cpp` | 828 | embedded HTML manual, anchor + toolbar navigation |

### Town / location
| Dialog | File | Lines | Notes |
|---|---|---|---|
| NPCDialog | `src/npc_dialog/NPCDialog.cpp` | 240 | static NPC roster (10), talk + hints |
| TavernDialog | `src/tavern_dialog/TavernDialog.cpp` | 210 | rest / cure / advance time via `GoldSinks` |
| TempleDialog | `src/temple_dialog/TempleDialog.cpp` | 194 | heal / cure / resurrect via `DeathRecovery` |
| SeerDialog | `src/seer_dialog/SeerDialog.cpp` | 251 | priced visions, RNG outcomes, item search |
| MorgueDialog | `src/morgue_dialog/MorgueDialog.cpp` | 201 | rescue / grab / raise via save files |
| ConfinementAndHoldingDialog | `src/confinement_dialog/ConfinementDialog.cpp` | 315 | bind / identify / buy companions |
| HallOfRecordsDialog | `src/hall_of_records/hallofrecordsdialog.cpp` | 186 | guild leaders + ranked endgame records |

### Character / party
| Dialog | File | Lines | Notes |
|---|---|---|---|
| CreateCharacterDialog | `src/create_character/createcharacterdialog.cpp` | 413 | race/stat/guild allocation, JSON save |
| CharacterSheetDialog | `src/character_dialog/CharacterSheetDialog.cpp` | 474 | read-only sheet + stat/skill spend |
| AssemblePartyDialog | `src/assemble_party_dialog/AssemblePartyDialog.cpp` | 260 | two-column party builder, autosave |
| LoadPartyDialog | `src/load_party_dialog/LoadPartyDialog.cpp` | 158 | picks a `data/saves/*.json` |
| PartyInfoDialog | `src/partyinfo_dialog/partyinfodialog.cpp` | 120 | 4-slot party status panel |
| TradeDialog | `src/bank_dialog/TradeDialog.cpp` | 155 | in-memory inventory↔bank transfer |

### Economy
| Dialog | File | Lines | Notes |
|---|---|---|---|
| GeneralStore | `src/general_store/GeneralStore.cpp` | 729 | buy/sell/identify/uncurse/combine |
| BankDialog | `src/bank_dialog/BankDialog.cpp` | 461 | gold deposit/withdraw + item vault |

### Knowledge / quests
| Dialog | File | Lines | Notes |
|---|---|---|---|
| LibraryDialog | `src/library_dialog/library_dialog.cpp` | 383 | CSV-driven knowledge base |
| BestiaryDialog | `src/library_dialog/BestiaryDialog.cpp` | 417 | encounter-gated monster records |
| QuestBoardDialog | `src/quest_board/QuestBoardDialog.cpp` | 326 | static board + kill/fetch tracking |
| QuestChainDialog | `src/quest_chain_dialog/QuestChainDialog.cpp` | 171 | main-quest step/progress |
| JournalDialog | `src/journal_dialog/JournalDialog.cpp` | 227 | persistent JSON journal |
| SkillBookDialog | `src/skill_book_dialog/SkillBookDialog.cpp` | 78 | read-only skill table |

### Management / system
| Dialog | File | Lines | Notes |
|---|---|---|---|
| InventoryDialog | `src/inventory_dialog/inventorydialog.cpp` | 309 | equip/unequip/use/drop/info/identify |
| AutomapDialog | `src/automap/automap_dialog.cpp` | 262 | painted minimap + keyboard scrub |
| OptionsDialog | `src/options_dialog/optionsdialog.cpp` | 381 | settings, fonts, audio, backup/restore |
| VictoryDialog | `src/victory_dialog/VictoryDialog.cpp` | 75 | frameless fade-in victory screen |
| AboutDialog | `src/about_dialog/AboutDialog.cpp` | 53 | credits + OK |
| CharacterDialog | `src/character_dialog/CharacterDialog.h` | 29 | legacy stub, superseded by CharacterSheetDialog |

## Conventions used in every entry
- **Single source of truth:** gameplay state lives in `gameStateManager` (GSM). Dialogs only render GSM and write back through GSM mutators; they do not keep authoritative copies.
- **No mixing of CSVs at runtime** except Library/GeneralStore/Character, which load static data.
- **`HeldItem` fields used:** `name`, `identified`, `M4E97` (item id from `ItemDatabase`), `M4ED4` (charges).
- **Guild/race data:** `RaceStats`, `GameConstants::STAT_NAMES`, `GameConstants::ALIGNMENT_NAMES`.
- **Gold:** `GoldSinks` supplies all rest/cure/rescue/resurrection rates; `GSM::spendPartyGold`/`addPartyGold`/`updateCharacterGold` are the only mutators.