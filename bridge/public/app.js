/* ES5 — hongguo-switch bridge UI */
(function () {
  var state = {
    view: 'browse',
    tab: 'browse',
    page: 1,
    totalPages: 1,
    seriesId: '',
    seriesTitle: '',
    seriesCover: '',
    episodes: [],
    currentVid: '',
    currentEpisodeIndex: -1,
    xhrSeq: 0,
    playReqEpoch: 0,
    playReqId: 0,
    activePlayToken: 0,
    pendingPlay: null,
    videoRotation: 0,
    playerImmersive: false,
    playPending: false,
    lastListTab: 'browse',
    lastFocusCardSid: '',
    lastFocusEpisodeVid: '',
    pendingFocusEpisodeNum: 0,
  };

  var layoutTimer = null;
  var msgTimer = null;

  function $(id) { return document.getElementById(id); }

  function addClass(el, name) {
    if (!el || !name) return;
    var c = el.className || '';
    if ((' ' + c + ' ').indexOf(' ' + name + ' ') >= 0) return;
    el.className = c ? c + ' ' + name : name;
  }

  function removeClass(el, name) {
    if (!el || !name) return;
    el.className = (' ' + (el.className || '') + ' ')
      .replace(' ' + name + ' ', ' ')
      .replace(/^\s+|\s+$/g, '');
  }

  function fmtError(raw) {
    return window.UserMessage ? UserMessage.friendlyError(raw) : (raw || '操作失败，请稍后重试');
  }

  function showMessage(text, isError) {
    var el = $('app-message');
    if (!el) return;
    if (isError && text) text = fmtError(text);
    if (!text) {
      addClass(el, 'hidden');
      el.textContent = '';
      removeClass(el, 'is-error');
      notifyPlayerChromeChanged();
      return;
    }
    removeClass(el, 'hidden');
    el.textContent = text;
    if (isError) addClass(el, 'is-error');
    else removeClass(el, 'is-error');
    if (msgTimer) clearTimeout(msgTimer);
    if (!isError) {
      msgTimer = setTimeout(function () {
        if (el.textContent === text) showMessage('');
      }, 5000);
    }
    notifyPlayerChromeChanged();
  }

  function notifyPlayerChromeChanged() {
    if (state.view === 'player') scheduleVideoLayout();
  }

  function setPlayerError(text) {
    var el = $('player-error');
    if (!el) return;
    removeClass(el, 'player-error-overlay');
    if (!text) {
      addClass(el, 'hidden');
      el.textContent = '';
      notifyPlayerChromeChanged();
      return;
    }
    removeClass(el, 'hidden');
    el.textContent = text;
    syncPlayerErrorOverlay();
    notifyPlayerChromeChanged();
  }

  function invalidatePendingRequests() {
    state.xhrSeq++;
  }

  function xhrJson(url, cb) {
    var seq = ++state.xhrSeq;
    var req = new XMLHttpRequest();
    var timer = setTimeout(function () { req.abort(); }, 45000);
    var done = false;
    function finish(status, data) {
      if (done) return;
      done = true;
      clearTimeout(timer);
      cb(status, data, seq);
    }
    req.open('GET', url, true);
    req.onreadystatechange = function () {
      if (req.readyState !== 4) return;
      var data = null;
      try { data = JSON.parse(req.responseText || '{}'); } catch (e) { data = { success: false, error: '数据加载异常' }; }
      finish(req.status, data);
    };
    req.onerror = function () { finish(0, { success: false, error: '网络错误' }); };
    req.ontimeout = function () { finish(0, { success: false, error: '请求超时' }); };
    req.send(null);
    return seq;
  }

  function isStale(seq) {
    return seq !== state.xhrSeq;
  }

  function storage() {
    try { return window.localStorage; } catch (_) { return null; }
  }

  function syncPlayerErrorOverlay() {
    var el = $('player-error');
    if (!el) return;
    var hidden = (' ' + (el.className || '') + ' ').indexOf(' hidden ') >= 0;
    if (!hidden && el.textContent && state.playerImmersive) addClass(el, 'player-error-overlay');
    else removeClass(el, 'player-error-overlay');
  }

  function setPlayerImmersive(on) {
    state.playerImmersive = !!on;
    var app = $('app');
    if (state.playerImmersive) addClass(app, 'app-immersive');
    else {
      removeClass(app, 'app-immersive');
      syncPlayerErrorOverlay();
    }
    updateFullscreenButtonLabel();
    if (state.playerImmersive) syncPlayerErrorOverlay();
    scheduleVideoLayout();
  }

  function resetVideoMedia() {
    var video = $('video');
    video.pause();
    video.removeAttribute('src');
    while (video.firstChild) video.removeChild(video.firstChild);
    video.load();
  }

  function stopPlayer() {
    if (window.PlaybackSession) PlaybackSession.cancelPlayRequests(state);
    else {
      state.playPending = false;
      state.pendingPlay = null;
      state.playReqEpoch++;
    }
    invalidatePendingRequests();
    if (window.PlaybackSession) PlaybackSession.bumpActiveTokenOnStop(state);
    else state.activePlayToken++;
    setPlayerImmersive(false);
    resetVideoMedia();
    setPlayerError('');
    var hint = $('player-hint');
    if (hint) {
      hint.textContent = '';
      addClass(hint, 'hidden');
    }
    state.videoRotation = 0;
    state.currentVid = '';
    state.currentEpisodeIndex = -1;
    updateRotateButtonLabel();
    updateEpisodeNavButtons();
  }

  function viewSize() {
    var w = window.innerWidth || document.documentElement.clientWidth || 0;
    var h = window.innerHeight || document.documentElement.clientHeight || 0;
    return { w: w, h: h };
  }

  function updateRotateButtonLabel() {
    var btn = $('btn-rotate-video');
    if (!btn) return;
    var on = state.videoRotation === 90;
    btn.textContent = on ? '画面旋转：顺时针 90°' : '画面旋转：正常';
    btn.setAttribute('aria-pressed', on ? 'true' : 'false');
  }

  function updateFullscreenButtonLabel() {
    var btn = $('btn-fullscreen-video');
    if (!btn) return;
    var on = state.playerImmersive;
    btn.textContent = on ? '退出全屏' : '全屏观看';
    btn.setAttribute('aria-pressed', on ? 'true' : 'false');
  }

  function togglePlayerImmersive() {
    if (!window.PlayerImmersive) return;
    setPlayerImmersive(PlayerImmersive.toggleImmersive(state.playerImmersive));
  }

  function toggleVideoRotation() {
    state.videoRotation = state.videoRotation === 90 ? 0 : 90;
    updateRotateButtonLabel();
    applyVideoLayout();
  }

  function measureBlockHeight(id) {
    var el = $(id);
    if (!el) return 0;
    var hidden = (' ' + (el.className || '') + ' ').indexOf(' hidden ') >= 0;
    if (hidden || el.offsetParent === null) return 0;
    return el.offsetHeight || 0;
  }

  function getVideoAreaSize() {
    var vs = viewSize();
    var w = vs.w;
    var h = vs.h;
    if (state.view !== 'player') return { w: w, h: h };
    if (state.playerImmersive) return { w: w, h: h };
    var header = $('app-header');
    if (header && header.offsetParent !== null) h -= header.offsetHeight || 0;
    var msg = $('app-message');
    if (msg && (' ' + (msg.className || '') + ' ').indexOf(' hidden ') < 0) {
      h -= msg.offsetHeight || 0;
    }
    var screen = $('screen-player');
    if (screen) {
      var pad = screen.offsetHeight - (screen.clientHeight || 0);
      if (pad > 0) h -= pad;
    }
    h -= measureBlockHeight('player-top');
    h -= measureBlockHeight('player-error');
    h -= measureBlockHeight('player-chrome');
    h -= measureBlockHeight('player-hint');
    if (h < 0) h = 0;
    return { w: w, h: h };
  }

  function applyVideoLayout() {
    if (state.view !== 'player') return;
    var video = $('video');
    var stage = $('video-stage');
    var slot = $('video-slot');
    if (!video || !stage || !slot || !window.PlayerLayout) return;
    var stageW = stage.clientWidth || 0;
    var stageH = stage.clientHeight || 0;
    if (stageH < 80) {
      var area = getVideoAreaSize();
      stageW = area.w > 0 ? area.w : stageW;
      stageH = Math.max(120, area.h);
    }
    var layout = PlayerLayout.layoutPlayerStage({
      viewW: stageW,
      viewH: stageH,
      chromeH: 0,
      videoW: video.videoWidth || 0,
      videoH: video.videoHeight || 0,
      rotationDeg: state.videoRotation,
    });
    slot.style.left = layout.boxLeft + 'px';
    slot.style.top = layout.boxTop + 'px';
    slot.style.width = layout.boxW + 'px';
    slot.style.height = layout.boxH + 'px';
    video.style.margin = '0';
    video.style.position = 'absolute';
    video.style.left = '0';
    video.style.top = '0';
    video.style.transform = '';
    video.style.webkitTransform = '';
    if (layout.rotationDeg === 90 && layout.boxW > 0 && layout.boxH > 0) {
      video.style.width = layout.boxH + 'px';
      video.style.height = layout.boxW + 'px';
      video.style.left = Math.round((layout.boxW - layout.boxH) / 2) + 'px';
      video.style.top = Math.round((layout.boxH - layout.boxW) / 2) + 'px';
      video.style.transform = 'rotate(90deg)';
      video.style.webkitTransform = 'rotate(90deg)';
    } else if (layout.boxW > 0 && layout.boxH > 0) {
      video.style.width = layout.boxW + 'px';
      video.style.height = layout.boxH + 'px';
      video.style.left = '0';
      video.style.top = '0';
    }
  }

  function scheduleVideoLayout() {
    if (layoutTimer) clearTimeout(layoutTimer);
    layoutTimer = setTimeout(function () {
      layoutTimer = null;
      applyVideoLayout();
    }, 50);
  }

  function screenIdForView(view) {
    if (view === 'browse') return 'screen-browse';
    if (view === 'search') return 'screen-search';
    if (view === 'history') return 'screen-history';
    if (view === 'id') return 'screen-id';
    if (view === 'detail') return 'screen-detail';
    if (view === 'player') return 'screen-player';
    return '';
  }

  function cancelDetailPlayIfLeaving(view, opts) {
    if (state.view !== 'detail' || view === 'detail') return;
    if (view === 'player' && opts && opts.keepRequests) return;
    if (window.PlaybackSession) PlaybackSession.cancelPlayRequests(state);
    else {
      state.playPending = false;
      state.pendingPlay = null;
      state.playReqEpoch++;
    }
    invalidatePendingRequests();
  }

  function setView(view, opts) {
    opts = opts || {};
    cancelDetailPlayIfLeaving(view, opts);
    if (view !== state.view && !opts.keepRequests) invalidatePendingRequests();
    if (view !== 'player' && state.view === 'player') stopPlayer();
    state.view = view;
    var screens = ['browse', 'search', 'history', 'id', 'detail', 'player'];
    for (var s = 0; s < screens.length; s++) {
      var el = $(screenIdForView(screens[s]));
      if (!el) continue;
      if (screens[s] === view) removeClass(el, 'hidden');
      else addClass(el, 'hidden');
    }
    refreshNavHighlight();
    if (view === 'player') scheduleVideoLayout();
  }

  function refreshNavHighlight() {
    var tabs = document.querySelectorAll('.nav-item');
    for (var i = 0; i < tabs.length; i++) {
      var tab = tabs[i].getAttribute('data-tab');
      var on = (state.view === tab) || (state.view === 'detail' && tab === state.lastListTab) || (state.view === 'player' && tab === state.lastListTab);
      if (state.view === 'detail' || state.view === 'player') on = tab === state.lastListTab;
      if (on) addClass(tabs[i], 'nav-active');
      else removeClass(tabs[i], 'nav-active');
    }
  }

  function showTab(name) {
    invalidatePendingRequests();
    state.tab = name;
    state.lastListTab = name;
    setView(name);
    if (name === 'browse') loadBrowse();
    if (name === 'history') renderHistory();
  }

  function wireActivate(el, handler) {
    el.onclick = handler;
    el.onkeydown = function (e) {
      var k = e.keyCode || e.which;
      if (k === 13 || k === 32) {
        if (e.preventDefault) e.preventDefault();
        handler(e);
      }
    };
  }

  function safeCover(url) {
    return window.CoverUrl && CoverUrl.isSafeCoverUrl(url) ? url : '';
  }

  function applyCoverImage(imgEl, fallbackEl, url, title) {
    var src = safeCover(url);
    if (!imgEl || !fallbackEl) return;
    fallbackEl.textContent = title || '暂无封面';
    addClass(fallbackEl, 'show');
    imgEl.style.display = 'none';
    imgEl.removeAttribute('src');
    if (!src) return;
    imgEl.onload = function () {
      imgEl.style.display = 'block';
      removeClass(fallbackEl, 'show');
    };
    imgEl.onerror = function () {
      imgEl.style.display = 'none';
      imgEl.removeAttribute('src');
      addClass(fallbackEl, 'show');
    };
    imgEl.alt = title || '';
    imgEl.src = src;
    if (imgEl.complete && imgEl.naturalWidth > 0) {
      imgEl.style.display = 'block';
      removeClass(fallbackEl, 'show');
    }
  }

  function createPosterCard(item, onPick) {
    var card = document.createElement('div');
    card.className = 'poster-card';
    card.setAttribute('tabindex', '0');
    card.setAttribute('role', 'button');
    card.setAttribute('data-sid', item.series_id);
    var wrap = document.createElement('div');
    wrap.className = 'poster-img-wrap';
    var img = document.createElement('img');
    img.className = 'poster-img';
    var fb = document.createElement('div');
    fb.className = 'poster-fallback';
    wrap.appendChild(img);
    wrap.appendChild(fb);
    var title = document.createElement('div');
    title.className = 'poster-title';
    title.textContent = item.series_title || '未命名';
    var meta = document.createElement('div');
    meta.className = 'poster-meta';
    if (item._watchEpisode) {
      meta.textContent = '看至第 ' + item._watchEpisode + ' 集';
    } else {
      meta.textContent = (item.episode_count ? item.episode_count + ' 集' : '剧集');
    }
    card.appendChild(wrap);
    card.appendChild(title);
    card.appendChild(meta);
    applyCoverImage(img, fb, item.cover, item.series_title);
    wireActivate(card, function () {
      state.lastFocusCardSid = item.series_id;
      onPick(item.series_id, item.series_title, item.cover, item);
    });
    return card;
  }

  function renderCardGrid(containerId, items, onPick) {
    var root = $(containerId);
    if (!root) return;
    root.innerHTML = '';
    for (var i = 0; i < items.length; i++) {
      root.appendChild(createPosterCard(items[i], onPick));
    }
    if (state.lastFocusCardSid) {
      var sel = root.querySelector('[data-sid="' + state.lastFocusCardSid + '"]');
      if (sel) sel.focus();
    }
  }

  function findEpisodeIndex(vid) {
    if (window.EpisodeFocus) return EpisodeFocus.findEpisodeIndex(state.episodes, vid);
    for (var i = 0; i < state.episodes.length; i++) {
      if (state.episodes[i].vid === vid) return i;
    }
    return -1;
  }

  function updateEpisodeNavButtons() {
    var prev = $('btn-episode-prev');
    var next = $('btn-episode-next');
    if (!prev || !next) return;
    if (state.playPending) {
      prev.disabled = true;
      next.disabled = true;
      return;
    }
    var i = findEpisodeIndex(state.currentVid);
    var canPrev = false;
    var canNext = false;
    if (i > 0 && state.episodes[i - 1].web_available !== false) canPrev = true;
    if (i >= 0 && i < state.episodes.length - 1 && state.episodes[i + 1].web_available !== false) canNext = true;
    prev.disabled = !canPrev;
    next.disabled = !canNext;
  }

  function loadBrowse() {
    showMessage('正在加载…');
    var cat = $('category').value;
    xhrJson('/api/browse?category=' + encodeURIComponent(cat) + '&page=' + state.page, function (status, data, seq) {
      if (isStale(seq) || state.view !== 'browse') return;
      if (!data || !data.success) {
        showMessage(data && data.error ? data.error : '加载失败', true);
        return;
      }
      if (data.unsupported) {
        showMessage(data.emptyMessage || '该分类暂不支持', true);
        $('browse-grid').innerHTML = '';
        return;
      }
      state.totalPages = data.totalPages || 1;
      $('page-label').textContent = '第 ' + state.page + ' 页 / 共 ' + state.totalPages + ' 页';
      renderCardGrid('browse-grid', data.results || [], openSeriesFromCard);
      showMessage('共 ' + (data.results ? data.results.length : 0) + ' 部');
    });
  }

  function openSeriesFromCard(seriesId, titleHint, cover) {
    openSeries(seriesId, titleHint, cover);
  }

  function renderDetailHero(cover, title, epCount) {
    applyCoverImage($('detail-cover'), $('detail-cover-fallback'), cover || state.seriesCover, title);
    $('detail-title').textContent = title;
    $('detail-sub').textContent = '共 ' + epCount + ' 集';
  }

  function resolveDetailFocusVid() {
    if (window.EpisodeFocus) {
      return EpisodeFocus.resolveFocusEpisodeVid(
        state.episodes,
        state.pendingFocusEpisodeNum,
        state.lastFocusEpisodeVid
      );
    }
    return '';
  }

  function renderEpisodeGrid() {
    var root = $('episode-grid');
    root.innerHTML = '';
    for (var i = 0; i < state.episodes.length; i++) {
      var ep = state.episodes[i];
      var card = document.createElement('button');
      card.type = 'button';
      card.className = 'ep-card';
      if (ep.web_available === false) {
        card.className += ' ep-locked';
        card.disabled = true;
      }
      if (ep.vid === state.lastFocusEpisodeVid) card.className += ' ep-active';
      card.setAttribute('data-vid', ep.vid);
      card.textContent = '第 ' + ep.vid_index + ' 集';
      if (ep.web_available === false) card.title = '该集可能无法播放';
      wireActivate(card, function (ev) {
        var v = ev.currentTarget.getAttribute('data-vid');
        state.lastFocusEpisodeVid = v;
        playEpisode(v);
      });
      root.appendChild(card);
    }
  }

  function focusDetailEpisode() {
    var vid = resolveDetailFocusVid();
    state.pendingFocusEpisodeNum = 0;
    state.lastFocusEpisodeVid = vid;
    renderEpisodeGrid();
    var el = vid ? $('episode-grid').querySelector('[data-vid="' + vid + '"]') : null;
    if (el && !el.disabled) {
      setTimeout(function () { el.focus(); }, 0);
      return;
    }
    var back = $('btn-back-list');
    if (back) setTimeout(function () { back.focus(); }, 0);
  }

  function openSeries(seriesId, titleHint, coverHint, opts) {
    opts = opts || {};
    showMessage('正在加载分集…');
    xhrJson('/api/episodes?series_id=' + encodeURIComponent(seriesId), function (status, data, seq) {
      if (isStale(seq)) return;
      if (!data || !data.success || !data.data) {
        showMessage(data && data.error ? data.error : '无法打开该剧', true);
        return;
      }
      if (String(state.seriesId) !== String(data.data.series_id)) state.lastFocusEpisodeVid = '';
      state.seriesId = data.data.series_id;
      state.seriesTitle = data.data.series_title || titleHint || '';
      state.seriesCover = data.data.cover || coverHint || '';
      state.episodes = data.data.episodes || [];
      if (opts.focusEpisodeNum > 0) state.pendingFocusEpisodeNum = opts.focusEpisodeNum;
      renderDetailHero(state.seriesCover, state.seriesTitle, state.episodes.length);
      setView('detail', { keepRequests: true });
      focusDetailEpisode();
      showMessage('请选择分集');
    });
  }

  function isPlayEvent(token) {
    return window.PlaybackSession
      ? PlaybackSession.isActivePlayEvent(state, token)
      : token === state.activePlayToken;
  }

  function bindVideoEvents(video, token) {
    video.onloadedmetadata = function () {
      if (!isPlayEvent(token)) return;
      scheduleVideoLayout();
    };
    video.onplaying = function () {
      if (!isPlayEvent(token)) return;
      showMessage('正在播放');
      var st = storage();
      if (st && window.WatchHistory && state.currentEpisodeIndex >= 0) {
        WatchHistory.record(st, {
          sid: state.seriesId,
          title: state.seriesTitle,
          episode: state.episodes[state.currentEpisodeIndex].vid_index,
        });
      }
    };
    video.onerror = function () {
      if (!isPlayEvent(token)) return;
      setPlayerError('无法播放该视频');
    };
    video.onwaiting = function () {
      if (!isPlayEvent(token)) return;
      showMessage('缓冲中…');
    };
  }

  function playEpisode(vid) {
    if (state.playPending) return;
    var epIndex = findEpisodeIndex(vid);
    if (epIndex < 0) return;
    if (state.episodes[epIndex].web_available === false) {
      showMessage('该集可能无法播放', true);
      return;
    }
    var playReq = window.PlaybackSession
      ? PlaybackSession.beginPlayRequest(state)
      : null;
    if (!playReq) {
      state.playPending = true;
      playReq = { epoch: state.playReqEpoch, id: ++state.playReqId };
    }
    state.lastFocusEpisodeVid = vid;
    updateEpisodeNavButtons();
    setPlayerError('');
    showMessage('正在准备播放…');
    var hint = $('player-hint');
    if (hint) {
      hint.textContent = '';
      addClass(hint, 'hidden');
      notifyPlayerChromeChanged();
    }
    xhrJson('/api/play?vid=' + encodeURIComponent(vid) + '&sid=' + encodeURIComponent(state.seriesId), function (status, data, seq) {
      if (isStale(seq)) {
        if (window.PlaybackSession) PlaybackSession.abandonPlayRequest(state, playReq);
        return;
      }
      if (window.PlaybackSession && !PlaybackSession.isPlayRequestActive(state, playReq)) return;
      if (!data || !data.success) {
        if (window.PlaybackSession) PlaybackSession.abandonPlayRequest(state, playReq);
        else state.playPending = false;
        updateEpisodeNavButtons();
        var errText = data && data.error ? fmtError(data.error) : '无法播放该集';
        if (state.view === 'player') setPlayerError(errText);
        else showMessage(errText, true);
        return;
      }
      var token = window.PlaybackSession
        ? PlaybackSession.commitPlayback(state, playReq)
        : (++state.activePlayToken);
      if (!token) return;
      state.currentVid = vid;
      state.currentEpisodeIndex = epIndex;
      var video = $('video');
      resetVideoMedia();
      video.src = data.stream;
      if (hint && data.quality_note) {
        var qn = window.UserMessage ? UserMessage.friendlyQualityNote(data.quality_note) : data.quality_note;
        hint.textContent = qn;
        removeClass(hint, 'hidden');
      }
      $('player-title').textContent = state.seriesTitle + ' · 第 ' + state.episodes[epIndex].vid_index + ' 集';
      bindVideoEvents(video, token);
      setView('player', { keepRequests: true });
      updateEpisodeNavButtons();
      updateRotateButtonLabel();
      updateFullscreenButtonLabel();
      notifyPlayerChromeChanged();
      var p;
      try { p = video.play(); } catch (e) { p = null; }
      if (p && typeof p.then === 'function') {
        p.catch(function () {
          if (!isPlayEvent(token)) return;
          setPlayerError('请点击播放器上的播放按钮开始');
        });
      }
    });
  }

  function playAdjacent(delta) {
    if (state.playPending) return;
    var i = findEpisodeIndex(state.currentVid);
    var j = i + delta;
    if (j < 0 || j >= state.episodes.length) return;
    if (state.episodes[j].web_available === false) return;
    playEpisode(state.episodes[j].vid);
  }

  function doSearch() {
    var q = $('search-q').value;
    showMessage('正在搜索…');
    xhrJson('/api/search?q=' + encodeURIComponent(q), function (status, data, seq) {
      if (isStale(seq) || state.view !== 'search') return;
      if (!data || !data.success) {
        showMessage(data && data.error ? data.error : '搜索失败', true);
        return;
      }
      renderCardGrid('search-grid', data.results || [], openSeriesFromCard);
      showMessage(data.results && data.results.length ? ('找到 ' + data.results.length + ' 部') : (data.note || '无结果'));
    });
  }

  function renderHistory() {
    var st = storage();
    var list = st && window.WatchHistory ? WatchHistory.readAll(st) : [];
    var hint = $('history-hint');
    if (!list.length) {
      if (hint) hint.textContent = '暂无观看记录。播放剧集后会自动记录。';
      $('history-grid').innerHTML = '';
      return;
    }
    if (hint) hint.textContent = '以下为本机观看记录，点击可打开该剧。';
    var items = [];
    for (var i = 0; i < list.length; i++) {
      items.push({
        series_id: list[i].sid,
        series_title: list[i].title,
        episode_count: 0,
        cover: '',
        _watchEpisode: list[i].episode,
      });
    }
    renderCardGrid('history-grid', items, function (sid, title, cover, item) {
      var epNum = item && item._watchEpisode ? item._watchEpisode : 0;
      state.lastListTab = 'history';
      openSeries(sid, title, cover, { focusEpisodeNum: epNum });
    });
  }

  function openById() {
    var raw = $('series-id').value;
    xhrJson('/api/episodes?series_id=' + encodeURIComponent(raw), function (status, data, seq) {
      if (isStale(seq) || state.view !== 'id') return;
      if (!data || !data.success) {
        showMessage(data && data.error ? data.error : '无效的剧集 ID', true);
        return;
      }
      state.lastListTab = 'id';
      openSeries(data.data.series_id, data.data.series_title, data.data.cover);
    });
  }

  function backFromPlayer() {
    stopPlayer();
    setView('detail');
    showMessage('');
    focusDetailEpisode();
  }

  function backFromDetail() {
    var tab = state.lastListTab;
    setView(tab);
    showMessage('');
    if (tab === 'browse') loadBrowse();
    else if (tab === 'history') renderHistory();
    else if (tab === 'search') {
      /* grid kept; restore card focus */
      var g = $('search-grid');
      if (g && state.lastFocusCardSid) {
        var c = g.querySelector('[data-sid="' + state.lastFocusCardSid + '"]');
        if (c) setTimeout(function () { c.focus(); }, 0);
      }
    }
  }

  function handleEsc() {
    if (state.view === 'player' && state.playerImmersive) {
      setPlayerImmersive(false);
      return true;
    }
    if (state.view === 'player') {
      backFromPlayer();
      return true;
    }
    if (state.view === 'detail') {
      backFromDetail();
      return true;
    }
    return false;
  }

  function focusNavigationRoot() {
    return $('app');
  }

  document.addEventListener('keydown', function (e) {
    var k = e.keyCode || e.which;
    if (window.FocusNav && FocusNav.isNativeTypingTarget(document.activeElement)) return;
    if (k === 27) {
      if (handleEsc()) {
        if (e.preventDefault) e.preventDefault();
      }
      return;
    }
    if (!window.FocusNav) return;
    var dir = FocusNav.directionFromKey(k);
    if (!dir) return;
    var root = focusNavigationRoot();
    if (FocusNav.moveFocusInRoot(root, dir, document.activeElement)) {
      if (e.preventDefault) e.preventDefault();
    }
  });

  function bindButton(id, fn) {
    var el = $(id);
    if (!el) return;
    wireActivate(el, fn);
  }

  var navItems = document.querySelectorAll('.nav-item');
  for (var t = 0; t < navItems.length; t++) {
    wireActivate(navItems[t], function (ev) {
      showTab(ev.currentTarget.getAttribute('data-tab'));
    });
  }

  bindButton('btn-refresh', function () { loadBrowse(); });
  bindButton('page-prev', function () { if (state.page > 1) { state.page--; loadBrowse(); } });
  bindButton('page-next', function () { if (state.page < state.totalPages) { state.page++; loadBrowse(); } });
  bindButton('btn-search', doSearch);
  bindButton('btn-open-id', openById);
  bindButton('btn-back-player', backFromPlayer);
  bindButton('btn-back-list', backFromDetail);
  bindButton('btn-rotate-video', toggleVideoRotation);
  bindButton('btn-fullscreen-video', togglePlayerImmersive);
  bindButton('btn-episode-prev', function () { playAdjacent(-1); });
  bindButton('btn-episode-next', function () { playAdjacent(1); });
  updateRotateButtonLabel();
  updateFullscreenButtonLabel();

  if (window.addEventListener) {
    window.addEventListener('resize', scheduleVideoLayout, false);
    window.addEventListener('orientationchange', scheduleVideoLayout, false);
  }

  showTab('browse');
})();
