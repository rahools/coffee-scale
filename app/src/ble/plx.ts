import { PermissionsAndroid, Platform } from 'react-native';
import { BleManager, Device, State, Subscription } from 'react-native-ble-plx';
import { UUID } from '../protocol/codec';
import { base64ToBytes, bytesToBase64 } from './base64';
import { Link, LinkHandlers, ScaleDevice, Transport } from './transport';

/** The real radio (Android dev build only: react-native-ble-plx is native code, so not Expo Go).
 *  Untested on a phone: the first run against the board is spike S6 / the M4 bring-up. */
export class PlxTransport implements Transport {
  private manager = new BleManager();

  private async ensurePermissions(): Promise<string | undefined> {
    if (Platform.OS !== 'android') return undefined;
    const api = Number(Platform.Version);
    // Location is asked for on every version: without the neverForLocation flag, Android 12+ still wants it for scanning.
    const need = api >= 31
      ? [PermissionsAndroid.PERMISSIONS.BLUETOOTH_SCAN, PermissionsAndroid.PERMISSIONS.BLUETOOTH_CONNECT, PermissionsAndroid.PERMISSIONS.ACCESS_FINE_LOCATION]
      : [PermissionsAndroid.PERMISSIONS.ACCESS_FINE_LOCATION];
    const res = await PermissionsAndroid.requestMultiple(need);
    return need.every((p) => res[p] === PermissionsAndroid.RESULTS.GRANTED) ? undefined : 'Bluetooth permission was denied';
  }

  scan(onDevice: (d: ScaleDevice) => void, onError: (m: string) => void) {
    let stopped = false;
    let stateSub: Subscription | undefined;
    (async () => {
      const denied = await this.ensurePermissions();
      if (denied) return onError(denied);
      stateSub = this.manager.onStateChange((s) => {
        if (stopped || s !== State.PoweredOn) { if (s === State.PoweredOff) onError('Bluetooth is off'); return; }
        stateSub?.remove();
        this.manager.startDeviceScan([UUID.service], { allowDuplicates: false }, (err, d) => {
          if (err) return onError(err.message);
          if (d) onDevice({ id: d.id, name: d.localName ?? d.name ?? 'Scale', rssi: d.rssi ?? undefined });
        });
      }, true);
    })().catch((e) => onError(String(e)));
    return () => { stopped = true; stateSub?.remove(); void this.manager.stopDeviceScan(); };
  }

  async connect(id: string, h: LinkHandlers): Promise<Link> {
    const denied = await this.ensurePermissions();
    if (denied) throw new Error(denied);
    const subs: Subscription[] = [];
    let device: Device = await this.manager.connectToDevice(id, { timeout: 10000, requestMTU: 185 });
    device = await device.discoverAllServicesAndCharacteristics();
    subs.push(device.onDisconnected((err) => { subs.forEach((s) => s.remove()); h.onDisconnect(err?.message); }));

    const watch = (uuid: string, fn: (b: Uint8Array) => void) =>
      subs.push(device.monitorCharacteristicForService(UUID.service, uuid, (err, c) => {
        if (err || !c?.value) return;            // errors here follow a disconnect, which onDisconnected reports
        fn(base64ToBytes(c.value));
      }));
    watch(UUID.live, h.onLive);
    watch(UUID.state, h.onState);
    watch(UUID.summary, h.onSummary);

    return {
      // First write to the encrypted characteristic makes Android show the pairing prompt; the write succeeds once bonded.
      write: async (cmd) => { await device.writeCharacteristicWithResponseForService(UUID.service, UUID.command, bytesToBase64(cmd)); },
      readState: async () => {
        const c = await device.readCharacteristicForService(UUID.service, UUID.state);
        return base64ToBytes(c.value ?? '');
      },
      disconnect: async () => { subs.forEach((s) => s.remove()); try { await this.manager.cancelDeviceConnection(id); } catch { /* already gone */ } },
    };
  }
}
