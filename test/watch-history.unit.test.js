'use strict';

const assert = require('assert');
const WH = require('../bridge/public/watch-history.js');

const mem = { _d: {}, getItem: function (k) { return this._d[k] || null; }, setItem: function (k, v) { this._d[k] = v; } };

WH.record(mem, { sid: '111111111111', title: '剧A', episode: 3 });
WH.record(mem, { sid: '222222222222', title: '剧B', episode: 1 });
WH.record(mem, { sid: '111111111111', title: '剧A', episode: 5 });
var list = WH.readAll(mem);
assert.strictEqual(list.length, 2);
assert.strictEqual(list[0].sid, '111111111111');
assert.strictEqual(list[0].episode, 5);
assert.strictEqual(list[1].sid, '222222222222');

mem._d[WH.KEY] = JSON.stringify([{ sid: null }, { sid: '12' }, { sid: '333333333333', title: 'X', episode: 2 }]);
var cleaned = WH.readAll(mem);
assert.strictEqual(cleaned.length, 1);
assert.strictEqual(cleaned[0].sid, '333333333333');

console.log('ok watch-history.unit');
