/* ES5 — in-page immersive (not browser Fullscreen API) */
(function (global) {
  function toggleImmersive(current) {
    return !current;
  }

  function immersiveAfterLeavePlayer() {
    return false;
  }

  function canExitImmersiveWithEsc(view, immersive, textInputActive) {
    return view === 'player' && !!immersive && !textInputActive;
  }

  var api = {
    toggleImmersive: toggleImmersive,
    immersiveAfterLeavePlayer: immersiveAfterLeavePlayer,
    canExitImmersiveWithEsc: canExitImmersiveWithEsc,
  };

  if (typeof module !== 'undefined' && module.exports) {
    module.exports = api;
  }
  global.PlayerImmersive = api;
})(typeof window !== 'undefined' ? window : this);
