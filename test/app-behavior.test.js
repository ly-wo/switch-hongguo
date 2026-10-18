'use strict';

const assert = require('assert');
const fs = require('fs');
const path = require('path');
const vm = require('vm');

const publicDir = path.join(__dirname, '../bridge/public');

function loadScript(ctx, file) {
  const code = fs.readFileSync(path.join(publicDir, file), 'utf8');
  vm.runInContext(code, ctx, { filename: file });
}

function hasClass(el, name) {
  return (' ' + (el.className || '') + ' ').indexOf(' ' + name + ' ') >= 0;
}

function createDom() {
  const byId = {};
  const app = { offsetParent: {}, children: [] };

  function el(tag, id) {
    const node = {
      tagName: tag.toUpperCase(),
      id: id || '',
      className: '',
      style: {},
      textContent: '',
      innerHTML: '',
      children: [],
      parentNode: null,
      disabled: false,
      offsetParent: app,
      offsetHeight: 0,
      clientWidth: 800,
      clientHeight: 0,
      value: '',
      attributes: {},
      setAttribute(k, v) { this.attributes[k] = v; },
      getAttribute(k) { return this.attributes[k]; },
      removeAttribute() {},
      focus() { global.__focused = this; },
      appendChild(child) {
        child.parentNode = this;
        this.children.push(child);
        return child;
      },
      removeChild(child) {
        const i = this.children.indexOf(child);
        if (i >= 0) this.children.splice(i, 1);
      },
      querySelector(sel) {
        const all = this.querySelectorAll(sel);
        return all.length ? all[0] : null;
      },
      querySelectorAll(sel) {
        const out = [];
        function walk(n) {
          if (!n) return;
          if (sel === '.nav-item' && n.className && n.className.indexOf('nav-item') >= 0) out.push(n);
          if (sel === '.ep-card' && n.className && n.className.indexOf('ep-card') >= 0) out.push(n);
          if (sel === '[data-sid]' && n.getAttribute && n.getAttribute('data-sid')) out.push(n);
          if (sel.indexOf('[data-vid="') >= 0) {
            const m = /\[data-vid="([^"]+)"\]/.exec(sel);
            if (m && n.getAttribute && n.getAttribute('data-vid') === m[1]) out.push(n);
          }
          if (sel.indexOf('[data-sid="') >= 0) {
            const m = /\[data-sid="([^"]+)"\]/.exec(sel);
            if (m && n.getAttribute && n.getAttribute('data-sid') === m[1]) out.push(n);
          }
          for (let i = 0; i < (n.children || []).length; i++) walk(n.children[i]);
        }
        walk(byId.app || app);
        return out;
      },
      onclick: null,
      onkeydown: null,
      click() {
        if (this.onclick) this.onclick({ currentTarget: this, preventDefault() {} });
      },
      firstChild: null,
    };
    if (id) byId[id] = node;
    return node;
  }

  const appEl = el('div', 'app');
  appEl.className = '';
  byId.app = appEl;

  const header = el('header', 'app-header');
  header.offsetHeight = 48;
  appEl.appendChild(header);
  const nav = el('nav', 'main-nav');
  header.appendChild(nav);
  ['browse', 'search', 'history', 'id'].forEach((tab) => {
    const b = el('button', '');
    b.className = 'nav-item';
    b.setAttribute('data-tab', tab);
    nav.appendChild(b);
  });

  const msg = el('p', 'app-message');
  msg.className = 'app-message hidden';
  msg.offsetHeight = 28;
  appEl.appendChild(msg);

  function screen(id) {
    const s = el('section', id);
    s.className = 'screen' + (id === 'screen-browse' ? '' : ' hidden');
    appEl.appendChild(s);
    return s;
  }

  screen('screen-browse');
  el('select', 'category');
  byId.category.value = 'real-drama';
  byId['screen-browse'].appendChild(byId.category);
  byId['screen-browse'].appendChild(el('div', 'browse-grid'));
  byId['screen-browse'].appendChild(el('span', 'page-label'));

  screen('screen-search');
  byId['screen-search'].appendChild(el('input', 'search-q'));
  byId['screen-search'].appendChild(el('div', 'search-grid'));

  screen('screen-history');
  byId['screen-history'].appendChild(el('p', 'history-hint'));
  byId['screen-history'].appendChild(el('div', 'history-grid'));

  screen('screen-id');
  byId['screen-id'].appendChild(el('input', 'series-id'));

  screen('screen-detail');
  byId['screen-detail'].appendChild(el('img', 'detail-cover'));
  byId['screen-detail'].appendChild(el('div', 'detail-cover-fallback'));
  byId['screen-detail'].appendChild(el('h1', 'detail-title'));
  byId['screen-detail'].appendChild(el('p', 'detail-sub'));
  byId['screen-detail'].appendChild(el('button', 'btn-back-list'));
  byId['screen-detail'].appendChild(el('div', 'episode-grid'));

  screen('screen-player');
  const ptop = el('div', 'player-top');
  ptop.offsetHeight = 32;
  byId['screen-player'].appendChild(ptop);
  ptop.appendChild(el('h1', 'player-title'));
  const perr = el('p', 'player-error');
  perr.className = 'player-error hidden';
  byId['screen-player'].appendChild(perr);
  const chrome = el('div', 'player-chrome');
  chrome.offsetHeight = 44;
  byId['screen-player'].appendChild(chrome);
  ['btn-episode-prev', 'btn-episode-next', 'btn-fullscreen-video', 'btn-rotate-video', 'btn-back-player'].forEach((id) => {
    chrome.appendChild(el('button', id));
  });
  const stage = el('div', 'video-stage');
  stage.clientHeight = 200;
  stage.clientWidth = 800;
  byId['screen-player'].appendChild(stage);
  const slot = el('div', 'video-slot');
  stage.appendChild(slot);
  const video = el('video', 'video');
  video.play = () => Promise.resolve();
  video.pause = () => {};
  video.load = () => {};
  slot.appendChild(video);
  const hint = el('p', 'player-hint');
  hint.className = 'player-hint hidden';
  byId['screen-player'].appendChild(hint);

  byId['screen-player'].clientHeight = 600;

  function refreshVisibility() {
    Object.keys(byId).forEach((id) => {
      const n = byId[id];
      if (!n || id.indexOf('screen-') !== 0) return;
      n.offsetParent = hasClass(n, 'hidden') ? null : appEl;
    });
    msg.offsetParent = hasClass(msg, 'hidden') ? null : appEl;
    msg.offsetHeight = hasClass(msg, 'hidden') ? 0 : 28;
  }

  function makeNode(tag) {
    const node = el(tag, '');
    if (tag === 'video') {
      node.play = () => Promise.resolve();
      node.pause = () => {};
      node.load = () => {};
    }
    if (tag === 'img') {
      node.complete = false;
      node.naturalWidth = 0;
      node.onload = null;
      node.onerror = null;
      node.style = { display: 'none' };
    }
    return node;
  }

  return { byId, refreshVisibility, makeNode, appEl };
}

function bootApp() {
  const dom = createDom();
  const xhrQueue = [];

  class MockXHR {
    constructor() {
      this.readyState = 0;
      this.status = 0;
      this.responseText = '{}';
      this._url = '';
    }
    open(_m, url) { this._url = url; }
    send() {
      let item = xhrQueue.find((q) => this._url.indexOf(q.match) >= 0 && !q.used);
      if (!item && this._url.indexOf('/api/browse') >= 0) {
        item = {
          match: '/api/browse',
          body: {
            success: true,
            results: [
              { series_id: '1111111111111111111', series_title: '剧A', episode_count: 1 },
              { series_id: '2222222222222222222', series_title: '剧B', episode_count: 1 },
            ],
            totalPages: 1,
          },
          status: 200,
          used: true,
          hold: false,
        };
      }
      if (!item) throw new Error('unexpected xhr: ' + this._url);
      item.used = true;
      item.req = this;
      if (!item.hold) this._finish(item.status, item.body);
    }
    abort() {}
    _finish(status, body) {
      this.status = status;
      this.responseText = JSON.stringify(body);
      this.readyState = 4;
      if (this.onreadystatechange) this.onreadystatechange();
    }
  }

  function queueXhr(match, body, opts) {
    xhrQueue.push({
      match,
      body,
      status: (opts && opts.status) || 200,
      used: false,
      hold: !!(opts && opts.hold),
      req: null,
    });
  }

  function releaseHeld(match) {
    const item = xhrQueue.find((q) => q.match === match && q.req);
    if (item && item.req) item.req._finish(item.status, item.body);
  }

  const timeouts = [];
  const storage = { _d: {}, getItem(k) { return this._d[k] || null; }, setItem(k, v) { this._d[k] = String(v); } };
  const doc = {
    getElementById(id) { return dom.byId[id] || null; },
    querySelectorAll(sel) { return dom.byId.app.querySelectorAll(sel); },
    createElement(tag) { return dom.makeNode(tag); },
    documentElement: { clientWidth: 800, clientHeight: 600 },
    activeElement: null,
    addEventListener() {},
  };
  const win = {
    console,
    setTimeout(fn, ms) {
      const entry = { fn, ms };
      timeouts.push(entry);
      if (ms === 5000) global.__autoMsgDismiss = entry;
      if (ms === 50) global.__layoutTimer = entry;
      return timeouts.length;
    },
    clearTimeout() {},
    XMLHttpRequest: MockXHR,
    localStorage: storage,
    document: doc,
    innerWidth: 800,
    innerHeight: 600,
    addEventListener() {},
  };
  win.window = win;
  const ctx = vm.createContext(win);

  loadScript(ctx, 'playback-session.js');
  loadScript(ctx, 'episode-focus.js');
  loadScript(ctx, 'user-message.js');
  loadScript(ctx, 'cover-url.js');
  loadScript(ctx, 'watch-history.js');
  loadScript(ctx, 'focus-nav.js');
  loadScript(ctx, 'player-layout.js');
  loadScript(ctx, 'player-immersive.js');

  function flushLayout() {
    if (global.__layoutTimer) {
      global.__layoutTimer.fn();
      global.__layoutTimer = null;
    }
  }

  function flushZeroTimers() {
    timeouts.filter((t) => t.ms === 0).forEach((t) => t.fn());
  }

  function finishBoot() {
    loadScript(ctx, 'app.js');
  }

  return { dom, queueXhr, releaseHeld, flushLayout, flushZeroTimers, finishBoot };
}

function bootAppWith(setupQueue) {
  const boot = bootApp();
  setupQueue(boot.queueXhr);
  boot.finishBoot();
  return boot;
}

(function testShowMessageClearRelayoutsVideo() {
  const { dom, queueXhr, flushLayout } = bootAppWith((queueXhr) => {
  queueXhr('/api/browse', {
    success: true,
    results: [{ series_id: '1111111111111111111', series_title: '剧A', episode_count: 2 }],
    totalPages: 1,
  });
  queueXhr('/api/episodes', {
    success: true,
    data: {
      series_id: '1111111111111111111',
      series_title: '剧A',
      episodes: [{ vid: 'v1', vid_index: 1, web_available: true }],
    },
  });
  queueXhr('/api/play?vid=v1', { success: true, stream: 'http://example.com/v.mp4' });
  });

  dom.byId['browse-grid'].children[0].click();
  dom.byId['episode-grid'].querySelector('[data-vid="v1"]').click();

  dom.byId['video-stage'].clientHeight = 40;
  dom.byId['video'].videoWidth = 1920;
  dom.byId['video'].videoHeight = 1080;
  dom.byId['video'].onloadedmetadata && dom.byId['video'].onloadedmetadata();
  flushLayout();
  const hBase = parseInt(dom.byId['video-slot'].style.height || '0', 10);

  dom.byId['video'].onplaying();
  assert.ok(global.__autoMsgDismiss, 'playing status schedules auto dismiss');
  assert.ok(!hasClass(dom.byId['app-message'], 'hidden'));
  dom.refreshVisibility();
  flushLayout();
  const hWithBanner = parseInt(dom.byId['video-slot'].style.height || '0', 10);

  global.__autoMsgDismiss.fn();
  assert.ok(hasClass(dom.byId['app-message'], 'hidden'));
  dom.refreshVisibility();
  flushLayout();
  const hCleared = parseInt(dom.byId['video-slot'].style.height || '0', 10);

  assert.ok(hBase > 0);
  assert.ok(hWithBanner <= hBase, 'banner reduces usable height');
  assert.ok(hCleared >= hWithBanner, 'clearing status message triggers layout recalc');
})();

(function testLeaveDetailDuringPlayDoesNotBlockNextPlay() {
  const { dom, queueXhr, releaseHeld } = bootAppWith((queueXhr) => {
  queueXhr('/api/browse', {
    success: true,
    results: [
      { series_id: '1111111111111111111', series_title: '剧A', episode_count: 1 },
      { series_id: '2222222222222222222', series_title: '剧B', episode_count: 1 },
    ],
    totalPages: 1,
  });
  queueXhr('/api/episodes', {
    success: true,
    data: {
      series_id: '1111111111111111111',
      series_title: '剧A',
      episodes: [{ vid: 'a1', vid_index: 1, web_available: true }],
    },
  });
  queueXhr('/api/play?vid=a1', { success: false, error: 'old fail' }, { hold: true });
  queueXhr('/api/episodes', {
    success: true,
    data: {
      series_id: '2222222222222222222',
      series_title: '剧B',
      episodes: [{ vid: 'b1', vid_index: 1, web_available: true }],
    },
  });
  queueXhr('/api/play?vid=b1', { success: true, stream: 'http://example.com/b.mp4' });
  queueXhr('/api/browse', {
    success: true,
    results: [
      { series_id: '1111111111111111111', series_title: '剧A', episode_count: 1 },
      { series_id: '2222222222222222222', series_title: '剧B', episode_count: 1 },
    ],
    totalPages: 1,
  });
  });

  const cards = dom.byId['browse-grid'].children;
  cards[0].click();
  dom.byId['episode-grid'].querySelector('[data-vid="a1"]').click();
  dom.byId['btn-back-list'].click();
  assert.ok(!hasClass(dom.byId['screen-browse'], 'hidden'));

  cards[1].click();
  dom.byId['episode-grid'].querySelector('[data-vid="b1"]').click();
  assert.ok(!hasClass(dom.byId['screen-player'], 'hidden'));
  assert.strictEqual(dom.byId['video'].src, 'http://example.com/b.mp4');

  releaseHeld('/api/play?vid=a1');
  assert.strictEqual(dom.byId['video'].src, 'http://example.com/b.mp4');
})();

(function testAllDisabledFocusesBack() {
  const { dom, queueXhr, flushZeroTimers } = bootAppWith((queueXhr) => {
  queueXhr('/api/browse', {
    success: true,
    results: [{ series_id: '3333333333333333333', series_title: '锁剧', episode_count: 2 }],
    totalPages: 1,
  });
  queueXhr('/api/episodes', {
    success: true,
    data: {
      series_id: '3333333333333333333',
      series_title: '锁剧',
      episodes: [
        { vid: 'x1', vid_index: 1, web_available: false },
        { vid: 'x2', vid_index: 2, web_available: false },
      ],
    },
  });
  });

  dom.byId['browse-grid'].children[0].click();
  flushZeroTimers();
  assert.strictEqual(global.__focused, dom.byId['btn-back-list']);
})();

console.log('ok app-behavior');
