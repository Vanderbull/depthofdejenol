# Economy ECS — first slice

Status: implemented ECS core, GSM facade, bank/party integration, save/load
projection, and headless probe. Party remains a compatibility projection, not a
second writer for economy state. Slot-capacity enforcement and external pricing
rules remain outside the ECS.

## Scope

Own party-member and per-character vault economy:

- on-hand gold, vault gold, carried inventory, vault inventory;
- equipped inventory and equipment-aware equip/unequip rules;
- deposit/withdraw gold and items for one member;
- party pool/deposit of gold and items into the active member's vault;
- earn/spend gold for shops, quest rewards, and other sinks/sources.

Out of scope for this slice: shop pricing, quest reward distribution, bank slot
capacity enforcement, death/contract penalties, and full currency/item pipeline.
Those should call the same systems once the default path is rewired.

## Entity/component model

One entity per party member. Stable entity IDs are assigned on `ensureParty`/load;
member index and entity ID are persisted separately.

- `GoldComponent`: `onHand`
- `VaultGoldComponent`: `banked`
- `InventoryComponent`: carried `HeldItem` list
- `EquipmentComponent`: equipped `HeldItem` list, indexed by list position
- `VaultInventoryComponent`: vault `HeldItem` list
- `PartyMemberComponent`: member index/liveness
- `VaultComponent`: owner index

The vault belongs to the member; there is no shared party vault. Party pool/deposit
moves everything into the active member's vault. Gold and item transfers validate
before mutating; failed operations leave state unchanged.

## Systems

`depositGold`, `withdrawGold`, `depositItem`, `withdrawItem`,
`partyPoolDeposit`, `partyDepositItems`, `earnGold`, `spendGold`,
`equipMemberItem`, `unequipMemberSlot`.

`equipMemberItem` / `unequipMemberSlot` validate before mutating and leave the
components unchanged on failure. Equipment rules are shared with
`Character::equipItem`/`unequipItem` via `InventoryOps`: guild membership (at
least one required guild bit), all required stats, two-handed weapons require
both hands free, one-handed slots reject occupation, and unequipping a cursed
item is rejected. `Character` remains a projection and its methods delegate to
the same list helpers.

Invariants: no negative gold; no item created/destroyed by a transfer; source index
valid; party pool/deposit drains sources and credits the active vault; transfer
lists are refreshed from the same components.

## Persistence and migration

`EconomyEcs::toJson()` / `loadFromJson()` use versioned DTO `1`:
`partySize`, `nextEntityId`, and per-member index/entity/onHand/banked/inventory/
equipped/bankInventory. `HeldItem` fields are serialized explicitly so charges,
IDs, alignment, and unidentified state survive round-trips.

Integration: `gameStateManager` is the facade. Gold and inventory accessors mutate
the ECS and refresh `Party` through `EconomyEcs::writeToParty`; loads/new games
reseed the ECS from `Party` with `loadFromParty`. Bank item transfers, party
pool/deposit, shop purchases/sales, quest rewards, tavern/morgue/seer fees, and
combat theft all flow through these GSM entry points. `Party` is therefore a
projection for legacy UI/save code, not a second economy writer.

Gold is 64-bit end to end: `Character::gold` is `int64_t`, the ECS on-hand
and vault components are `qint64`, and `gameStateManager::addGold`/`spendGold`/etc.
accept 64-bit amounts. Bank deposit/withdraw-all and manual amount entry no longer
cast through `int`, so large vault withdrawals cannot silently truncate.



ECS mutations are logged by `Logger::logEcs` with entity/component/system
context and before/after values; see `docs/engine/LOGGING.md`.
Bank UI: a party-member combo lists every living member; the player inventory
and vault populate for the selected character, and gold/party operations target
that index. The dialog refreshes the roster/inventories when `party_data` changes.
The party-wide deposit/pool buttons target the selected/active character.

Save/load: `packStateForSaving` writes ECS into `Party` before serializing;
`unpackStateAfterLoading`, `initializeParty`, `loadPartyFromFile`, and
`addCharacterFromFile` reseed the ECS from `Party`. The existing save schema and
party map are unchanged; ECS JSON remains the domain DTO/probe format.

`equipItem`/`unequipItem` are ECS-first: `gameStateManager` calls
`EconomyEcs::equipMemberItem`/`unequipMemberSlot` with guild/stats callbacks
from the live `Party`/`Character`, then refreshes the `Party` projection. They
do not mutate a typed `Party` item list and reseed the ECS. The legacy
`Character::equipItem`/`unequipItem` methods remain for isolated callers and
delegate to the same `InventoryOps` list helpers. Slot capacity is still
enforced outside the ECS by the caller; this slice does not add a bank slot cap.

## Probe

`tools/test_economy_ecs.cpp` exercises seeded party data, gold/item deposit/withdraw,
rejections, party pool/deposit, earn/spend, and JSON save/load round-trip.
`tools/test_inventory_ecs.cpp` exercises equipment seeding, stat/guild/
non-equippable/slot/two-handed/cursed rejections, invalid-index no-mutation,
Party projection, JSON round-trip, and `Character` helper parity. Build both with the real
`EconomyEcs.cpp`/`InventoryOps.cpp`, not header-only stubs. Runtime/feel is
playtest.