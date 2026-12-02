# app

Android app for the coffee scale: live weight, flow and timer, controls, brew history with curves, notes and CSV export. Expo SDK 58, React Native, Expo Router. Protocol: [../docs/protocol.md](../docs/protocol.md).

```
npm install
npm test                 # protocol codec, client, recorder, CSV, storage, charts, mock scale end to end
npm run typecheck
npx expo start           # Metro; needs a development build on the phone (see below)
```

## Layout

| Path | What |
|---|---|
| `src/protocol/codec.ts` | byte-exact frames. Tested against `../docs/protocol-vectors.json`, which `tools/test_proto.py` checks against the C firmware |
| `src/ble/client.ts` | scan, connect, auto-reconnect with backoff, stale-link watchdog. Knows nothing about the radio |
| `src/ble/plx.ts` | the real radio (`react-native-ble-plx`). Not covered by tests: needs a phone and the board |
| `src/ble/mock.ts` | a software scale that speaks the same frames and pours a brew. This is the "Demo scale" switch in Settings |
| `src/brew/` | recorder (live stream → brew records) and CSV |
| `src/storage/history.ts` | brews in AsyncStorage |
| `src/app/` | screens: Scale, History, Brew detail, Settings |

## Running on a phone

`react-native-ble-plx` is native code, so Expo Go cannot run the real radio (it falls back to the demo scale). Build a development build once:

```
npx expo run:android          # phone connected with USB debugging on; needs the Android SDK and about 5 GB free disk
npx expo start --dev-client   # afterwards
```

Android 12+ asks for Nearby devices (and Location) permission on the first scan. The first command you send asks you to pair with the scale: accept it.

## Not built yet

Calibration wizard (the protocol has no calibrate command yet; calibrate from the scale's menu), recipes (M7), curve download from the scale (reserved for protocol 1.1: the app records the live stream instead).
