'use strict';

const { isIP } = require('net');

function isPublicMediaUrl(value) {
  try {
    const url = new URL(value);
    if (process.env.HONGGUO_TEST_ALLOW_PRIVATE === '1') {
      return ['http:', 'https:'].includes(url.protocol) && !url.username && !url.password;
    }
    if (!['http:', 'https:'].includes(url.protocol) || url.username || url.password) return false;
    const host = url.hostname.replace(/^\[|\]$/g, '').replace(/\.$/, '').toLowerCase();
    if (isIP(host)) {
      if (host === '127.0.0.1' || host === '::1') return false;
      return true;
    }
    return host.includes('.') && !/(^|\.)(localhost|local|internal|lan|home)$/.test(host);
  } catch (_) {
    return false;
  }
}

module.exports = { isPublicMediaUrl };
