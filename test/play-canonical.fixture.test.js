'use strict';

const assert = require('assert');
const fs = require('fs');
const path = require('path');
const {
  parsePlayFromPlayerHtml,
  matchesPlayerRef,
  contentUrlMatchesVid,
} = require('../bridge/lib/hongguo-web');

const fixture = fs.readFileSync(path.join(__dirname, 'fixtures', 'canonical-player-page.html'), 'utf8');
const sid = '7694896136963755032';
const vid = '7694898085759028248';

assert.strictEqual(matchesPlayerRef('https://hongguoduanju.com/player/' + sid, sid, vid), true);
assert.strictEqual(matchesPlayerRef('https://hongguoduanju.com/player/' + sid + '#video', sid, vid), true);
assert.strictEqual(matchesPlayerRef('https://hongguoduanju.com/player/' + sid + '/' + vid, sid, vid), true);
assert.strictEqual(matchesPlayerRef('https://hongguoduanju.com/player/999/' + vid, sid, vid), false);
assert.strictEqual(contentUrlMatchesVid('https://hongguoduanju.com/video/public/' + vid + '/360p.mp4', vid), true);

const play = parsePlayFromPlayerHtml(fixture, vid, sid);
assert.ok(play && play.url, 'canonical page must resolve play url');
assert.ok(play.url.indexOf(vid) >= 0);
assert.strictEqual(play.source, 'web');
console.log('ok play-canonical.fixture', play.url);
