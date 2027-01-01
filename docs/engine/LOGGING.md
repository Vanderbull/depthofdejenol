# Debug Logging (ECS-aware)

## Purpose

`Logger` is the central file logger for the game. The Qt message handler is
installed at startup, so `qDebug`, `qInfo`, `qWarning`, and `qCritical` output
goes to a log file instead of the terminal. ECS code uses `Logger::logEcs` to
attach entity/component/system context to ECS mutations.

The first slice is terminal-to-log migration plus ECS context logging. It is
not a replacement for save diagnostics or the in-game playtest console.

## Location

Default: `logs/blacklands.log` relative to the process working directory.

Environment overrides:

- `BLACKLANDS_LOG_DIR=/path/to/logs` — log directory (created if missing).
- `BLACKLANDS_LOG_LEVEL=debug|info|warning|error|off` — minimum level; default
  `debug`.

The log is rotated at 10 MiB: the current file becomes `blacklands.log.1`
(previous backup replaced), and a new `blacklands.log` is opened. Lines are
flushed as written.

## Format

```
2026-01-01 12:34:56.789 [DEBUG] [source path/to/file.cpp:123 function] message
2026-01-01 12:34:56.790 [INFO] [ECS entity=7 component=Gold system=EconomyEcs] depositGold: member=0 amount=30 onHand 100 -> 70 bank 50 -> 80
```

- `source` is present for Qt `qDebug`/`qInfo`/etc. calls.
- ECS lines include `entity`, `component`, and `system`; values show before/after
  state for transfers/gold/item changes, and warnings for rejected operations.
- Log level filtering applies to both explicit `Logger` calls and Qt messages.

## ECS coverage

`EconomyEcs` logs entity creation, Party seeding/reset, gold deposit/withdraw/
earn/spend/set/change, item deposit/withdraw/add/remove/set, party pool/deposit,
and Party projection. Each mutation logs the entity id and component state; failed
operations are warnings with the failing value. Other ECS classes can use the same
`Logger::logEcs(entity, component, message, level, system)` seam.

## Troubleshooting

1. Reproduce the issue with debug logging (default).
2. Inspect `logs/blacklands.log`; use `BLACKLANDS_LOG_LEVEL=info` to reduce noise
   or `error` for failures only.
3. For a custom location, set `BLACKLANDS_LOG_DIR` before launching.
4. If the log cannot be opened, the logger falls back to stderr and reports the
   path/error in `lastError()`.

`logs/` is runtime data and is ignored by git.
