# SmartMag Wireless Protocol

The SmartMag Hub listens for magazine status packets over **ESP-NOW**. ESP-NOW provides low-latency, connectionless delivery without maintaining BLE connections to every magazine, which keeps airtime low and power usage minimal for both Hub and mags. All mags broadcast to the Hub’s MAC address (or use peer broadcast), and the Hub is receive-only.

## Packet Format (Version 1)
Each packet is 10 bytes, little-endian unless noted otherwise.

| Offset | Size | Field | Description |
|--------|------|-------|-------------|
| 0 | 1 | `version` | Protocol version. Must be `0x01`. |
| 1 | 1 | `mag_id` | Logical magazine identifier (0–255). |
| 2 | 2 | `current_bullets` | Remaining rounds. Unsigned 16-bit, little-endian. |
| 4 | 2 | `max_capacity` | Magazine capacity. Unsigned 16-bit. |
| 6 | 1 | `battery_percent` | Battery level (0–100). |
| 7 | 1 | `flags` | Bitfield reserved for future use (RSSI hints, alarms, etc.). |
| 8 | 2 | `checksum` | Unsigned 16-bit sum of bytes 0–7. |

Validation steps performed by the Hub:
1. Check `version == 1`.
2. Compute a 16-bit additive checksum over the first eight bytes and compare with the transmitted checksum.
3. If validation succeeds, update the in-memory magazine store; otherwise increment the invalid counter.

## Example Packet
```
Version:          0x01
Mag ID:           0x02 ("M2")
Current bullets:  0x0012 (18)
Max capacity:     0x0021 (33)
Battery:          0x56 (86%)
Flags:            0x00
Checksum:         0x00D0 (little-endian, sum of bytes 0–7)
```
Wire representation: `01 02 12 00 21 00 56 00 D0 00`

## Timeout Semantics
- Hub assumes a magazine is **online** when the last packet arrived < 10 s ago.
- Between 10–60 s it is **stale** (warning state).
- Older than the configured timeout (default 60 s) marks the mag **offline**.
These thresholds are configurable via NVS-backed settings.
