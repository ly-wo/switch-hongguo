'use strict';

const assert = require('assert');
const PL = require('../bridge/public/player-layout.js');

function layoutAt(viewW, viewH, vw, vh, rot) {
  return PL.layoutPlayerStage({
    viewW: viewW,
    viewH: viewH,
    chromeH: 0,
    videoW: vw,
    videoH: vh,
    rotationDeg: rot,
  });
}

function assertLetterbox(viewW, viewH, box, rot, vw, vh) {
  assert.ok(box.boxW <= viewW && box.boxH <= viewH, 'box inside stage');
  assert.strictEqual(box.boxLeft + box.boxW <= viewW + 1, true);
  assert.strictEqual(box.boxTop + box.boxH <= viewH + 1, true);
  var aspect = PL.effectiveAspect(vw, vh, rot);
  if (box.boxW > 0 && box.boxH > 0) {
    var got = box.boxW / box.boxH;
    assert.ok(Math.abs(got - aspect) < 0.02, 'aspect ' + got + ' vs ' + aspect);
  }
}

const sizes = [
  [1280, 720],
  [720, 1280],
  [390, 844],
  [844, 390],
];

for (let i = 0; i < sizes.length; i++) {
  const [w, h] = sizes[i];
  const b16 = layoutAt(w, h, 1920, 1080, 0);
  assertLetterbox(w, h, b16, 0, 1920, 1080);
  const b9 = layoutAt(w, h, 1080, 1920, 0);
  assertLetterbox(w, h, b9, 0, 1080, 1920);
  const r16 = layoutAt(w, h, 1920, 1080, 90);
  assertLetterbox(w, h, r16, 90, 1920, 1080);
  const r9 = layoutAt(w, h, 1080, 1920, 90);
  assertLetterbox(w, h, r9, 90, 1080, 1920);
}

const normal = layoutAt(1280, 720, 1920, 1080, 0);
const rotated = layoutAt(1280, 720, 1920, 1080, 90);
assert.notStrictEqual(normal.boxW, rotated.boxW);
assert.strictEqual(PL.normalizeRotation(90), 90);
assert.strictEqual(PL.normalizeRotation(270), 0);

console.log('ok player-layout.unit');
