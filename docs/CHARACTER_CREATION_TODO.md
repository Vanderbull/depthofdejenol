# Character Creation — Design vs. Current: TODO

Tracking the gaps between the pasted character-creation design spec and the current
`src/create_character/createcharacterdialog.cpp` / `.h` implementation.

Source spec (paste, "Core Domain Rules & Data Model" + "Recommended Qt6 UI Architecture").
Current data: `DEFAULT_STAT_POINTS = 5` (`src/core/GameConstants.cpp:105`), dialog is
data-driven via `loadRaceData()` / `loadGuildData()` (`src/mainMenu.cpp:595`).

Legend: **[P0]** blocking/correctness, **[P1]** important UX, **[P2]** polish.
Status reflects the tree at time of writing (uncommitted work landed: mandatory-guild save,
white text on labels/inputs/guild list).

## Already landed (do NOT redo)
- [x] Guild selection is **required** to complete the character: Save disabled until an
      allowed guild is chosen; hard guard in `onSaveCharacterClicked` refuses classless saves.
- [x] White text on labels / inputs / the "Guilds Allowed" list (black-on-black fix).

## Domain rules & data model

- [ ] **[P0] Starting-guild model conflicts with spec.** Spec: auto-start in **Nomads**,
      guild list = live "Eligible Guilds" **preview** to join a *second* guild later in town.
      Current: player picks a guild at creation and joins it (`c.joinGuild(selectedGuild)`,
      line 378), now mandatory. Decide: keep mandatory-join (current) OR pivot to spec's
      auto-Nomad + preview. (If spec wins: remove mandatory-join, seed Nomad, make the list a preview.)

- [ ] **[P0] Name validation incomplete.** Spec: 1–20 chars, required, **unique across saved
      characters**, with a `QRegularExpressionValidator`. Current: required only (line 328);
      no length limit, no uniqueness check (no scan of `data/characters/*.json`), no validator.
      Add: max 20, duplicate-name check vs existing character files, regex validator.

- [ ] **[P1] Bonus-points pool wrong size.** Spec: 10–15 (badge "12"). Current: `5`
      (`DEFAULT_STAT_POINTS`). Raise pool to spec range (or document chosen value).

- [ ] **[P2] Spec race list is internally inconsistent** — says "9 options" but lists 8.
      Current is data-driven (`loadRaceData()`), so it follows the game's actual races;
      reconcile the spec text (not code).

- [ ] **[P1] Stat-allocation UI model differs.** Spec: dedicated **+/− buttons**, disabled at
      min/max/0-points, hard min/max. Current: **QSpinBox** + mirror blue `QLabel`, limits via
      range + `updateSpinBoxLimits()` (max = min(raceMax, value+pointsLeft)). Functionally blocks
      below-min (spin-box min = race min), but no +/- buttons, no cap bar, mirror label can drift.

- [ ] **[P0] Derived stats & resistances preview — entirely missing.** Spec: live read-only
      Starting/Max Age, Size, Exp Parameter, and Natural Resistances (Fire/Cold/Electrical/
      Mind/Poison/Disease/Magic/Special) as %/bars. Current: none (save hardcodes `c.age = 18`,
      line 364). Need: compute + display per race (needs race data for age/size/EP/resistances).

- [ ] **[P0] Guild eligibility is not the spec's matrix.** Spec: each guild defines
      `required_alignments` + `min_stats`; eligibility **recalculates live on every stat/alignment
      change**, green vs gray/red **with tooltips** showing the exact missing stat/alignment.
      Current: based on `race.guildEligibility` (per-race allowed/not-allowed flag), recalculated
      **only on race change** (`updateGuildListStyle` ← `updateRaceStats`). Not updated on stat or
      alignment change (no wiring from `alignmentBox`/spin-boxes). No tooltips; white/gray not
      green/red. Need: guild requirement data model + live recompute + tooltips.

## Qt6 UI architecture (spec: 3 columns, min 960×640)

- [ ] **[P1] Layout/columns/size.** Spec: min 960×640; Left = Attribute Allocator (stats),
      Center = Race Traits & Resistances (lore/age/size/EP/resistances), Right = Guild Eligibility.
      Current: min 800×600 (resized 70%×65% screen); Left = Character Info, Center = Stats,
      Right = "Guilds Allowed". No race-traits/resistances column; stats sit center not left.

- [ ] **[P0] Center "Race Traits & Resistances" missing.** Spec: read-only lore `QTextEdit`,
      QFormLayout (Age/Max Age, Size, Exp Parameter), resistances grid of `QProgressBar` (0–100%).
      Current center is just the stats spin boxes — none of that exists. (Blocks the derived-preview item.)

- [ ] **[P2] Top header controls differ.** Spec: Name (QLineEdit + regex validator), Race (QComboBox),
      Alignment (**QButtonGroup of QRadioButtons**, disabled-if-disallowed by race), prominent
      Bonus-Points badge. Current: Name (no validator), Race (QComboBox), Sex (QComboBox, cosmetic),
      Alignment (**QComboBox** race-filtered via `updateAlignmentOptions`, not radio buttons),
      Bonus Points as a plain label (not a badge).

- [ ] **[P2] Stat-row widgets differ.** Spec per row: name, **− button** (disabled at min),
      current value, **+ button** (disabled at max/0-points), **race cap QProgressBar** (or "min–max").
      Current: name, QSpinBox, range label "(min–max)", blue current-value label. No +/- buttons, no cap bar.

## Footer / actions

- [ ] **[P1] Footer buttons differ.** Spec: **Reset Stats** (restore minimums + refund points),
      **Cancel** (close), **Create Character** (default button, disabled until name non-empty AND
      remaining points == 0, or allow-unspent). Current: Race Stats, Guild Stats, Save Character,
      Tutorial, **Exit** (rejects). Missing: Reset Stats (no reset/refund), Cancel (labeled Exit),
      and the save button's enable contract (disabled only until guild selected; name-empty and
      remaining-points>0 are runtime warnings, not disabled state; not set as default button).

- [ ] **[P1] Reset Stats missing** — no reset/refund function exists.

## Suggested build order (low→high risk)
1. Wire stat/alignment changes to refresh the guild list (live eligibility recompute).
2. Add Reset Stats (restore minimums + refund points).
3. Name length/uniqueness/`QRegularExpressionValidator`.
4. Enlarge window (960×640) + fix column assignment (stats left, traits center, guilds right).
5. Derived age/size/EP/resistances preview (needs race data).
6. True guild min_stats/alignment matrix + tooltips (needs guild requirement data model).
7. Decide starting-guild model (mandatory-join vs auto-Nomad + preview) — design decision first.

## Notes
- Item 1 is a design decision, not just code: the spec's auto-Nomad approach also avoids the
  original "classless" save without forcing explicit selection.
- Derived previews and the guild min_stats matrix need supporting data models (race age/size/EP/
  resistances; per-guild required_alignments + min_stats) that may not exist yet — confirm before coding.
