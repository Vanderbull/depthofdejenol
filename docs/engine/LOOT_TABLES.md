# Per-Monster Loot Tables

`LootTables` builds one table per MDATA5 monster row (401 rows) from
`tools/monsterconverter/data/MDATA5.csv`. The public schema is:

```cpp
struct DropEntry {
    int item_id;               // Specific ItemId (or -1 for random item of tier)
    int weight;                // Relative drop chance / probability weight
    bool guaranteed_in_lair;   // True for fixed lair treasures
};

struct LootTable {
    int id;
    int gold_min;
    int gold_max;
    int item_tier_min;         // Scales item quality by dungeon depth
    int item_tier_max;
    int lair_bonus_rolls;      // Extra rolls when spawned in a lair
    int trap_chance_pct;       // Chance the resulting chest/drop is trapped
    int lock_dc;               // Difficulty for Thieving / Open spells
    std::vector<DropEntry> entries;
};
```

## Data mapping

- `id` is the 1-based MDATA5 row index (stable for a fixed CSV; not the MON5
  id, since that is not unique across rows).
- `Item0`-`Item9` become entries. `0` is no drop; `-1` is a random item in the
  table tier range; legacy negative IDs other than `-1` are normalized to `-1`.
- `weight` uses `boxChance0/1/2` for slots 0-2 when non-zero, otherwise 100.
- `gold_min/max` come from `goldFactor` (factor .. factor x 10).
- `item_tier_min/max` are derived from the monster level (Bronze..Mithril,
  0..4) so random drops scale with the table's level band.
- `trap_chance_pct` comes from `lockedChance`; `lock_dc` from `trapFlags`.
  MDATA5 has no explicit lair flag, so `lair_bonus_rolls = 0` and
  `guaranteed_in_lair = false` for the generated rows.

## Rolling

`LootTables::rollIndices` performs one weighted entry roll for a normal fight.
In a lair it adds every `guaranteed_in_lair` entry once, then rolls
`1 + lair_bonus_rolls` weighted normal entries. Guaranteed entries are excluded
from normal rolls. `VictoryReward::calculateLoot(..., inLair)` resolves `-1`
to a random item inside the table tier band and applies floor/tier availability.
The table weight is the drop roll: a rolled entry is awarded, not rolled again.
If the rolled entries are out of scope for the current depth, it falls back to
the first valid table entry, then to any valid depth-available item so a monster
still drops something.

All 401 MDATA5 rows now produce at least one valid entry (negative legacy IDs
are normalized to random rolls), and `DungeonDialog::handleVictory` places the
rolled loot in the post-combat chest at the defeat tile.

`tools/test_loot_tables.cpp` checks 401 tables, entry validity/weights, Goblie's
mapping, name lookup, and weighted/lair roll behavior.
`tools/test_loot_drop.cpp` checks every monster drops valid loot at its level.
