'use strict';

const assert = require('assert');
const UM = require('../bridge/public/user-message.js');

assert.ok(UM.friendlyError('fetch failed').indexOf('网络') >= 0);
assert.ok(UM.friendlyError('CENC decrypt').indexOf('解密') >= 0);
assert.ok(UM.friendlyQualityNote('官网公开页多为 360p').indexOf('画质') >= 0);

console.log('ok user-message.unit');
