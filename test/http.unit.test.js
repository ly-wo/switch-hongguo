'use strict';

const assert = require('assert');
const { MAX_REDIRECTS, MAX_HTML_BYTES, useEnvProxyFetch } = require('../bridge/lib/http');
const { isPublicMediaUrl } = require('../bridge/lib/media-guard');

assert.strictEqual(MAX_REDIRECTS, 5);
assert.strictEqual(MAX_HTML_BYTES, 10 * 1024 * 1024);
assert.strictEqual(typeof useEnvProxyFetch(), 'boolean');
assert.strictEqual(isPublicMediaUrl('http://127.0.0.1/video.mp4'), false);
assert.strictEqual(isPublicMediaUrl('https://hongguoduanju.com/video/public/1/360p.mp4'), true);
console.log('ok http.unit');
