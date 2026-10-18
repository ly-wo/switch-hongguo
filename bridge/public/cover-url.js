/* ES5 — only allow https cover URLs from API */
(function (global) {
  function isSafeCoverUrl(url) {
    if (!url || typeof url !== 'string') return false;
    var u = url.trim();
    if (u.indexOf('https://') !== 0) return false;
    if (u.indexOf('"') >= 0 || u.indexOf("'") >= 0 || u.indexOf('<') >= 0) return false;
    return true;
  }

  var api = { isSafeCoverUrl: isSafeCoverUrl };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.CoverUrl = api;
})(typeof window !== 'undefined' ? window : this);
