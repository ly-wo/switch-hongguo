/* ES5 — map technical API errors to user-facing Chinese */
(function (global) {
  function friendlyError(raw) {
    var msg = raw == null ? '' : String(raw);
    if (!msg.trim()) return '操作失败，请稍后重试';
    var lower = msg.toLowerCase();
    if (lower.indexOf('fetch failed') >= 0 || lower.indexOf('network') >= 0 || msg.indexOf('网络') >= 0) {
      return '网络连接失败，请检查网络或代理后重试';
    }
    if (lower.indexOf('timeout') >= 0 || msg.indexOf('超时') >= 0) {
      return '请求超时，请稍后重试';
    }
    if (msg.indexOf('json') >= 0 || msg.indexOf('解析') >= 0) {
      return '数据加载异常，请稍后重试';
    }
    if (msg.indexOf('cenc') >= 0 || lower.indexOf('decrypt') >= 0) {
      return '该片源需要客户端解密，当前版本无法播放';
    }
    if (msg.indexOf('未取得') >= 0 || msg.indexOf('无法播放') >= 0 || msg.indexOf('锁定') >= 0) {
      return '该集暂时无法播放，请换一集或稍后再试';
    }
    if (msg.indexOf('无效') >= 0 || msg.indexOf('缺少') >= 0) {
      return '未找到该剧集，请检查 ID 或换用搜索';
    }
    if (msg.indexOf('不支持') >= 0 || msg.indexOf('暂未') >= 0) {
      return msg;
    }
    if (msg.length > 80) return '加载失败，请稍后重试';
    return msg;
  }

  function friendlyQualityNote(note) {
    var t = note == null ? '' : String(note);
    if (!t) return '';
    if (t.indexOf('360p') >= 0 || t.indexOf('CENC') >= 0 || t.indexOf('解密') >= 0) {
      return '画质以平台公开片源为准';
    }
    return t.length > 60 ? '画质以平台公开片源为准' : t;
  }

  var api = { friendlyError: friendlyError, friendlyQualityNote: friendlyQualityNote };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.UserMessage = api;
})(typeof window !== 'undefined' ? window : this);
