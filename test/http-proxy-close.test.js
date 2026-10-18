'use strict';

process.env.HONGGUO_TEST_ALLOW_PRIVATE = '1';
const assert = require('assert');
const http = require('http');
const { proxyRequest } = require('../bridge/lib/http');

const server = http.createServer((req, res) => {
  if (req.url === '/slow') {
    res.writeHead(200, { 'Content-Type': 'text/plain', 'Content-Length': '1000000' });
    let n = 0;
    const iv = setInterval(() => {
      if (n++ > 5) { clearInterval(iv); return; }
      res.write('x');
    }, 50);
    return;
  }
  res.writeHead(404);
  res.end();
});

server.listen(0, () => {
  const port = server.address().port;
  const up = http.createServer((req, res) => {
    if (req.headers.range === 'bytes=0-3') {
      res.writeHead(206, {
        'Content-Type': 'video/mp4',
        'Content-Range': 'bytes 0-3/100',
        'Content-Length': '4',
        'Accept-Ranges': 'bytes',
      });
      res.end('abcd');
      return;
    }
    res.writeHead(200, { 'Content-Type': 'video/mp4', 'Content-Length': '4' });
    res.end('abcd');
  });
  up.listen(0, () => {
    const upPort = up.address().port;
    const mediaUrl = 'http://127.0.0.1:' + upPort + '/v.mp4';
    const bridge = http.createServer((req, res) => {
      proxyRequest(mediaUrl, req, res);
    });
    bridge.listen(0, () => {
      const bPort = bridge.address().port;
      http.get({
        hostname: '127.0.0.1', port: bPort, path: '/s', headers: { Range: 'bytes=0-3' },
      }, (res) => {
        let body = '';
        res.on('data', (c) => { body += c; });
        res.on('end', () => {
          assert.strictEqual(res.statusCode, 206);
          assert.strictEqual(body, 'abcd');
          bridge.close();
          up.close();
          server.close();
          console.log('ok http-proxy-close Range 206');
        });
      }).on('error', (e) => { throw e; });
    });
  });
});
