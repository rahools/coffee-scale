import { readFileSync } from 'fs';
import { join } from 'path';
import {
  decentWeight, decodeLive, decodeState, decodeSummary, encodeCommand, encodeLive, encodeState, encodeSummary, fromHex, parseCommand, toHex, Mode, UUID,
} from '../protocol/codec';

const vectors = JSON.parse(readFileSync(join(__dirname, '../../../docs/protocol-vectors.json'), 'utf8'));

describe('codec vs the C golden vectors', () => {
  test('live', () => {
    const b = fromHex(vectors.live.hex);
    expect(decodeLive(b)).toEqual({ ...vectors.live.fields });
    expect(toHex(encodeLive(vectors.live.fields))).toBe(vectors.live.hex);
  });
  test('state', () => {
    const b = fromHex(vectors.state.hex);
    expect(decodeState(b)).toEqual(vectors.state.fields);
    expect(toHex(encodeState(vectors.state.fields))).toBe(vectors.state.hex);
  });
  test('summary', () => {
    const b = fromHex(vectors.summary.hex);
    expect(decodeSummary(b)).toEqual(vectors.summary.fields);
    expect(toHex(encodeSummary(vectors.summary.fields))).toBe(vectors.summary.hex);
  });
  test('Decent weight frames, including rounding and saturation', () => {
    for (const d of vectors.decent) expect(toHex(decentWeight(d.weightCg, d.stable))).toBe(d.hex);
  });
});

describe('codec behaviour', () => {
  test('short frames are rejected, extra bytes ignored (forward compatibility)', () => {
    expect(() => decodeLive(new Uint8Array(15))).toThrow(/too short/);
    expect(() => decodeState(new Uint8Array(3))).toThrow();
    expect(() => decodeSummary(new Uint8Array(19))).toThrow();
    const longer = new Uint8Array(24); longer.set(fromHex(vectors.live.hex));
    expect(decodeLive(longer).weightCg).toBe(vectors.live.fields.weightCg);
  });
  test('works on a view into a larger buffer', () => {
    const big = new Uint8Array(40); big.set(fromHex(vectors.state.hex), 7);
    expect(decodeState(big.subarray(7, 18)).batteryMv).toBe(3333);
  });
  test('commands round-trip and bad ones are rejected like the firmware does', () => {
    expect(toHex(encodeCommand({ op: 'tare' }))).toBe('01');
    expect(toHex(encodeCommand({ op: 'mode', mode: Mode.Espresso }))).toBe('0502');
    expect(toHex(encodeCommand({ op: 'autoStart', on: true }))).toBe('0601');
    expect(parseCommand(encodeCommand({ op: 'autoStart', on: false }))).toEqual({ op: 'autoStart', on: false });
    for (const bad of ['', '00', '63', '0100', '05', '0503', '0602']) expect(parseCommand(fromHex(bad))).toBeNull();
  });
  test('UUIDs match the spec', () => {
    expect(UUID.service).toBe('c0ffee00-5ca1-4e00-a000-000000000001');
    expect(UUID.command).toBe('c0ffee00-5ca1-4e00-a000-000000000004');
  });
});
