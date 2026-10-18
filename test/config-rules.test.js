'use strict';

const assert = require('assert');

function validateIpv4(host) {
  if (!host) return false;
  const m = /^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$/.exec(host);
  if (!m) return false;
  return m.slice(1, 5).every((o) => Number(o) <= 255);
}

function validatePortString(text) {
  if (!text || !/^\d+$/.test(text)) return false;
  const v = Number(text);
  return v >= 1 && v <= 65535;
}

assert.strictEqual(validateIpv4('192.168.1.10'), true);
assert.strictEqual(validateIpv4('256.1.1.1'), false);
assert.strictEqual(validateIpv4('1.2.3'), false);
assert.strictEqual(validatePortString('8765'), true);
assert.strictEqual(validatePortString('187655'), false);
assert.strictEqual(validatePortString('8765x'), false);
console.log('ok config-rules (mirrors switch/config.c rules)');
