/* ES5 — pick focusable episode vid in current list */
(function (global) {
  function findEpisodeIndex(episodes, vid) {
    if (!episodes || !vid) return -1;
    for (var i = 0; i < episodes.length; i++) {
      if (String(episodes[i].vid) === String(vid)) return i;
    }
    return -1;
  }

  function isFocusable(episodes, vid) {
    var i = findEpisodeIndex(episodes, vid);
    if (i < 0) return false;
    return episodes[i].web_available !== false;
  }

  function vidForEpisodeIndex(episodes, num) {
    if (!episodes || num < 1) return '';
    for (var i = 0; i < episodes.length; i++) {
      if (episodes[i].vid_index === num) return String(episodes[i].vid);
    }
    return '';
  }

  function firstPlayableVid(episodes) {
    if (!episodes) return '';
    for (var i = 0; i < episodes.length; i++) {
      if (episodes[i].web_available !== false) return String(episodes[i].vid);
    }
    return '';
  }

  function resolveFocusEpisodeVid(episodes, pendingEpisodeNum, lastVid) {
    var vid = '';
    if (pendingEpisodeNum > 0) {
      vid = vidForEpisodeIndex(episodes, pendingEpisodeNum);
      if (!isFocusable(episodes, vid)) vid = '';
    }
    if (!vid && lastVid && isFocusable(episodes, lastVid)) vid = String(lastVid);
    if (!vid) vid = firstPlayableVid(episodes);
    return vid;
  }

  var api = {
    findEpisodeIndex: findEpisodeIndex,
    isFocusable: isFocusable,
    vidForEpisodeIndex: vidForEpisodeIndex,
    firstPlayableVid: firstPlayableVid,
    resolveFocusEpisodeVid: resolveFocusEpisodeVid,
  };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.EpisodeFocus = api;
})(typeof window !== 'undefined' ? window : this);
