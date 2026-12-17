// SPDX-License-Identifier: GPL-3.0-only
// The shared X0XB v1 project image used by firmware/src/backup.c and tools/x0x_backup.py.
export const PROJECT_OBJECT_IDS = [0, 1, 2, 3, 5, 6];
const MAGIC = [0x58, 0x30, 0x58, 0x42]; // X0XB
const VERSION = 1, HEAD = 16, RECORD = 8, MAX_OBJECT = 3840;
// the largest valid .x0b: header + 6 records of at most 3840 bytes + final CRC
export const MAX_PROJECT_BYTES = HEAD + PROJECT_OBJECT_IDS.length * (RECORD + MAX_OBJECT) + 4; // 23108

export function crc32(input) {
  const bytes = input instanceof Uint8Array ? input : new Uint8Array(input);
  let crc = 0xFFFFFFFF;
  for (const byte of bytes) {
    crc ^= byte;
    for (let bit = 0; bit < 8; bit++) crc = (crc >>> 1) ^ ((crc & 1) ? 0xEDB88320 : 0);
  }
  return (crc ^ 0xFFFFFFFF) >>> 0;
}

function bytesOf(value) {
  if (value instanceof Uint8Array) return value;
  if (value instanceof ArrayBuffer) return new Uint8Array(value);
  if (ArrayBuffer.isView(value)) return new Uint8Array(value.buffer, value.byteOffset, value.byteLength);
  throw new Error("A project object is not binary data.");
}

export function encodeProjectBackup(store, flags = 0) {
  const objects = PROJECT_OBJECT_IDS.map((id) => {
    const value = store && store[id] !== undefined ? bytesOf(store[id]) : new Uint8Array(0);
    if (value.length > MAX_OBJECT) throw new Error(`Project object ${id} is too large.`);
    return { id, data: value };
  });
  const size = HEAD + objects.reduce((n, o) => n + RECORD + o.data.length, 0) + 4;
  const image = new Uint8Array(size), view = new DataView(image.buffer);
  image.set(MAGIC, 0);
  view.setUint16(4, VERSION, true);
  view.setUint16(6, objects.length, true);
  view.setUint32(8, flags >>> 0, true);
  view.setUint32(12, crc32(image.subarray(0, 12)), true);
  let pos = HEAD;
  for (const { id, data } of objects) {
    view.setUint16(pos, id, true);
    view.setUint16(pos + 2, data.length, true);
    view.setUint32(pos + 4, crc32(data), true);
    pos += RECORD;
    image.set(data, pos);
    pos += data.length;
  }
  view.setUint32(pos, crc32(image.subarray(0, pos)), true);
  return image;
}

export function decodeProjectBackup(input) {
  const image = bytesOf(input), view = new DataView(image.buffer, image.byteOffset, image.byteLength);
  if (image.length > MAX_PROJECT_BYTES)
    throw new Error(`This file is too large to be a CAMEL GROOVE backup (over ${MAX_PROJECT_BYTES} bytes).`);
  const min = HEAD + PROJECT_OBJECT_IDS.length * RECORD + 4;
  if (image.length < min) throw new Error("This file is too short to be a CAMEL GROOVE backup.");
  if (MAGIC.some((b, i) => image[i] !== b)) throw new Error("This is not a CAMEL GROOVE .x0b backup.");
  const version = view.getUint16(4, true), count = view.getUint16(6, true);
  if (version !== VERSION || count !== PROJECT_OBJECT_IDS.length)
    throw new Error(`Unsupported backup format (version ${version}, ${count} objects).`);
  const flags = view.getUint32(8, true);
  if (view.getUint32(12, true) !== crc32(image.subarray(0, 12))) throw new Error("The backup header is damaged.");
  const store = {};
  let pos = HEAD;
  for (const expected of PROJECT_OBJECT_IDS) {
    if (pos + RECORD > image.length) throw new Error("The backup is cut short.");
    const id = view.getUint16(pos, true), length = view.getUint16(pos + 2, true), checksum = view.getUint32(pos + 4, true);
    pos += RECORD;
    if (id !== expected || length > MAX_OBJECT || pos + length + 4 > image.length)
      throw new Error(`The backup record for object ${expected} is invalid.`);
    const data = image.slice(pos, pos + length);
    if (crc32(data) !== checksum) throw new Error(`The backup data for object ${expected} failed its CRC check.`);
    if (length) store[id] = data;
    pos += length;
  }
  if (pos + 4 !== image.length || view.getUint32(pos, true) !== crc32(image.subarray(0, pos)))
    throw new Error("The backup's final CRC check failed.");
  return { flags, store };
}
