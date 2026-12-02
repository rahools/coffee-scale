import { base64ToBytes, bytesToBase64 } from '../ble/base64';

test('matches Buffer for every length and a spread of bytes', () => {
  for (let n = 0; n < 40; n++) {
    const b = Uint8Array.from({ length: n }, (_, i) => (i * 37 + n * 11) & 0xff);
    const s = bytesToBase64(b);
    expect(s).toBe(Buffer.from(b).toString('base64'));
    expect(Array.from(base64ToBytes(s))).toEqual(Array.from(b));
  }
});
test('rejects garbage', () => { expect(() => base64ToBytes('@@@@')).toThrow(); });
