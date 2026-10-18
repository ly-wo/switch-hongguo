'use strict';

const assert = require('assert');
const fs = require('fs');
const path = require('path');

const html = fs.readFileSync(path.join(__dirname, '../bridge/public/index.html'), 'utf8');
const app = fs.readFileSync(path.join(__dirname, '../bridge/public/app.js'), 'utf8');
const css = fs.readFileSync(path.join(__dirname, '../bridge/public/style.css'), 'utf8');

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

assert.ok(html.indexOf('app-message') >= 0);
assert.ok(html.indexOf('browse-grid') >= 0);
assert.ok(html.indexOf('btn-episode-prev') >= 0);
assert.ok(html.indexOf('ES5') < 0 && html.indexOf('HTML5') < 0);
assert.ok(html.indexOf('Joy-Con') < 0);

assert.ok(html.indexOf('player-layout.js') >= 0);
assert.ok(html.indexOf('focus-nav.js') >= 0);
assert.ok(html.indexOf('user-message.js') >= 0);
assert.ok(html.indexOf('playback-session.js') >= 0);
assert.ok(html.indexOf('episode-focus.js') >= 0);
assert.ok(app.indexOf('notifyPlayerChromeChanged') >= 0);
assert.ok(app.indexOf('cancelDetailPlayIfLeaving') >= 0);
assert.ok(app.indexOf('getVideoAreaSize') >= 0);
assert.ok(html.indexOf('id="player-error"') >= 0);
assert.ok(html.indexOf('player-top') < html.indexOf('id="player-error"'));
assert.ok(fnBody(app, 'showMessage').indexOf('notifyPlayerChromeChanged()') >= 0);
assert.ok(app.indexOf('activePlayToken') >= 0);
assert.ok(app.indexOf('PlaybackSession.cancelPlayRequests') >= 0);
assert.ok(app.indexOf('resolveDetailFocusVid') >= 0);
assert.ok(html.indexOf('brand-row') >= 0);
assert.ok(app.indexOf('focusNavigationRoot') >= 0);
assert.ok(app.indexOf('playPending') >= 0);
assert.ok(app.indexOf('fmtError') >= 0);
assert.ok(css.indexOf('.ep-card') >= 0 && css.indexOf('color: #eef1f6') >= 0);
assert.ok(html.indexOf('cover-url.js') >= 0);
assert.ok(app.indexOf('togglePlayerImmersive') >= 0);
assert.ok(app.indexOf('FocusNav.moveFocusInRoot') >= 0);
assert.ok(app.indexOf('CoverUrl.isSafeCoverUrl') >= 0 || app.indexOf('safeCover') >= 0);
assert.ok(app.indexOf('WatchHistory.record') >= 0);
assert.ok(app.indexOf('播放中（HTML5）') < 0);
assert.ok(app.indexOf('btn-back-detail') < 0);

assert.ok(fnBody(app, 'handleEsc').indexOf('state.page') < 0, 'esc handler must not change page');
assert.ok(app.indexOf('directionFromKey') >= 0, 'spatial nav for arrows');
assert.ok(fnBody(app, 'playAdjacent').indexOf('stopPlayer') < 0);
assert.ok(fnBody(app, 'toggleVideoRotation').indexOf('video.src') < 0);
assert.ok(fnBody(app, 'setPlayerImmersive').indexOf('.load(') < 0);
assert.ok(fnBody(app, 'handleEsc').indexOf('history.back') < 0);
assert.ok(fnBody(app, 'stopPlayer').indexOf('setPlayerImmersive(false)') >= 0);
assert.ok(fnBody(app, 'stopPlayer').indexOf('cancelPlayRequests') >= 0);

assert.ok(css.indexOf('display: grid') < 0);
assert.ok(css.indexOf('aspect-ratio') < 0);
assert.ok(css.indexOf('dvh') < 0);
assert.ok(css.indexOf('gap:') < 0);
assert.ok(css.indexOf('card-grid') >= 0);
assert.ok(css.indexOf('app-immersive') >= 0);

console.log('ok app-ui.regression');
