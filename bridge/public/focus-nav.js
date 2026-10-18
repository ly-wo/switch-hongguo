/* ES5 — spatial focus using element geometry (row/column beam first) */
(function (global) {
  var KEY_CODES = { left: 37, up: 38, right: 39, down: 40 };

  function directionFromKey(keyCode) {
    if (keyCode === 37) return 'left';
    if (keyCode === 38) return 'up';
    if (keyCode === 39) return 'right';
    if (keyCode === 40) return 'down';
    return '';
  }

  function rectOf(el) {
    if (!el || !el.getBoundingClientRect) return null;
    var r = el.getBoundingClientRect();
    return { left: r.left, top: r.top, width: r.width, height: r.height };
  }

  function rectBottom(r) { return r.top + r.height; }
  function rectRight(r) { return r.left + r.width; }

  function overlap1D(a0, a1, b0, b1) {
    return Math.max(0, Math.min(a1, b1) - Math.max(a0, b0));
  }

  function overlapY(a, b) {
    return overlap1D(a.top, rectBottom(a), b.top, rectBottom(b));
  }

  function overlapX(a, b) {
    return overlap1D(a.left, rectRight(a), b.left, rectRight(b));
  }

  function center(r) {
    return { x: r.left + r.width / 2, y: r.top + r.height / 2 };
  }

  function inDirection(cur, r, direction) {
    var c = center(cur);
    var o = center(r);
    if (direction === 'left') return o.x < c.x - 2;
    if (direction === 'right') return o.x > c.x + 2;
    if (direction === 'up') return o.y < c.y - 2;
    if (direction === 'down') return o.y > c.y + 2;
    return false;
  }

  function hasBeam(cur, r, direction) {
    if (direction === 'left' || direction === 'right') {
      return overlapY(cur, r) > 0;
    }
    return overlapX(cur, r) > 0;
  }

  function pickSpatial(currentRect, items, direction) {
    if (!currentRect || !items || !items.length || !direction) return -1;
    var beam = [];
    var fallback = [];
    for (var i = 0; i < items.length; i++) {
      var r = items[i];
      if (!r || r.width < 1 || r.height < 1) continue;
      if (!inDirection(currentRect, r, direction)) continue;
      if (hasBeam(currentRect, r, direction)) beam.push(i);
      else fallback.push(i);
    }
    var pool = beam.length ? beam : fallback;
    if (!pool.length) return -1;
    var c = center(currentRect);
    var best = -1;
    var bestScore = Infinity;
    for (var j = 0; j < pool.length; j++) {
      var idx = pool[j];
      var r = items[idx];
      var o = center(r);
      var dx = Math.abs(o.x - c.x);
      var dy = Math.abs(o.y - c.y);
      var primary;
      var secondary;
      if (direction === 'left' || direction === 'right') {
        primary = Math.abs((direction === 'right' ? r.left : rectRight(r)) -
          (direction === 'right' ? rectRight(currentRect) : currentRect.left));
        secondary = dy;
      } else {
        primary = Math.abs((direction === 'down' ? r.top : rectBottom(r)) -
          (direction === 'down' ? rectBottom(currentRect) : currentRect.top));
        secondary = dx;
      }
      var beamBonus = beam.length && hasBeam(currentRect, r, direction) ? 0 : 1000000;
      var score = beamBonus + primary * 10 + secondary;
      if (score < bestScore) {
        bestScore = score;
        best = idx;
      }
    }
    return best;
  }

  function isNativeTypingTarget(el) {
    if (!el || !el.tagName) return false;
    var t = el.tagName;
    if (t === 'INPUT' || t === 'TEXTAREA' || t === 'SELECT') return true;
    if (t === 'VIDEO') return true;
    return false;
  }

  function hasHiddenAncestor(el) {
    var p = el;
    while (p && p !== document.body && p !== document.documentElement) {
      if (p.className && (' ' + p.className + ' ').indexOf(' hidden ') >= 0) return true;
      if (p.getAttribute && p.getAttribute('aria-hidden') === 'true') return true;
      p = p.parentNode;
    }
    return false;
  }

  function isFocusableElement(el) {
    if (!el || el.disabled || el.getAttribute('aria-disabled') === 'true') return false;
    if (hasHiddenAncestor(el)) return false;
    if (typeof window !== 'undefined' && window.getComputedStyle) {
      var st = window.getComputedStyle(el);
      if (st.display === 'none' || st.visibility === 'hidden') return false;
    }
    var r = rectOf(el);
    if (!r || r.width < 1 || r.height < 1) return false;
    if (el.tabIndex < 0) {
      var tag = el.tagName;
      if (tag !== 'A' && tag !== 'BUTTON' && tag !== 'INPUT' && tag !== 'SELECT' && tag !== 'TEXTAREA') {
        if (!el.getAttribute || el.getAttribute('tabindex') === null) return false;
      }
    }
    return true;
  }

  function collectFocusables(root) {
    var out = [];
    if (!root) return out;
    var nodes = root.querySelectorAll(
      'button, a[href], input, select, textarea, [tabindex]'
    );
    for (var i = 0; i < nodes.length; i++) {
      if (isFocusableElement(nodes[i])) out.push(nodes[i]);
    }
    return out;
  }

  function moveFocusInRoot(root, direction, currentEl) {
    var list = collectFocusables(root);
    if (!list.length) return false;
    var cur = currentEl;
    var curRect = rectOf(cur);
    if (!curRect || !isFocusableElement(cur)) {
      list[0].focus();
      return true;
    }
    var rects = [];
    var map = [];
    for (var j = 0; j < list.length; j++) {
      if (list[j] === cur) continue;
      var rr = rectOf(list[j]);
      if (!rr || rr.width < 1 || rr.height < 1) continue;
      rects.push(rr);
      map.push(j);
    }
    var pick = pickSpatial(curRect, rects, direction);
    if (pick < 0) return false;
    list[map[pick]].focus();
    return true;
  }

  var api = {
    KEY_CODES: KEY_CODES,
    directionFromKey: directionFromKey,
    pickSpatial: pickSpatial,
    overlapY: overlapY,
    isNativeTypingTarget: isNativeTypingTarget,
    isFocusableElement: isFocusableElement,
    collectFocusables: collectFocusables,
    moveFocusInRoot: moveFocusInRoot,
    rectOf: rectOf,
  };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.FocusNav = api;
})(typeof window !== 'undefined' ? window : this);
