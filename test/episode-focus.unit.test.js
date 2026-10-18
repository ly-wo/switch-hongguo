'use strict';

const assert = require('assert');
const EF = require('../bridge/public/episode-focus.js');

const eps = [
  { vid: '100', vid_index: 1, web_available: true },
  { vid: '200', vid_index: 2, web_available: false },
  { vid: '300', vid_index: 3, web_available: true },
];

assert.strictEqual(EF.resolveFocusEpisodeVid(eps, 0, '999'), '100');
assert.strictEqual(EF.resolveFocusEpisodeVid(eps, 0, '200'), '100');
assert.strictEqual(EF.resolveFocusEpisodeVid(eps, 0, '300'), '300');
assert.strictEqual(EF.resolveFocusEpisodeVid(eps, 2, '300'), '300');
assert.strictEqual(EF.resolveFocusEpisodeVid(eps, 2, '999'), '100');
assert.strictEqual(EF.resolveFocusEpisodeVid(eps, 2, '200'), '100');
assert.strictEqual(EF.resolveFocusEpisodeVid(eps, 3, '100'), '300');

const allDisabled = [
  { vid: '100', vid_index: 1, web_available: false },
  { vid: '200', vid_index: 2, web_available: false },
];
assert.strictEqual(EF.firstPlayableVid(allDisabled), '');
assert.strictEqual(EF.resolveFocusEpisodeVid(allDisabled, 0, ''), '');
assert.strictEqual(EF.resolveFocusEpisodeVid(allDisabled, 1, '100'), '');

console.log('ok episode-focus.unit');
