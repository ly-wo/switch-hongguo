'use strict';

const https = require('https');
const http = require('http');
const { URL } = require('url');
const { isPublicMediaUrl } = require('./media-guard');

const WEB_UA = 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/122.0.0.0 Safari/537.36';
const MAX_REDIRECTS = 5;
const MAX_HTML_BYTES = 10 * 1024 * 1024;

function useEnvProxyFetch() {
  return process.env.NODE_USE_ENV_PROXY === '1' && typeof fetch === 'function';
}

function fetchTextViaFetch(url, options) {
  const timeout = options.timeout || 30000;
  return fetch(url, {
    headers: Object.assign({
      'User-Agent': WEB_UA,
      Accept: 'text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8',
      'Accept-Language': 'zh-CN,zh;q=0.9',
    }, options.headers || {}),
    redirect: 'follow',
    signal: AbortSignal.timeout(timeout),
  }).then((res) => {
    if (!res.ok) throw new Error('HTTP ' + res.status);
    return res.text();
  }).then((body) => {
    if (body.length > MAX_HTML_BYTES) throw new Error('response too large');
    return body;
  });
}

function fetchText(url, options = {}) {
  if (useEnvProxyFetch()) return fetchTextViaFetch(url, options);
  const timeout = options.timeout || 30000;
  const redirects = options._redirects || 0;
  const target = new URL(url);
  const lib = target.protocol === 'https:' ? https : http;
  const headers = Object.assign({
    'User-Agent': WEB_UA,
    Accept: 'text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8',
    'Accept-Language': 'zh-CN,zh;q=0.9',
  }, options.headers || {});

  return new Promise((resolve, reject) => {
    const req = lib.get(target, { headers, timeout }, (res) => {
      if (res.statusCode >= 300 && res.statusCode < 400 && res.headers.location) {
        if (redirects >= MAX_REDIRECTS) {
          res.resume();
          reject(new Error('too many redirects'));
          return;
        }
        let next;
        try {
          next = new URL(res.headers.location, target);
        } catch (e) {
          res.resume();
          reject(e);
          return;
        }
        const h = next.hostname;
        const siteOk = h === 'hongguoduanju.com' || (h.length > 18 && h.endsWith('.hongguoduanju.com'));
        if (!isPublicMediaUrl(next.href) && !siteOk) {
          res.resume();
          reject(new Error('redirect blocked'));
          return;
        }
        res.resume();
        fetchText(next.href, Object.assign({}, options, { _redirects: redirects + 1 })).then(resolve, reject);
        return;
      }
      if (res.statusCode !== 200) {
        res.resume();
        reject(new Error('HTTP ' + res.statusCode));
        return;
      }
      let size = 0;
      const chunks = [];
      res.on('data', (chunk) => {
        size += chunk.length;
        if (size > MAX_HTML_BYTES) {
          req.destroy(new Error('response too large'));
          return;
        }
        chunks.push(chunk);
      });
      res.on('end', () => resolve(Buffer.concat(chunks).toString('utf8')));
      res.on('error', reject);
    });
    req.on('timeout', () => req.destroy(new Error('timeout')));
    req.on('error', reject);
  });
}

function proxyRequest(upstreamUrl, clientReq, clientRes, extraHeaders) {
  const timeoutMs = 60000;
  let redirects = 0;
  let upstreamReq;
  let upstreamRes;
  let closed = false;

  function cleanup() {
    closed = true;
    if (upstreamReq) upstreamReq.destroy();
    if (upstreamRes) upstreamRes.destroy();
  }

  clientRes.on('close', () => {
    if (!clientRes.writableEnded) cleanup();
  });
  clientReq.on('aborted', () => {
    if (!clientRes.writableEnded) cleanup();
  });

  function start(urlStr) {
    if (closed) return;
    let target;
    try {
      target = new URL(urlStr);
    } catch (e) {
      if (!clientRes.headersSent) {
        clientRes.statusCode = 400;
        clientRes.end('bad url');
      }
      return;
    }
    if (!isPublicMediaUrl(target.href)) {
      if (!clientRes.headersSent) {
        clientRes.statusCode = 403;
        clientRes.end('media url blocked');
      }
      return;
    }
    const lib = target.protocol === 'https:' ? https : http;
    const headers = Object.assign({
      'User-Agent': WEB_UA,
      Referer: 'https://hongguoduanju.com/',
    }, extraHeaders || {});
    if (clientReq.headers.range) headers.Range = clientReq.headers.range;

    upstreamReq = lib.request(target, { method: 'GET', headers, timeout: timeoutMs }, (up) => {
      upstreamRes = up;
      if (up.statusCode >= 300 && up.statusCode < 400 && up.headers.location) {
        if (redirects++ >= MAX_REDIRECTS) {
          up.resume();
          if (!clientRes.headersSent) {
            clientRes.statusCode = 502;
            clientRes.end('redirect limit');
          }
          return;
        }
        let next;
        try {
          next = new URL(up.headers.location, target).href;
        } catch (_) {
          if (!clientRes.headersSent) clientRes.statusCode = 502;
          clientRes.end('bad redirect');
          return;
        }
        up.resume();
        start(next);
        return;
      }
      clientRes.statusCode = up.statusCode || 502;
      ['content-type', 'content-length', 'accept-ranges', 'content-range'].forEach((k) => {
        if (up.headers[k]) clientRes.setHeader(k, up.headers[k]);
      });
      up.on('error', () => {
        if (!clientRes.writableEnded) {
          try { clientRes.destroy(); } catch (_) { /* ignore */ }
        }
      });
      up.pipe(clientRes);
    });
    upstreamReq.on('timeout', () => {
      upstreamReq.destroy(new Error('timeout'));
      if (!clientRes.headersSent) {
        clientRes.statusCode = 504;
        clientRes.end('upstream timeout');
      } else {
        cleanup();
      }
    });
    upstreamReq.on('error', (err) => {
      if (!clientRes.headersSent) {
        clientRes.statusCode = 502;
        clientRes.setHeader('Content-Type', 'text/plain; charset=utf-8');
        clientRes.end('upstream error: ' + err.message);
      }
    });
    upstreamReq.end();
  }

  start(upstreamUrl);
}

module.exports = {
  fetchText,
  WEB_UA,
  proxyRequest,
  MAX_REDIRECTS,
  MAX_HTML_BYTES,
  useEnvProxyFetch,
};
