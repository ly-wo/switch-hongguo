'use strict';

const assert = require('assert');
const CU = require('../bridge/public/cover-url.js');

assert.strictEqual(CU.isSafeCoverUrl('https://example.com/a.jpg'), true);
assert.strictEqual(CU.isSafeCoverUrl('http://example.com/a.jpg'), false);
assert.strictEqual(CU.isSafeCoverUrl('javascript:alert(1)'), false);
assert.strictEqual(CU.isSafeCoverUrl(''), false);

console.log('ok cover-url.unit');
