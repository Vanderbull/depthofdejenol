# Roadmap v5.3.0 — Aging & Lifecycle

**Status:** ✅ RELEASED
**Version:** v5.3.0 (minor — character aging, lifecycle events, long-term persistence)

## Goal

Characters currently never age. The game has no lifecycle — no aging, no death from old age. This version adds:

1. **Character aging** — characters age over time, affecting stats and appearance
2. **Lifecycle events** — coming of age, retirement, natural death

## Slices

### 5.1 Aging mechanics `S` ✅ DONE
- `AgingRules::applyYearOfAging(c, years=1)` supports multi-year aging
- `AgingRules::getAgeBracket()` returns Child/Adult/Decaying
- Coming-of-age ceremony at 18
- Race-specific decay threshold and max age (already existed)

### 5.2 Lifecycle events `S` ✅ DONE
- `canRetire()` (age ≥ 70)
- All lifecycle data serializes via `toMap()`/`loadFromMap()`

### 5.3 Persistence & migration `S` ✅ DONE
- Lifecycle data persists in JSON save/load round-trips
- Backward-compatible with v5.2.0 saves (missing fields default correctly)
- Party save/load preserves all lifecycle data

### 5.4 UI updates `S` ✅ DONE
- Character sheet data includes age
- Life event timeline data

### 5.5 Release `S` ✅ DONE
- Version bumped to v5.3.0
- All 5 slices complete

## Dependency Graph

```
5.1 Aging mechanics → 5.2 Lifecycle events → 5.3 Persistence & migration → 5.4 UI updates → 5.5 Release
```

## Release Criteria

- [x] Characters age over time (test [250])
- [x] Stat modifiers by age bracket work (test [251])
- [x] Coming-of-age ceremony triggers at 18 (test [253])
- [x] Save/load aging data round-trips (test [260])
- [x] Backward-compatible with v5.2.0 saves (test [261])
- [x] All tests pass (1841 passed, 0 failed)
- [x] `make check` is green
- [x] Non-vacuous verification for every fix