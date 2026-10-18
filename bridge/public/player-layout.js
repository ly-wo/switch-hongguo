/* ES5 — letterbox fit + optional 90° clockwise display rotation (pure math) */
(function (global) {
  function normalizeRotation(deg) {
    return deg === 90 ? 90 : 0;
  }

  function effectiveAspect(videoW, videoH, rotationDeg) {
    var vw = videoW > 0 ? videoW : 16;
    var vh = videoH > 0 ? videoH : 9;
    if (normalizeRotation(rotationDeg) === 90) {
      return vh / vw;
    }
    return vw / vh;
  }

  function fitLetterbox(containerW, containerH, contentAspect) {
    var cw = containerW > 0 ? containerW : 0;
    var ch = containerH > 0 ? containerH : 0;
    if (cw <= 0 || ch <= 0 || contentAspect <= 0) {
      return { w: 0, h: 0, left: 0, top: 0 };
    }
    var containerAspect = cw / ch;
    var w;
    var h;
    if (containerAspect > contentAspect) {
      h = ch;
      w = Math.round(h * contentAspect);
    } else {
      w = cw;
      h = Math.round(w / contentAspect);
    }
    return {
      w: w,
      h: h,
      left: Math.round((cw - w) / 2),
      top: Math.round((ch - h) / 2),
    };
  }

  function layoutPlayerStage(opts) {
    opts = opts || {};
    var viewW = opts.viewW > 0 ? opts.viewW : 0;
    var viewH = opts.viewH > 0 ? opts.viewH : 0;
    var chromeH = opts.chromeH > 0 ? opts.chromeH : 0;
    var rotationDeg = normalizeRotation(opts.rotationDeg);
    var stageH = viewH - chromeH;
    if (stageH < 0) stageH = 0;
    var aspect = effectiveAspect(opts.videoW, opts.videoH, rotationDeg);
    var box = fitLetterbox(viewW, stageH, aspect);
    return {
      stageHeight: stageH,
      boxW: box.w,
      boxH: box.h,
      boxLeft: box.left,
      boxTop: box.top,
      rotationDeg: rotationDeg,
    };
  }

  var api = {
    normalizeRotation: normalizeRotation,
    effectiveAspect: effectiveAspect,
    fitLetterbox: fitLetterbox,
    layoutPlayerStage: layoutPlayerStage,
  };

  if (typeof module !== 'undefined' && module.exports) {
    module.exports = api;
  }
  global.PlayerLayout = api;
})(typeof window !== 'undefined' ? window : this);
