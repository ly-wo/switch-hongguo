'use strict';

const http = require('http');
const fs = require('fs');
const path = require('path');
const { URL } = require('url');
const { browseList } = require('./lib/catalog');
const { fetchEpisodeListFromWeb, fetchPlayUrlFromWeb, resolveSeriesIdInput } = require('./lib/hongguo-web');
const { searchSeries } = require('./lib/search');
const { proxyRequest } = require('./lib/http');

const PORT = Number(process.env.HONGGUO_BRIDGE_PORT || 8765);
const HOST = process.env.HONGGUO_BRIDGE_HOST || '0.0.0.0';
const PUBLIC = path.join(__dirname, 'public');

const playCache = new Map();

function sendJson(res, status, obj) {
  const body = JSON.stringify(obj);
  res.writeHead(status, {
    'Content-Type': 'application/json; charset=utf-8',
    'Cache-Control': 'no-store',
    'Access-Control-Allow-Origin': '*',
  });
  res.end(body);
}

function readBody(req) {
  return new Promise((resolve, reject) => {
    let data = '';
    req.on('data', (chunk) => {
      data += chunk;
      if (data.length > 65536) reject(new Error('body too large'));
    });
    req.on('end', () => resolve(data));
    req.on('error', reject);
  });
}

function serveStatic(req, res, filePath) {
  fs.readFile(filePath, (err, data) => {
    if (err) {
      res.writeHead(404);
      res.end('not found');
      return;
    }
    const ext = path.extname(filePath);
    const types = { '.html': 'text/html; charset=utf-8', '.js': 'application/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8' };
    res.writeHead(200, { 'Content-Type': types[ext] || 'application/octet-stream', 'Cache-Control': 'no-cache' });
    res.end(data);
  });
}

async function handleApi(req, res, url) {
  if (url.pathname === '/api/health') {
    sendJson(res, 200, { ok: true, service: 'hongguo-switch-bridge', port: PORT });
    return;
  }
  if (url.pathname === '/api/browse') {
    const data = await browseList({
      category: url.searchParams.get('category') || 'real-drama',
      page: url.searchParams.get('page') || '1',
    });
    sendJson(res, 200, data);
    return;
  }
  if (url.pathname === '/api/search') {
    const data = await searchSeries(url.searchParams.get('q') || '');
    sendJson(res, 200, data);
    return;
  }
  if (url.pathname === '/api/episodes') {
    try {
      const seriesId = resolveSeriesIdInput(url.searchParams.get('series_id') || url.searchParams.get('id') || '');
      const data = await fetchEpisodeListFromWeb(seriesId);
      sendJson(res, 200, { success: true, data });
    } catch (err) {
      sendJson(res, 400, { success: false, error: err.message });
    }
    return;
  }
  if (url.pathname === '/api/play') {
    const vid = url.searchParams.get('vid');
    const sid = url.searchParams.get('sid') || url.searchParams.get('series_id');
    if (!vid) {
      sendJson(res, 400, { success: false, error: '缺少 vid' });
      return;
    }
    const cacheKey = String(sid || '') + ':' + vid;
    let info = playCache.get(cacheKey);
    if (!info || info.expires < Date.now()) {
      info = await fetchPlayUrlFromWeb(vid, sid);
      if (info) playCache.set(cacheKey, { ...info, expires: Date.now() + 30000 });
    }
    if (!info || !info.url) {
      sendJson(res, 404, { success: false, error: '未取得可播放的官网明文片源（可能锁定或需 App 源，本移植不提供解锁）' });
      return;
    }
    sendJson(res, 200, {
      success: true,
      stream: '/api/stream?vid=' + encodeURIComponent(vid) + (sid ? '&sid=' + encodeURIComponent(sid) : ''),
      source: info.source,
      quality_note: '官网公开页多为 360p 明文 MP4；不提供付费解锁或 CENC 解密。',
    });
    return;
  }
  if (url.pathname === '/api/stream') {
    const vid = url.searchParams.get('vid');
    const sid = url.searchParams.get('sid');
    if (!vid) {
      res.writeHead(400);
      res.end('missing vid');
      return;
    }
    const cacheKey = String(sid || '') + ':' + vid;
    let info = playCache.get(cacheKey);
    if (!info || info.expires < Date.now()) {
      info = await fetchPlayUrlFromWeb(vid, sid);
      if (info) playCache.set(cacheKey, { ...info, expires: Date.now() + 30000 });
    }
    if (!info || !info.url) {
      res.writeHead(404);
      res.end('no playable source');
      return;
    }
    proxyRequest(info.url, req, res);
    return;
  }
  sendJson(res, 404, { success: false, error: 'unknown api' });
}

const server = http.createServer(async (req, res) => {
  try {
    const url = new URL(req.url, 'http://localhost/');
    if (url.pathname.startsWith('/api/')) {
      await handleApi(req, res, url);
      return;
    }
    let file = url.pathname;
    if (file === '/') file = '/index.html';
    const safe = path.normalize(file).replace(/^(\.\.[/\\])+/, '');
    const full = path.join(PUBLIC, safe);
    if (!full.startsWith(PUBLIC)) {
      res.writeHead(403);
      res.end('forbidden');
      return;
    }
    serveStatic(req, res, full);
  } catch (err) {
    sendJson(res, 500, { success: false, error: err.message });
  }
});

server.listen(PORT, HOST, () => {
  console.log('[hongguo-switch-bridge] listening on http://' + HOST + ':' + PORT);
  console.log('Open the Switch WebApplet to http://<this-pc-lan-ip>:' + PORT + '/');
});
