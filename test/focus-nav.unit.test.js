'use strict';

const assert = require('assert');
const FN = require('../bridge/public/focus-nav.js');

const cur = { left: 100, top: 100, width: 40, height: 40 };
const right = { left: 200, top: 100, width: 40, height: 40 };
const below = { left: 100, top: 200, width: 40, height: 40 };

assert.strictEqual(FN.pickSpatial(cur, [right, below], 'right'), 0);
assert.strictEqual(FN.pickSpatial(cur, [right, below], 'down'), 1);
assert.strictEqual(FN.pickSpatial(cur, [below], 'left'), -1);

const card1 = { left: 14, top: 143, width: 132, height: 252 };
const category = { left: 54, top: 81, width: 103, height: 41 };
const card2 = { left: 158, top: 143, width: 132, height: 252 };
assert.strictEqual(FN.pickSpatial(card1, [category, card2], 'right'), 1);
assert.strictEqual(FN.overlapY(card1, category), 0);
assert.ok(FN.overlapY(card1, card2) > 0);

assert.strictEqual(FN.directionFromKey(39), 'right');
assert.strictEqual(FN.isNativeTypingTarget({ tagName: 'INPUT' }), true);
assert.strictEqual(FN.isNativeTypingTarget({ tagName: 'VIDEO' }), true);

console.log('ok focus-nav.unit');
