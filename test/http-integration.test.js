'use strict';

const assert = require('assert');
const http = require('http');
const net = require('net');
const fs = require('fs');
const path = require('path');
const { spawn } = require('child_process');

const ROOT = path.join(__dirname, '..');
const READY_MS = 45000;
const POLL_MS = 250;

function reservePort() {
  return new Promise((resolve, reject) => {
    const probe = net.createServer();
    probe.once('error', reject);
    probe.listen(0, '127.0.0.1', () => {
      const port = probe.address().port;
      probe.close((err) => (err ? reject(err) : resolve(port)));
    });
  });
}

function isPortFree(port) {
  return new Promise((resolve) => {
    const probe = net.createServer();
    probe.once('error', () => resolve(false));
    probe.listen(port, '127.0.0.1', () => {
      probe.close(() => resolve(true));
    });
  });
}

function getJson(port, urlPath) {
  return new Promise((resolve, reject) => {
    const req = http.get('http://127.0.0.1:' + port + urlPath, { timeout: 60000 }, (res) => {
      let body = '';
      res.on('data', (c) => { body += c; });
      res.on('end', () => {
        try { resolve({ status: res.statusCode, json: JSON.parse(body) }); }
        catch (e) { reject(e); }
      });
    });
    req.on('error', reject);
    req.on('timeout', () => req.destroy(new Error('timeout')));
  });
}

function headOrRange(port, urlPath, range) {
  return new Promise((resolve, reject) => {
    const headers = range ? { Range: range } : {};
    const req = http.request({
      hostname: '127.0.0.1', port, path: urlPath, method: 'GET', headers, timeout: 120000,
    }, (res) => {
      res.resume();
      res.on('end', () => resolve(res.statusCode));
    });
    req.on('error', reject);
    req.on('timeout', () => req.destroy(new Error('timeout')));
    req.end();
  });
}

async function waitForHealth(port) {
  const deadline = Date.now() + READY_MS;
  let lastErr = '';
  while (Date.now() < deadline) {
    try {
      const health = await getJson(port, '/api/health');
      if (health.json && health.json.ok) return;
      lastErr = 'health not ok';
    } catch (e) {
      lastErr = e.message;
    }
    await new Promise((r) => setTimeout(r, POLL_MS));
  }
  throw new Error('bridge not ready on port ' + port + ' within ' + READY_MS + 'ms: ' + lastErr);
}

function stopChild(child) {
  return new Promise((resolve) => {
    if (!child || child.killed) return resolve();
    let settled = false;
    const done = () => {
      if (settled) return;
      settled = true;
      resolve();
    };
    child.once('exit', done);
    try { child.kill(); } catch (_) { done(); }
    setTimeout(done, 3000);
  });
}

async function main() {
  const forced = process.env.HONGGUO_TEST_PORT ? Number(process.env.HONGGUO_TEST_PORT) : 0;
  const port = forced > 0 ? forced : await reservePort();
  if (forced > 0 && !(await isPortFree(forced))) {
    throw new Error('HONGGUO_TEST_PORT ' + forced + ' is already in use; unset it or free the port');
  }

  const env = Object.assign({}, process.env, {
    HONGGUO_BRIDGE_PORT: String(port),
    HONGGUO_BRIDGE_HOST: '127.0.0.1',
  });

  let child = null;
  let log = '';
  try {
    child = spawn(process.execPath, [path.join(ROOT, 'bridge', 'server.js')], {
      cwd: path.join(ROOT, 'bridge'),
      env,
      stdio: ['ignore', 'pipe', 'pipe'],
    });
    child.stdout.on('data', (d) => { log += d; });
    child.stderr.on('data', (d) => { log += d; });

    await waitForHealth(port);

    const browse = await getJson(port, '/api/browse?category=real-drama&page=1');
    assert.strictEqual(browse.json.success, true);
    assert.ok(Array.isArray(browse.json.results));
    if (!browse.json.results.length) throw new Error('browse returned no series');
    const sid = browse.json.results[0].series_id;

    const eps = await getJson(port, '/api/episodes?series_id=' + encodeURIComponent(sid));
    assert.strictEqual(eps.json.success, true);
    assert.ok(eps.json.data.episodes.length > 0);
    const vid = eps.json.data.episodes[0].vid;

    const play = await getJson(port, '/api/play?vid=' + encodeURIComponent(vid) + '&sid=' + encodeURIComponent(sid));
    assert.strictEqual(play.json.success, true, 'play failed: ' + JSON.stringify(play.json));
    assert.ok(play.json.stream);

    const streamStatus = await headOrRange(port, play.json.stream, 'bytes=0-1023');
    assert.ok(streamStatus === 200 || streamStatus === 206, 'stream status ' + streamStatus);

    log += '\nintegration_port=' + port + '\n';
    console.log('ok http-integration browse->episodes->play->stream', streamStatus, 'port', port);
  } finally {
    await stopChild(child);
    try {
      fs.mkdirSync(path.join(ROOT, 'dist'), { recursive: true });
      fs.writeFileSync(path.join(ROOT, 'dist', 'http-integration.log'), log, 'utf8');
    } catch (_) { /* ignore log write errors */ }
  }
}

main().catch((err) => {
  console.error('http-integration FAILED', err);
  process.exit(1);
});
