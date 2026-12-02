# BLE protocol, version 1

The scale is a BLE peripheral (NimBLE on the ESP32-C6). Phones, the desktop pet and test tools are centrals. Up to **3 links** at once. The byte layouts below are implemented in `firmware/components/scale_core/src/scale_proto.c` and mirrored in `tools/scale_proto.py`. `tools/test_proto.py` checks that the two agree byte for byte, so a change to one without the other fails CI.

Status: written before the board was on the bench. Nothing here has run over the air yet.

## Conventions

- Custom service: **little-endian**, no padding. Decent service: Decent's own layout (big-endian weight).
- Weight is **centigrams** (0.01 g) as int32. Flow is centigrams per second as int16. Time is milliseconds.
- `mode`: 0 weigh, 1 pour-over, 2 espresso. `state`: 0 idle, 1 armed, 2 running, 3 stopped.
- A client must ignore bytes after the documented length and ignore flag bits it does not know. A new minor version only appends bytes or flag bits.

## Advertising

| Packet | Content |
|---|---|
| Advertisement | flags, custom service UUID (128-bit), `0xFFF0` (16-bit, only when Decent compatibility is built in) |
| Scan response | complete local name, `BLE_DEVICE_NAME` (default `Decent Scale`) |

Interval 400–500 ms. Advertising continues while fewer than 3 links are up. The name is a build option: Decent-aware apps such as Beanconqueror find a scale by name, so the default is the name they look for. Set `-DBLE_DEVICE_NAME='"My Scale"'` to use your own; the custom service UUID is what the pet and the app should scan for. Whether Beanconqueror accepts a different name is spike S7.

## Custom service `c0ffee00-5ca1-4e00-a000-000000000001`

UUID of characteristic *N* is `c0ffee00-5ca1-4e00-a000-00000000000N`.

| N | Name | Properties | Size |
|---|---|---|---|
| 2 | Live | read, notify | 16 |
| 3 | State | read, notify | 11 |
| 4 | Command | write (encrypted link required) | 1–2 |
| 5 | Summary | read, notify | 20 |

### Live (16 bytes)

| Offset | Type | Field |
|---|---|---|
| 0 | u8 | `seq`, wraps at 256. A gap means a dropped notification |
| 1 | u8 | `flags`: bit 0 weight stable, bit 1 uncalibrated |
| 2 | u8 | `mode` |
| 3 | u8 | `state` |
| 4 | i32 | net weight, 0.01 g (after tare, smoothed) |
| 8 | i16 | flow, 0.01 g/s, saturated |
| 10 | u32 | brew timer, ms |
| 14 | u8 | battery, % |
| 15 | u8 | reserved, 0 |

Rate: every 100 ms while the timer runs, the weight is unstable, or it moved by 0.05 g or more since the last frame. Otherwise once a second. A connected client with no activity therefore costs about one packet a second.

### State (11 bytes, notified when any field changes)

| Offset | Type | Field |
|---|---|---|
| 0 | u8 | protocol version (1) |
| 1 | u8 | `mode` |
| 2 | u8 | `state` |
| 3 | u8 | battery, % |
| 4 | u8 | flags: bit 0 auto-start on, bit 1 units are oz, bit 2 uncalibrated, bit 3 battery low |
| 5 | u16 | battery, mV |
| 7 | i32 | espresso dose, 0.01 g (0 if none) |

### Summary (20 bytes, notified once when a brew stops)

| Offset | Type | Field |
|---|---|---|
| 0 | i32 | yield, 0.01 g |
| 4 | u32 | duration, ms |
| 8 | i32 | dose, 0.01 g (0 if none) |
| 12 | i16 | average flow, 0.01 g/s |
| 14 | i16 | peak flow, 0.01 g/s |
| 16 | i16 | ratio ×100 (203 means 1:2.03), 0 if no dose |
| 18 | u16 | points in the on-device log |

Reading it returns the last brew since power-up (zeros before the first). The weight-over-time curve is **not** in v1: a client that wants it records the Live stream. A chunked curve download is reserved for v1.1.

### Command (write, 1 or 2 bytes)

| Bytes | Command | Effect |
|---|---|---|
| `01` | tare | zero the weight. Does not change the brew state |
| `02` | timer start | starts the brew from idle (tares first, like button A), or resumes after a stop. From weigh mode it switches to pour-over first. No effect if already running |
| `03` | timer stop | stops a running brew. No effect otherwise |
| `04` | timer reset | back to idle, clears the log and dose |
| `05 m` | set mode | `m` = 0..2. Resets the session |
| `06 a` | set auto-start | `a` = 0 or 1. Saved to flash |

The write is acknowledged by the ATT layer; the effect shows up in the next State/Live notification. Errors come back as ATT errors: `0x81` wrong length, `0x82` unknown command, `0x83` bad argument; `0x05`/`0x0F` (insufficient authentication / encryption) means the link is not encrypted yet, and the OS then starts pairing. Commands are ignored while the scale is calibrating.

## Battery Service `0x180F`

Standard `0x2A19` Battery Level (read, notify), percent.

## Decent Scale compatibility (service `0xFFF0`, build option `BLE_DECENT_COMPAT=1`)

Implements the published Decent Scale API ([decentespresso.com/docs/decentscale_api](https://decentespresso.com/docs/decentscale_api)) so Beanconqueror, de1app and other Decent clients work without changes.

| UUID | Properties | Use |
|---|---|---|
| `0xFFF4` | read, notify | weight frames, 10 Hz |
| `0x36F5` | write, write without response | commands |

Weight frame, 7 bytes: `03 CE|CA wh wl 00 00 xor`. Weight is a signed 16-bit big-endian value in 0.1 g, rounded half away from zero and saturated. `CE` = stable, `CA` = changing. `xor` is the XOR of the first six bytes. The 10-byte timestamped variant of firmware 1.2 is not sent; the spec says clients must accept both.

Commands accepted (the checksum is not enforced, as on the Half Decent Scale):

| Bytes | Effect |
|---|---|
| `03 0F cc 00 00 hb xx` | tare. The scale answers `03 0F cc 00 00 FE xx` |
| `03 0B 03 00 00 00 0B` | timer start |
| `03 0B 00 00 00 00 08` | timer stop |
| `03 0B 02 00 00 00 0A` | timer reset |
| `03 0A …` LED, heartbeat, power off | accepted and ignored. The scale never powers off remotely and never drops a client for missing heartbeats |

Mistakes in the published doc, found while writing the tests: the command table lists tare as `030F000000010E`, but the XOR of `03 0F 00 00 00 01` is `0D` (the quick-start text has it right). The weight example `03CE 1B93 0000 5E` should end in `45`.

**Security note.** The Decent service needs no pairing, exactly like the real scale, so anyone within radio range can tare the scale or start its timer through it. Build with `BLE_DECENT_COMPAT=0` to remove it. Nothing reachable through it can change settings other than the timer and tare.

## Security

- The Command characteristic requires an encrypted link (LE Secure Connections where the phone supports it, "just works" association, bonding on). Live, State, Summary and Battery are readable without pairing.
- "Just works" pairing has no passkey, so **any nearby phone can bond and then send commands**. The commands are harmless (tare, timer, mode), but this is not access control. A pairing window opened from the scale's menu is planned; until then treat bonding as protection against accidental writes, not against a determined neighbour.
- Up to 5 bonds are kept; a known peer that re-pairs replaces its old bond.

## Power

The scale stops advertising and drops links before deep sleep. Waking is by button A only (an ESP32-C6 cannot wake from deep sleep on BLE activity), so a phone cannot wake a sleeping scale. Idle auto-off applies while a client is connected.

## Versioning

State byte 0 carries the protocol version. Version 1 is this document. Additions that only append fields stay on version 1; anything that moves or removes a field is version 2 and uses a new service UUID.
