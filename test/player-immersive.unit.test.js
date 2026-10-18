'use strict';

const assert = require('assert');
const PI = require('../bridge/public/player-immersive.js');
const fs = require('fs');
const path = require('path');

assert.strictEqual(PI.toggleImmersive(false), true);
assert.strictEqual(PI.toggleImmersive(true), false);
assert.strictEqual(PI.immersiveAfterLeavePlayer(), false);
assert.strictEqual(PI.canExitImmersiveWithEsc('player', true, false), true);
assert.strictEqual(PI.canExitImmersiveWithEsc('player', true, true), false);
assert.strictEqual(PI.canExitImmersiveWithEsc('browse', true, false), false);
assert.strictEqual(PI.canExitImmersiveWithEsc('player', false, false), false);

const app = fs.readFileSync(path.join(__dirname, '../bridge/public/app.js'), 'utf8');
assert.ok(app.indexOf('requestFullscreen') < 0 && app.indexOf('webkitRequestFullscreen') < 0, 'no Fullscreen API');
assert.ok(app.indexOf('setPlayerImmersive(false)') >= 0);
assert.ok(fnBody(app, 'stopPlayer').indexOf('setPlayerImmersive(false)') >= 0, 'stopPlayer clears immersive');
assert.ok(app.indexOf('history.back') < 0, 'no history.back on esc');
function fnBody(src, name) {
  const re = new RegExp('function ' + name + '\\([^)]*\\)\\s*\\{');
  const m = re.exec(src);
  if (!m) return '';
  let i = m.index + m[0].length;
  let depth = 1;
  let out = '';
  while (i < src.length && depth > 0) {
    const ch = src.charAt(i);
    if (ch === '{') depth++;
    else if (ch === '}') depth--;
    if (depth > 0) out += ch;
    i++;
  }
  return out;
}
const immersiveBody = fnBody(app, 'setPlayerImmersive') + fnBody(app, 'togglePlayerImmersive');
assert.ok(immersiveBody.indexOf('.load(') < 0 && immersiveBody.indexOf('video.src') < 0, 'immersive fns must not reload');

function fakeEl() {
  return { className: '', style: {} };
}
const appEl = fakeEl();
const playerEl = fakeEl();
function addClass(el, name) {
  if ((' ' + el.className + ' ').indexOf(' ' + name + ' ') < 0) {
    el.className = el.className ? el.className + ' ' + name : name;
  }
}
function removeClass(el, name) {
  el.className = (' ' + el.className + ' ').replace(' ' + name + ' ', ' ').replace(/^\s+|\s+$/g, '');
}
addClass(appEl, 'app-immersive');
addClass(playerEl, 'player-immersive');
assert.ok(appEl.className.indexOf('app-immersive') >= 0);
removeClass(appEl, 'app-immersive');
removeClass(playerEl, 'player-immersive');
assert.strictEqual(appEl.className.indexOf('app-immersive'), -1);

console.log('ok player-immersive.unit');
