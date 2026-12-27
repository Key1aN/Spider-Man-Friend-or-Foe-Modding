'use strict';

const module = Process.getModuleByName('Game.exe');
const base = module.base;

function address(va) {
  return base.add(va - 0x00400000);
}

function parseHex(hex) {
  const clean = hex.replace(/\s+/g, '');
  const bytes = [];
  for (let i = 0; i < clean.length; i += 2) {
    bytes.push(parseInt(clean.slice(i, i + 2), 16));
  }
  return bytes;
}

function bytesAt(va, length) {
  return Array.from(new Uint8Array(address(va).readByteArray(length)));
}

function requireBytes(label, va, expected) {
  const actual = bytesAt(va, expected.length);
  if (actual.some((value, index) => value !== expected[index])) {
    throw new Error(`${label} guard failed at ${address(va)}: ${actual.map(x => x.toString(16).padStart(2, '0')).join(' ')}`);
  }
}

function requireZeroes(label, va, length) {
  requireBytes(label, va, new Array(length).fill(0));
}

function patch(va, bytes) {
  Memory.patchCode(address(va), bytes.length, code => {
    code.writeByteArray(bytes);
  });
}

const lastSeparator = Math.max(module.path.lastIndexOf('\\\\'), module.path.lastIndexOf('/'));
const gameDirectory = lastSeparator >= 0 ? module.path.slice(0, lastSeparator) : '.';
const setCurrentDirectoryW = new NativeFunction(
  Module.getGlobalExportByName('SetCurrentDirectoryW'),
  'bool',
  ['pointer'],
  'stdcall'
);
if (!setCurrentDirectoryW(Memory.allocUtf16String(gameDirectory))) {
  throw new Error('SetCurrentDirectoryW failed');
}

const binkCave = parseHex(
  'a1ec7569003d98b856000f849dabf4ff3db4b856000f8492abf4ff' +
  '3dccb856000f8487abf4ff3de8b856000f847cabf4ff3d04b95600' +
  '0f8471abf4ff389d8a010000e9a2aaf4ff'
);
const screenCave = parseHex(
  '813c243c0000000f842b000000813c243d0000000f840a000000e8' +
  '500bf9ffe97e3cf8ffff35a8eb6900ff357ceb6900e8ca07f6ff83' +
  'c408e9653cf8ff'
);

requireBytes('Bink update', 0x0049ff18, parseHex('389d8a010000'));
requireZeroes('Bink code cave', 0x00555435, binkCave.length);
requireBytes('screen factory callsite', 0x004d912d, parseHex('e8cdce0000'));
requireZeroes('screen code cave', 0x00555490, screenCave.length);
requireBytes('legal timer branch', 0x0049eb99, parseHex('732d'));

patch(0x00555435, binkCave);
patch(0x0049ff18, parseHex('e918550b0090'));
patch(0x00555490, screenCave);
patch(0x004d912d, parseHex('e95ec30700'));
patch(0x0049eb99, parseHex('eb2d'));

send({
  event: 'runtime-patch-ready',
  module: module.path,
  base: base.toString(),
  workingDirectory: gameDirectory,
  sourceSha256: 'E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A',
  behavior: {
    startupBinks: 'exact-path input-skip route',
    legal: 'native expiration route after readiness guard',
    columbia: 'suppressed before construction',
    merchandise: 'native global setup 0x004B5C8F, then suppressed before construction',
  },
});
