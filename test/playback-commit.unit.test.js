'use strict';

const assert = require('assert');
const PS = require('../bridge/public/playback-session.js');

const st = PS.createState();
st.activePlayToken = 3;

const req1 = PS.beginPlayRequest(st);
assert.strictEqual(st.playPending, true);
assert.strictEqual(PS.isPlayRequestActive(st, req1), true);

const tokenBefore = st.activePlayToken;
const failHandled = PS.abandonPlayRequest(st, req1);
assert.strictEqual(failHandled, true);
assert.strictEqual(st.playPending, false);
assert.strictEqual(st.activePlayToken, tokenBefore);

const req2 = PS.beginPlayRequest(st);
const t2 = PS.commitPlayback(st, req2);
assert.strictEqual(t2, 4);
assert.strictEqual(st.activePlayToken, 4);
assert.ok(PS.isActivePlayEvent(st, 4));
assert.ok(!PS.isActivePlayEvent(st, 3));

const req3 = PS.beginPlayRequest(st);
PS.cancelPlayRequests(st);
assert.ok(!PS.isPlayRequestActive(st, req3));
assert.strictEqual(st.playPending, false);
const tStale = PS.commitPlayback(st, req3);
assert.strictEqual(tStale, 0);
assert.strictEqual(st.activePlayToken, 4);

const req4 = PS.beginPlayRequest(st);
PS.cancelPlayRequests(st);
const req5 = PS.beginPlayRequest(st);
assert.ok(!PS.isPlayRequestActive(st, req4));
assert.ok(PS.isPlayRequestActive(st, req5));
PS.abandonPlayRequest(st, req5);
assert.strictEqual(st.playPending, false);

console.log('ok playback-commit.unit');
