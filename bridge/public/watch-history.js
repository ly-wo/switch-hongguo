/* ES5 — localStorage: sid, title, episode only */
(function (global) {
  var KEY = 'hongguo_switch_history_v1';
  var MAX = 24;

  function isValidSid(sid) {
    return /^\d{6,}$/.test(String(sid || '').trim());
  }

  function sanitizeEntry(row) {
    if (!row || row.sid == null) return null;
    var sid = String(row.sid).trim();
    if (!isValidSid(sid)) return null;
    var title = row.title != null ? String(row.title).trim() : '';
    if (!title) title = '剧集 ' + sid;
    var ep = parseInt(row.episode, 10);
    if (!ep || ep < 1) ep = 1;
    return {
      sid: sid,
      title: title.slice(0, 120),
      episode: ep,
    };
  }

  function readAll(storage) {
    try {
      var raw = storage.getItem(KEY);
      if (!raw) return [];
      var list = JSON.parse(raw);
      if (!Array.isArray(list)) return [];
      var out = [];
      for (var i = 0; i < list.length && out.length < MAX; i++) {
        var row = sanitizeEntry(list[i]);
        if (row) out.push(row);
      }
      if (out.length !== list.length) writeAll(storage, out);
      return out;
    } catch (_) {
      try { storage.removeItem(KEY); } catch (e2) { /* ignore */ }
      return [];
    }
  }

  function writeAll(storage, list) {
    try {
      storage.setItem(KEY, JSON.stringify(list));
    } catch (_) { /* ignore quota */ }
  }

  function record(storage, entry) {
    var row = sanitizeEntry(entry);
    if (!row) return readAll(storage);
    var list = readAll(storage);
    var out = [row];
    for (var i = 0; i < list.length; i++) {
      if (String(list[i].sid) === row.sid) continue;
      out.push(list[i]);
      if (out.length >= MAX) break;
    }
    writeAll(storage, out);
    return out;
  }

  var api = { readAll: readAll, record: record, sanitizeEntry: sanitizeEntry, MAX: MAX, KEY: KEY };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.WatchHistory = api;
})(typeof window !== 'undefined' ? window : this);
