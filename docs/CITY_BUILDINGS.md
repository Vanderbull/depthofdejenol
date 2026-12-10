# City Buildings — feature spec & item traceability

The city (`src/theCity.cpp`) is a hub of 16 building/tool buttons plus hotkeys. Every
building opens a dialog; most read/write the same shared state in `gameStateManager`
(GSM): **party gold**, the **active character's inventory**, the **bank inventory**, and
**placed dungeon items**. This doc fixes what each building does, how it works, what's
still a stub, and — critically — **which systems pick up an item when you add one** (shop,
player, monster drops, dungeon treasure, quests).

## The hub (`theCity`)
- Buttons (grid): General Store, Morgue, Guilds, Dungeon, Confinement, Seer, Bank, Tavern,
  Library, Quest Board, Main Quest (Chain), Character Sheet, Bestiary, Journal, Talk to NPCs, Exit.
- Hotkeys: `I` inventory, `1` party, `F` store, `S` seer (temple/alignment gate), `R` tavern,
  `B` bestiary, `J` journal, `N` NPC, `P` quest board.
- Online/offline: tries to connect to `127.0.0.1:12345`; after 3s falls back to offline
  (lists local heroes at the city entrance). Chat panel + Send. City ambience (`city.ogg`, 0.3).
- `processLocation()` sets the title per location; entering the dungeon hides the city and
  resumes ambience on return.

---

## Building-by-building

### General Store — `src/general_store/GeneralStore.cpp` (FULL)
A single shopfront: browse a catalog, buy with **party gold**, and service the active
character's inventory. No per-character wallet — all gold is party gold.

**What you can do / how it works**
- **Buy Item** button (and double-click a shop row) → buys the **currently selected row**:
  reads its cost, `spendPartyGold(cost)`; on success `addItemToCharacter(activeIdx,
  makeHeldItem(name))`. `makeHeldItem` resolves the item via `ItemDatabase::byName` and sets
  its stack charges (`M4ED4 = def->charges`, or 1 for non-charges) — so a bought stack is a
  full stack, not a single use. Shows "Insufficient Gold" with cost vs. party gold on failure.
- **Sell Item** (double-click inventory row) → removes it, sells at `price/2` (min 5) to party gold.
- **Identify (50 GP)** → requires an unidentified item (`Unidentified`/`?`), pays
  `GoldSinks::identificationCost()`, renames via `getItemStats().trueName` (or strips prefixes),
  sets identified, journals ("Exploration").
- **Uncurse (100 GP)** → requires a cursed item, pays `GoldSinks::uncurseCost()`, renames via
  `uncursedName` (or strips `Cursed `/`(Cursed)`), journals.
- **Combine Items** → needs ≥2 selected; resolves `getCraftingRecipeResult(a,b)` with fallbacks
  (Herb+Flask→Healing Potion, 2×Iron Ore→Iron Bar); removes both, appends result.
- Header: `Hero: <name> (<race> Lvl <lvl>)`, `Gold: <char> GP (Party: <p> GP, Bank: <b> GP)`;
  ~60 FPS timer keeps it fresh.

**Catalog / data source**: `gsm->itemData()` (loaded from `tools/itemconverter/data/MDATA3.csv`)
if non-empty, else `src/general_store/items.csv` (an 88-item MDATA3-schema subset), else 4
hardcoded fallbacks. So the **primary shop catalog is the MDATA3 item data**, not `items.csv`.

**Status**: implemented. **Gap**: `updateCharacterHeader` leaves verbose `qDebug()` dumps in the
hot path (cosmetic). Buy/sell charges verified by the `makeHeldItem` fix.

---

### The Seer — `src/seer_dialog/SeerDialog.cpp` (FULL, one stub)
Fortune-telling at the temple location, gated by alignment (evil barred — see
`theCity::on_seerButton_clicked`, which checks `AlignmentSystem::canEnterLocation(...,"Temple")`).
Each service costs party gold **before** revealing the outcome (failure still costs).

**What you can do / how it works**
- **Character** (50 GP): 60% → pick a random `data/characters/*.json`, show Name/Level/Guilds/
  Floor/X/Y, living vs ghost ("Deceased (Ghost)"). Else "mists remain thick". With no saves →
  "archives empty" (still charged).
- **Monster** (50 GP): 40% → currently **fixed result: "Gargoyle" at "Old Watchtower (x=15,y=42)"**.
  This is a stub, not a real monster+location lookup.
- **Item** (`500 + depth*150` GP, depth ≥1): requires a search term; scans `gsm->getPlacedItems()`
  for a substring match. If none → "spent, found nothing". Else roll: <40% full success (item +
  floor + tile), <75% vague (floor only), else failure (gold already spent).
- Exit.

**Status**: implemented for Character/Item; **Monster is a hardcoded stub**. Item vision reads
the same `PlacedItem` list the dungeon treasure uses — so it finds items actually placed in the
dungeon, not arbitrary ones.

---

### The Bank — `src/bank_dialog/BankDialog.cpp` (FULL, one stub)
Deposit/withdraw gold and items between the party wallet and the bank vault; 24 free slots.

**What you can do / how it works**
- **Gold**: Deposit/Withdraw amount or "All". Validates against party gold / banked gold; moves
  via `spendPartyGold` / `addPartyGold` and sets `BankedGold`. Shows Wallet / Bank Vault / Slots Free.
- **Items**: select in "Your Inventory" → `>> Deposit >>` moves it to "Bank Vault" (persists via
  `setBankInventory` + `setCharacterInventory`, re-resolving ids via `ItemDatabase::byName`).
  `<< Withdraw <<` reverses. Shows both lists.
- **Party actions**: "Pool & Deposit" and "Party Pool & Deposit" pool party gold and deposit it.
  **"Party Deposit" is a stub** — it only shows an info message ("Depositing only Party-tagged
  items") and does nothing.
- **Trade Items** → opens `TradeDialog` for player↔bank item transfer; refreshes on accept.
- Exit.

**Status**: implemented for gold and single-item deposit/withdraw; **Party Deposit stub**; the
party-filtered deposit that button implies is not wired.

---

### The Tavern — `src/tavern_dialog/TavernDialog.cpp` (FULL)
Rest, cure, and advance time for the party; costs via `GoldSinks`, gold via party gold.

**What you can do / how it works**
- **Rest** (1–24 h, default 8): cost = `hours * restCostPerHour() * livingMembers`; restores HP,
  Mana, and hunger (`restoreHunger(hours*25)`) for all living members.
- **Cure** (Poison / Blindness checkboxes): cost = `curePoisonCost() + cureBlindnessCost()`;
  removes the status flags and persists via `setCharacterStatus`. Requires ≥1 checked.
- **Advance Time (1 year)**: `incrementPartyAge(1)`.
- Shows party gold / HP / Mana / status (Poisoned·Blinded). Exit.

**Status**: fully implemented.

---

### Other city buildings (roles from their dialogs/headers)
- **Morgue** (`MorgueDialog`): list dead characters (from saves); **Raise** (raise a body,
  cost `MorgueDialog::raiseCost(level, bodyInCity)` via `GoldSinks`), **Hire**, **Grab** (retrieve
  a body), Exit. Reads dead saves and rewrites them.
- **Guilds** (`GuildsDialog`): guild list; **Make Level**, **Re-acquaint**, **Visit Library**,
  Exp info, Read guild log, Visit, Exit. Tracks guild membership/levels.
- **Confinement / Holding** (`ConfinementAndHoldingDialog`): companion/stable screen — **Bind**,
  **Identify** (incl. GNE), **Sell**, **Realign ID**, **Buy** (from a stock list), Show info,
  Search, plus add-ghost-hound-on-exit. Bind/buy/sell/identify companions.
- **Quest Board** (`QuestBoardDialog`): posted fetch/kill quests (`BoardQuest`: giver, target floor,
  target monster, kill count, fetch item, gold/XP rewards); **Accept**, **Turn In** (rewards),
  progress kills/fetches, exit.
- **Main Quest / Chain** (`QuestChainDialog`): read-only display of the main-quest steps, current
  objective, progress, rewards.
- **Library** (`LibraryDialog`): knowledge books by category (items/monsters/magic — loaded from
  `tools/itemconverter/data/MDATA3.csv`, `tools/monsterconverter/data/MDATA5.csv`,
  `tools/spellconverter/data/MDATA2.csv`), search, count, close. **Add New Entry** adds a
  **session-only, in-memory** entry (category + name + description via QInputDialog into the
  in-memory `knowledgeBase`); it is **not** written to disk and is **not** game data (lost on close).
- **Bestiary** (`BestiaryDialog`): monster reference from `data/bestiary.json` (built by
  `tools/gen_bestiary.py` from MDATA5.csv + `walkthrough.txt`); **encounter tracking** (reveals a
  monster only after meeting it), filter/search, image, exit.
- **Dungeon** (`DungeonDialog`): the dungeon itself; hides the city, resumes ambience on return.
  (See `docs/dialogs/`.)
- **Character Sheet / Journal / Talk to NPCs**: read-only/role views (character stats; journal log;
  NPC dialogue) — covered in `docs/dialogs/`.

---

## Item → system traceability (the "fits together")

When you add an item, each system picks it up only if its data says so. This is the map.
**Authoritative runtime item file = `tools/itemconverter/data/MDATA3.csv`** (feeds GSM item data,
`ItemDatabase`, the Library, and the item editor). `data/MDATA3.csv` is a divergent duplicate
with **no runtime consumer** — keep it in sync or ignore it.

| System | How an item reaches it | Data required | Key file(s) |
|---|---|---|---|
| **Shop (buy)** | Catalog row exists → Buy spends party gold → `addItemToCharacter` (resolves stats/charges via `ItemDatabase`) | Item in the catalog = `gsm->itemData()` (MDATA3) or the `items.csv` fallback | `gameStateManager.cpp` (loads `tools/itemconverter/data/MDATA3.csv`), `GeneralStore.cpp` |
| **Player inventory** | Enters via buy, drop, treasure, or quest; stats resolve by id/name | Item in `ItemDatabase` (MDATA3) | `Character.inventory`, `InventoryDialog`, `ItemDatabase` |
| **Monster drops** | `VictoryReward::calculateLoot` reads the monster's `Item0..Item9` from the combat monster data (MDATA5.csv), filters by `floor ≤ dungeonDepth` + tier, rolls (10% + rarity bonus, higher rarity = lower) | Item id in the **monster's** `Item0..Item9` (MDATA5.csv) AND item in MDATA3 (floor/rarity) | `VictoryReward.cpp`, MDATA5.csv via `gameStateManager.cpp:327` |
| **Dungeon treasure** | Chest/treasure calls `gsm->addPlacedItem(level,x,y,itemName)`; the Seer item-vision searches these | A `PlacedItem` created in `DungeonDialog` with the item name | `DungeonDialog.cpp:124`, `gameStateManager::PlacedItem` |
| **Bank storage** | Deposit moves the item between wallet and vault (persists as bank inventory) | Item in inventory + `ItemDatabase` | `BankDialog.cpp` |
| **Fetch quests** | A fetch quest completes when the item is held (`reportFetch(itemId)`) | Quest references the item id | `QuestBoardDialog.cpp` (`BoardQuest.fetchItem`) |

**Important gotchas (verified):**
- **Monster drops come from MDATA5.csv `Item0..Item9`, not `bestiary.json`.** `bestiary.json`
  has no `Item0..Item9` (verified), and is used by the Bestiary UI / encounter tracking, not the
  drop roll. Editing bestiary.json alone will **not** add a drop — edit the monster's drop table
  in MDATA5.csv (the data the combat loads).
- **`items.csv` is the shop's fallback catalog only.** The primary catalog is `gsm->itemData()`
  (MDATA3). Adding an item to MDATA3 makes it shop-eligible; adding only to `items.csv` works
  only if GSM `itemData()` is empty.
- **Item identity/stats** resolve through `ItemDatabase` (byId/byName). An item in a drop/treasure
  list but not in the item database won't resolve (`byId`/`byName` null → skipped).
- **`data/MDATA3.csv` vs `tools/itemconverter/data/MDATA3.csv` differ in bytes** (38317 vs 38283;
  both 371 lines) and only the `tools/...` path is read at runtime — edit the tools file.

## Adding an item — exact edits
1. **Define the item** in the authoritative runtime file `tools/itemconverter/data/MDATA3.csv`
   (the item editor writes this same path): `name, ID, att, def, price, floor, rarity, abilities,
   swings, type, charges, …` (35-col schema). This makes it exist in `ItemDatabase` and
   `gsm->itemData()` → **shop-eligible**, and resolvable for drops/treasure/quests/bank.
   (`data/MDATA3.csv` is a divergent duplicate with no runtime consumer — don't edit it expecting
   the game to see the change.)
2. **Monster drop** (optional): add its `ID` to the target monster's `Item0..Item9` in
   `tools/monsterconverter/data/MDATA5.csv` (the combat monster data). It drops from that monster
   (filtered by its `floor ≤ depth`, tier, and the rarity-based roll).
3. **Dungeon treasure** (optional): add a `PlacedItem` in `DungeonDialog` (chest/treasure) with the
   item name/level/x/y → reachable and seer-findable.
4. **Fetch quest** (optional): set `BoardQuest.fetchItem` to the item id.
5. **Shop-only extra**: if you want it in the fallback catalog too, add it to
   `src/general_store/items.csv` (same 35-col schema) — but this is only used when GSM `itemData()`
   is empty.

## Shared state (why it fits together)
- **Gold**: one purse — party gold (`gsm->getPartyGold/spendPartyGold/addPartyGold`); banked in
  `BankedGold`; the shop/tavern/seer/bank all move party gold.
- **Items**: `HeldItem{name, id(M4E97), charges(M4ED4), identified}`; ids resolve via
  `ItemDatabase::byId/byName`. Character inventory is per-character; bank inventory is separate
  (`setBankInventory`); dungeon items are `PlacedItem{level,x,y,name}`.
- Buildings don't keep their own item lists — they read/write GSM (character inventory, bank
  inventory, placed items, gold). That's the coupling to preserve.

## Known code stubs (real gaps) + verified data-source facts

**Code stubs (not implemented — real gaps):**
1. **Seer Monster is a stub** (fixed Gargoyle / Old Watchtower). Should: weighted lookup of a real
   monster + a real location from data (e.g., MDATA5 encounter/location), with the 40% gate.
2. **Bank "Party Deposit" is a stub** (info only). Should: actually deposit party-tagged items
   (filter by a party flag) like Pool & Deposit but per-item/party-filtered.

**Verified data-source facts (resolved — not TODOs):**
- **Library "Add New Entry"** is a deliberate **session-only, in-memory** feature: it inserts a
  category/name/description into the in-memory `knowledgeBase` via QInputDialog; it is **not**
  written to disk and is **not** game data (lost on close).
- **Authoritative runtime item file = `tools/itemconverter/data/MDATA3.csv`** (feeds GSM item data,
  `ItemDatabase`, the Library, and the item editor). **`data/MDATA3.csv` is a divergent duplicate**
  (38317 vs 38283 bytes, both 371 lines) with **no runtime consumer** — keep it in sync or ignore
  it; always edit the `tools/` path.

## Worked example — Bronze Sword (item id 8): where it appears & how to test

Verified wiring for id 8 (Bronze Sword: att 3, def 0, price 350, swings 1, type 3 = main-hand
weapon, rarity 51, floor 0, Bronze tier). Use this as the template for testing any item.

| Where it should appear | Currently? | Why / how to test (pass criteria) |
|---|---|---|
| General Store (shop catalog) | **YES** | In `tools/itemconverter/data/MDATA3.csv` (id 8) and `src/general_store/items.csv` (fallback). Test: open Store → shop row "Bronze Sword", Weapon, 350 GP, att 3/def 0/swings 1. Buy → spends 350 party gold → appears in Your Inventory with full charges. |
| Library → Items category | **YES** | Library reads `tools/itemconverter/data/MDATA3.csv`; entry shows Price 350, Status Normal, Att 3/Def 0/Swings 1, Str/Dex 6/6. Test: Library → Items → "Bronze Sword". |
| Item editor | **YES** | Editor reads/writes `tools/itemconverter/data/MDATA3.csv`; id 8 present. Test: open editor, find Bronze Sword id 8. |
| Monster drops | **YES (many)** | 189 drop-slots across many monsters reference id 8 in MDATA5.csv (Orc, Goblin, Gnoll, Elf, Dwarf, Slave, Disciple, Skuldragl, Morloch, etc.). Passes floor≤depth (floor 0) + Bronze-always-available; drop chance ~10% (rarity 51 → 10 + (5−min(51,5))*2). Test: kill a qualifying monster (e.g., Orc id 2 via Item9) repeatedly, or confirm the drop table includes 8. |
| Dungeon treasure (placed items) | **NO (not wired)** | No "Bronze Sword" chest/PlacedItem in DungeonDialog. To make it appear: add a PlacedItem in DungeonDialog (adding-an-item step 3). Test: currently not a chest item; after wiring, pickup + seer should find it. |
| Fetch quests | **NO** | The one fetch quest uses "Moonpetal", not id 8. To use: set `BoardQuest.fetchItem` = 8/"Bronze Sword". Test: currently not a quest item. |
| Bank storage | **YES (once owned)** | Not a spawn; deposit/withdraw works for any valid ItemDatabase item. Test: buy/drop → Deposit >> → Withdraw << round-trips. |
| Player inventory / equipment | **YES (after acquisition)** | Weapon (type 3, MainHand), equippable, att 3. Test: buy → inventory → equip in character sheet → shows +3 att. |
| Seer item vision | **NO (not placed)** | Seer searches placed items; Bronze Sword isn't placed, so it won't be found. After adding a PlacedItem, the seer can reveal it (full/vague/fail). |
| quicksave | owned in one save | `data/saves/quicksave.json` contains it (an owned item in that save), not a spawn. |

Template for any item: fill the same table from (a) MDATA5 drop-slots, (b) DungeonDialog
PlacedItems, (c) BoardQuest.fetchItem, and (d) shop/library MDATA3 presence.
