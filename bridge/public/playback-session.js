/* ES5 — play request epoch vs active playback token */
(function (global) {
  function createState() {
    return {
      playReqEpoch: 0,
      playReqId: 0,
      playPending: false,
      activePlayToken: 0,
      pendingPlay: null,
    };
  }

  function beginPlayRequest(st) {
    st.playReqId++;
    st.playPending = true;
    st.pendingPlay = { epoch: st.playReqEpoch, id: st.playReqId };
    return st.pendingPlay;
  }

  function cancelPlayRequests(st) {
    st.playReqEpoch++;
    st.playPending = false;
    st.pendingPlay = null;
  }

  function isPlayRequestActive(st, req) {
    if (!req || !st.pendingPlay) return false;
    return req.epoch === st.playReqEpoch && req.id === st.pendingPlay.id &&
      req.id === st.playReqId;
  }

  function abandonPlayRequest(st, req) {
    if (!isPlayRequestActive(st, req)) return false;
    st.playPending = false;
    st.pendingPlay = null;
    return true;
  }

  function commitPlayback(st, req) {
    if (!isPlayRequestActive(st, req)) return 0;
    st.playPending = false;
    st.pendingPlay = null;
    st.activePlayToken++;
    return st.activePlayToken;
  }

  function isActivePlayEvent(st, token) {
    return token > 0 && token === st.activePlayToken;
  }

  function bumpActiveTokenOnStop(st) {
    st.activePlayToken++;
  }

  var api = {
    createState: createState,
    beginPlayRequest: beginPlayRequest,
    cancelPlayRequests: cancelPlayRequests,
    isPlayRequestActive: isPlayRequestActive,
    abandonPlayRequest: abandonPlayRequest,
    commitPlayback: commitPlayback,
    isActivePlayEvent: isActivePlayEvent,
    bumpActiveTokenOnStop: bumpActiveTokenOnStop,
  };
  if (typeof module !== 'undefined' && module.exports) module.exports = api;
  global.PlaybackSession = api;
})(typeof window !== 'undefined' ? window : this);
