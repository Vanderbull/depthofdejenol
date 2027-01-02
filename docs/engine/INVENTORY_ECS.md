# Inventory / Equipment ECS — second slice

Status: implemented. `EconomyEcs` owns a per-member `EquipmentComponent`; shared
list helpers live in `src/inventory/InventoryOps.{h,cpp}`. `Character` and
`Party` remain projections; `gameStateManager` is the facade for the live path.

## Ownership

- `EconomyEcs` owns carried inventory, equipped inventory, vault inventory, gold,
  and vault gold. Entity IDs are stable member entities.
- `InventoryOps` owns the pure list rules and validation. It takes
  `QList<HeldItem>&` for inventory/equipped and callbacks for guild membership
  and base stats, so it has no dependency on `Party`, `Character`, or UI.
- `Character::equipItem` / `unequipItem` delegate to the same helpers for
  isolated callers; they preserve the legacy index-based `equipped` semantics.
- `Party` is the save/projection. `EconomyEcs::writeToParty` writes both lists;
  `loadFromParty` seeds both. `gameStateManager` calls ECS first, then refreshes
  `Party`.

## Components and API

`EconomyEcs.h`:

```cpp
struct EquipmentComponent {
    QList<HeldItem> items;
};

bool equipMemberItem(int member, int inventoryIndex, QString& reason,
                     const GuildMemberFn& isGuildMember = {},
                     const EquipStatsFn& getStats = {});
bool unequipMemberSlot(int member, int slotIndex, QString& reason);
const QList<HeldItem>& equipped(int member) const;
```

`InventoryOps.h`:

```cpp
using GuildMemberFn = std::function<bool(const QString& guild)>;
using EquipStatsFn = std::function<EquipStats()>;

bool equipInventoryItems(QList<HeldItem>& inventory, QList<HeldItem>& equipped,
                        int inventoryIndex, QString& reason,
                        const GuildMemberFn& isGuildMember = {},
                        const EquipStatsFn& getStats = {});
bool unequipInventoryItems(QList<HeldItem>& equipped, QList<HeldItem>& inventory,
                          int slotIndex, QString& reason);
```

`equipped` is indexed by position in the equipped list, not by equipment slot.
The GUI must resolve a slot/item to that position before calling
`unequipMemberSlot`. `equipMemberItem` takes an inventory index.

## Rules

1. Index bounds are validated first; a failed call leaves both lists unchanged.
2. Guild: if the item has guild bits, at least one required guild must be
   accepted by the callback. `0` means unrestricted.
3. Stats: every required stat must meet its threshold; the failure reason names
   the first missing requirement.
4. Two-handed (`nHands == 2`) requires both `MainHand` and `OffHand` free.
5. One-handed items reject an occupied target slot; the reason names the
   occupying item.
6. Cursed items can be equipped but cannot be unequipped. This preserves the
   existing curse/uncurse workflow.
7. Success sets `M5467` (equipped flag) and normalizes `M4E97` to the
   `ItemDatabase` ID, then removes the item from inventory and appends it to
   equipped. No item is created or destroyed.

## Persistence

- `EconomyEcs::toJson()` writes `equipped` per member; `loadFromJson()` restores
  it. Old JSON without the field restores an empty equipped list.
- `writeToParty` writes `member.equipped`; `loadFromParty` seeds
  `m_equipped` from `member.equipped`. Existing saves therefore round-trip
  through the `Party` snapshot without a new save-schema version.
- The ECS JSON remains the probe/domain DTO; the game save still uses `Party`.

## Probe

`tools/test_inventory_ecs.cpp` covers:

- seeding from `Party` including a pre-equipped item;
- stat rejection (Gnarled Hands with zero stats);
- guild rejection/acceptance (Bronze Sword);
- non-equippable rejection (Potion of Intelligence);
- slot-occupation rejection (second Body item);
- two-handed rejection while hands are occupied (Backlash Sword);
- cursed unequip rejection (Gnarled Hands);
- invalid indices leave state unchanged;
- `writeToParty`/reseed and `toJson`/`loadFromJson` round-trips;
- `Character::equipItem`/`unequipItem` parity using the shared helper.

Current result: `PASS` with the real `EconomyEcs.cpp` and `InventoryOps.cpp`.
The probe is a pure-logic harness (no GUI/game loop); runtime/feel remains
playtest.