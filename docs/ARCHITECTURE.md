# SmartMag Hub Architecture

## Module Overview
- `board_pins.h` / `board_bus.c`: central definition of GPIO assignments plus shared I2C helpers for all peripherals.
- `drivers/`: thin hardware wrappers for SH8601 (QSPI display), FT3168 touch, QMI8658 IMU, PCF85063 RTC, and ES8311 audio codec.
- `config.c`: NVS-backed configuration (max magazines, brightness, timeouts, audio enable, ammo thresholds).
- `mag_store.c`: stateful magazine table (up to eight entries by default) with online/stale/offline transitions and snapshots for the UI.
- `wireless.c`: ESP-NOW receiver, packet validation, queueing parsed updates for the wireless task.
- `ui.c`: LVGL display+touch stack, mag grid layout, detail banner, brightness control hooks.
- `sensors.c`: periodic IMU motion classification, RTC time cache, formatted time strings.
- `audio.c`: queues alerts and (stub) codec beeps for offline/low-ammo events.
- `main.c`: system bootstrap plus task orchestration.

## Task Model
| Task | Purpose | Key Actions |
|------|---------|-------------|
| `wireless_task` | Radio ingest | Wait for ESP-NOW packets, update `mag_store`, trigger audio for low ammo, bump UI activity timer. |
| `ui_task` | Rendering loop | Snapshot mags, refresh LVGL widgets, push motion/time labels, call `lv_timer_handler()` regularly. |
| `housekeeping_task` | System upkeep | Poll sensors, mark mags offline/stale, enforce dimming based on inactivity, dispatch offline alerts. |
| `audio_task` | Alert beeps | Consume queued events, drive ES8311 (currently stubbed logging). |

All tasks share state via the lightweight modules; no heavy mutexing is required because updates are monotonic and tasks only read snapshots.

## Data Flow
1. ESP-NOW packets arrive, are parsed inside `wireless.c`, and posted to a queue.
2. `wireless_task` consumes packets, updates `mag_store`, and records low-ammo events.
3. `housekeeping_task` periodically runs `mag_store_tick()` to update connectivity state and requests UI dimming decisions.
4. `ui_task` pulls snapshots from `mag_store`, renders the magazine grid, updates battery bars, and displays motion/time metadata that also originate from `sensors.c`.
5. Any critical events (offline or low ammo) enqueue work for `audio_task`, which in turn would drive the ES8311 codec once audio playback is fully implemented.

## Why ESP-NOW?
- **Lower power**: Magazines broadcast short ESP-NOW frames without maintaining BLE connections, which keeps their radios idle most of the time.
- **Lower latency**: Packets deliver in a few milliseconds without connection setup/teardown.
- **Simpler hub**: The Hub’s firmware only needs a single receive queue instead of a BLE GATT server with multiple connections.
- **Mesh-friendly**: ESP-NOW supports peer-to-peer and broadcast modes, so future relay devices can be added with minimal firmware changes.

BLE remains an option for future secure pairing or mobile integrations, but ESP-NOW hits the current performance/complexity trade-off best.
