# Guilds Dialog (`GuildsDialog`)

Reference for `src/guilds_dialog/GuildsDialog.h` / `.cpp`. This document describes
how the guild UI is built, how it keeps in sync with game state, and what each
button does. It is a behavioural description of the current code, not a design
recommendation (see [Known issues](#known-issues--invariants) for the fragile bits).

---

## 1. Purpose

`GuildsDialog` is a modal `QDialog` (fixed 600×450) that lets the player:

* browse the list of guilds and see each guild's master and stat requirements,
* "Visit" a guild to check whether their natural stats qualify,
* "ReAcquaint" to set the current guild shown in the list,
* "Make Level" to join a guild (at level 1 if new) or advance its level by spending
  gold, with newly learned spells announced,
* read the last guild actions (log) and the character's experience/level.

It is a pure UI + thin orchestration layer: **all** mutations go through
`gameStateManager`, `Character`, `GoldSinks`, and `SpellBook`.

```
src/guilds_dialog/GuildsDialog.h
src/guilds_dialog/GuildsDialog.cpp
```

---

## 2. Ownership / data sources

The dialog is stateless apart from a few fields (see §4). It reads game data from:

| Source | Use |
|---|---|
| `GameConstants::GUILD_NAMES` (11 names) | The list shown in `guildsListWidget` |
| `GameConstants::getGuildMasters()` | Map guild → master name (only 6 mapped, else `"Unknown Master"`) |
| `gameStateManager::instance()->gameData()` | `QList<QVariantMap>`; each guild has `name` and nested `reqStats` (`Str, Int, Wis, Con, Cha, Dex`) |
| `gameStateManager::getGameValue(key)` | Reads live character / session values |
| `Character::guildLevel/joinGuild/incrementGuildLevel` | Per-character guild membership |
| `GoldSinks::guildLevelCost(guild, level)` | Gold cost of advancing |
| `SpellBook::instance()` + `newlyLearned(...)` | Spells granted by a level-up |
| `AlignmentSystem::alignmentFromName / canJoinGuild / barredGuilds` | Alignment gating |

### `gameStateManager` keys touched

| Key | Read | Written |
|---|---|---|
| `CurrentCharacterGuild` | `setInitialGuildSelection` | `on_reAcquaintButton_clicked` |
| `CurrentCharacterAlignment` | visit + make-level gating | — |
| `CurrentCharacterStrength/Intelligence/Wisdom/Constitution/Charisma/Dexterity` | visit stat check | — |
| `CurrentCharacterExperience` (qulonglong) | Exp. Info | — |
| `CurrentCharacterLevel` | Exp. Info | — |
| `GuildActionLog` (list of strings) | Read Guild Log | `logGuildAction(...)` throughout |
| party gold | `getPartyGold` / `spendPartyGold` | make-level spend |

> The list is populated from `GUILD_NAMES`, **not** from `gameData()`. If those ever
> diverge, the UI can show a guild whose requirements/master data is absent
> (`on_visitButton_clicked` handles a missing entry by returning silently).

---

## 3. Layout

```
MainWindow (QDialog, 600x450)
└─ QHBoxLayout mainLayout
   ├─ leftLayout (stretch 1)
   │  ├─ welcomeLabel            (blue, centred)
   │  ├─ spacing(20)
   │  ├─ guildMasterLabel        (red "GuildMaster")
   │  ├─ guildMasterLineEdit     (read-only, e.g. "Requnix (Level 61)")
   │  ├─ spacing(10)
   │  ├─ statsRequiredLabel      (red)
   │  ├─ statsLabel              (monospace-ish bordered box, gray bg)
   │  ├─ tooLowLabel             (red italic, hidden until a failed visit)
   │  ├─ stretch(1)
   │  └─ leftButtonLayout
   │     ├─ Make Level
   │     ├─ ReAcquaint
   │     └─ Visit the Library
   ├─ spacing(20)
   └─ rightLayout (stretch 1)
      ├─ guildsLabel             (red "Guilds")
      ├─ guildsListWidget        (QListWidget, one item per GUILD_NAMES entry)
      └─ rightButtonLayout
         ├─ Exp. Info
         ├─ Read Guild Log
         ├─ spacing(20)
         ├─ Visit
         └─ EXIT
```

The five left-side widgets (`welcomeLabel` … `visitLibraryButton`) and the five
right-side widgets (`guildsLabel` … `exitButton`) are created without an explicit
parent and reparented into `this` through the layout chain, so the default
destructor is sufficient — there is no widget leak.

`tooLowLabel` and the `ReAcquaint` button visibility are the only dynamic bits at
construction time (see §5).

---

## 4. State

Fields (declared in the header):

| Member | Type | Meaning |
|---|---|---|
| `hasPassedVisitCheck` | `bool` | `true` only after the currently selected guild passed its Visit stat check; gates `ReAcquaint` |
| (implicitly) the selected item | `QListWidgetItem*` | The current guild, tracked via the list's current item and a `"* "` text mark |

`ReAcquaint` is disabled initially and is only enabled by a successful
`on_visitButton_clicked`. Any selection change (including ReAcquaint's own refresh)
resets it to `false` and disables the button again — the intended invariant is:

> `ReAcquaint` is enabled **iff** a guild is selected **and** it passed Visit since
> the last selection change.

---

## 5. Construction order

```cpp
GuildsDialog::GuildsDialog(parent) {
    setWindowTitle("Guilds"); setFixedSize(600,450);
    // build all labels/buttons, leftLayout, rightLayout, mainLayout
    setupConnections();
    setInitialGuildSelection();   // mark & select the CurrentCharacterGuild, if any
    reAcquaintButton->setEnabled(false);
    hasPassedVisitCheck = false;
}
```

1. Build widgets (no game data consulted yet).
2. `setupConnections()` — wires every button and the list's `itemSelectionChanged`.
3. `setInitialGuildSelection()` — reads `CurrentCharacterGuild`, finds it in the
   list, prefixes it with `"* "` and selects it. If the key is empty it returns
   without marking anything.
4. Force `ReAcquaint` off and `hasPassedVisitCheck = false` (redundant with the
   slot logic, but harmless and explicit).

---

## 6. Signal / slot map

`setupConnections()`:

| Signal | Slot |
|---|---|
| `makeLevelButton::clicked` | `on_makeLevelButton_clicked` |
| `reAcquaintButton::clicked` | `on_reAcquaintButton_clicked` |
| `visitLibraryButton::clicked` | `on_visitLibraryButton_clicked` |
| `expInfoButton::clicked` | `on_expInfoButton_clicked` |
| `readGuildLogButton::clicked` | `on_readGuildLogButton_clicked` |
| `visitButton::clicked` | `on_visitButton_clicked` |
| `exitButton::clicked` | `on_exitButton_clicked` |
| `guildsListWidget::itemSelectionChanged` | `on_guildsListWidget_itemSelectionChanged` |

`on_visitLibraryButton_clicked` opens a modal `LibraryDialog` and is the only
action that leaves this dialog's context.

---

## 7. Handler behaviour

### 7.1 `on_guildsListWidget_itemSelectionChanged`
Runs whenever the selection changes (including programmatic `setCurrentItem`).
For the selected guild it:

1. Strips a leading `"* "` (mark) to recover the plain name.
2. Updates `welcomeLabel` → `"Welcome to the <guild>'s guild!"`.
3. Looks up the master in `GameConstants::getGuildMasters()` (default
   `"Unknown Master"`) and sets `guildMasterLineEdit`.
4. Searches `gameData()` for the guild; if found, rebuilds `statsLabel` from its
   `reqStats` (`Str Int Wis Con Cha Dex`); if not found, shows
   `Str Int Wis Con Cha Dex\n-- -- -- -- -- --`.
5. **Resets** `hasPassedVisitCheck = false` and disables `ReAcquaint`.

This is the single place that resets the Visit gate on a new selection.

### 7.2 `on_visitButton_clicked` — the qualification gate
1. Requires a selection (else warning, no log).
2. Strips the mark; reads `CurrentCharacterAlignment`; alignment gate
   (`canJoinGuild`, barred list) — on refusal, logs `"Denied entry …"` and warns.
3. Finds the guild's `reqStats` in `gameData()`. **If not found, returns
   silently** (no message, no log) — see known issues.
4. Reads the six natural stats from `gameStateManager`.
5. Compares all six (player ≥ required).
   * **Pass:** hide `tooLowLabel`, `hasPassedVisitCheck = true`, enable
     `ReAcquaint`, log `"Visited <g>. Requirements met."`, info
     `"The Guildmaster welcomes you to the <g>!"`.
   * **Fail:** show `tooLowLabel`, disable `ReAcquaint`, log the failure, warn
     `"Your natural stats are too low to join the <g>."`.

Note: Visit only **checks**; it does not join, set `CurrentCharacterGuild`, or
change the list mark.

### 7.3 `on_reAcquaintButton_clicked`
1. Requires a selection (else warning).
2. Strips the mark → `newGuildName`.
3. Writes `CurrentCharacterGuild = newGuildName`, logs `"Re-acquainted with the <g> guild."`, shows a confirmation.
4. `setInitialGuildSelection()` to move the `"* "` mark to the new guild.
5. Resets `hasPassedVisitCheck = false`, disables `ReAcquaint` (must Visit again).

It does **not** re-run the alignment/stat check here; it relies on the gate that
`ReAcquaint` can only be enabled after a passing Visit on the current selection,
and that any selection change re-disables it.

### 7.4 `on_makeLevelButton_clicked` — join / advance
1. Requires a selection (else warning + log).
2. Strips the mark.
3. Alignment gate (same as Visit) — refusal logs and warns.
4. If `guildLevel(guild) <= 0`: `joinGuild(guild)`, log `"Joined … at level 1"`,
   info `"You have joined … You begin at guild level 1."`, and return (no gold).
5. Else: `cost = GoldSinks::guildLevelCost(guild, level)`; if
   `partyGold < cost` → warn with required/available and log, no spend.
   Otherwise `spendPartyGold(cost)`, `incrementGuildLevel(guild)`, log the advance.
6. Loads `data/spells.json` if needed, computes
   `SpellBook::newlyLearned(char, guild, newLevel)`, and if non-empty appends a
   `"\n\nNew spells: …"` line to the `"Level Up!"` info box.

### 7.5 `on_expInfoButton_clicked`
Reads `CurrentCharacterExperience` (as `qulonglong`) and `CurrentCharacterLevel`,
shows `"Current Level: N\nTotal Experience: M"`.

### 7.6 `on_readGuildLogButton_clicked`
Reads `GuildActionLog` (a `QVariantList`). If empty, shows "The Guild Log is
currently empty."; otherwise walks the list **backwards** (newest first), joins
entries with `\n`, and shows them in a `QMessageBox` with `setDetailedText`
(scrollable) under the title "Guild Action Log".

### 7.7 `on_exitButton_clicked`
`this->accept()` — closes the dialog as accepted.

---

## 8. Data-flow summary

```
GUILD_NAMES ──► guildsListWidget items
gameData() ──► reqStats ──► statsLabel (on selection change) / visit check
gameStateManager (stats, alignment, gold, exp) ──► visit / makeLevel / expInfo
Character ──► guildLevel, joinGuild, incrementGuildLevel
GoldSinks ──► cost ──► spendPartyGold
SpellBook ──► newlyLearned ──► level-up message
GuildActionLog ──► Read Guild Log
CurrentCharacterGuild ◄── reAcquaint ──► setInitialGuildSelection ──► "* " mark + selection
```

---

## 9. Known issues / invariants

These are documented, not necessarily fixed:

1. **Selection encoded in display text.** The `"* "` prefix is read from and
   written to `QListWidgetItem::text()`. Any name starting with `"* "` would break;
   the mark is also returned by `item->text()` when used elsewhere. A dedicated
   member + `item->setData(Qt::UserRole, …)` is cleaner. (No current guild name
   starts with `"* "`.)
2. **Dead helper.** `updateReAcquaintButtonState()` is declared in the header but
   never defined or called; enabling is duplicated across the ctor, visit,
   re-acquaint, and selection-change paths.
3. **Silent return on missing guild data.** `on_visitButton_clicked` returns
   without feedback if `gameData()` has no matching guild.
4. **Duplicated alignment gate** between visit and make-level.
5. **Leftover `qDebug()` block** in `on_visitButton_clicked`.
6. **List source ≠ data source.** The list uses `GUILD_NAMES`; requirements use
   `gameData()`. They are not enforced to match at runtime.
7. **`getGuildMasters()` only maps 6 of 11 guilds** — others show `"Unknown Master"`.
8. `on_reAcquaintButton_clicked` trusts the Visit gate rather than re-validating;
   this is correct only because selection changes reset the gate.

---

## 10. Invariants to preserve when changing

* A guild name can be recovered by stripping at most one leading `"* "`.
* `ReAcquaint` is only enabled right after a passing Visit and is reset on every
  selection change.
* Joining via Make Level is free (level 1); advancing always costs gold and
  requires sufficient party gold.
* Every denied/aborted action that the game should remember goes through
  `gameStateManager::logGuildAction` (except the silent missing-data path).