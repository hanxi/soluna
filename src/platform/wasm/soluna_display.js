// The host may pace Sokol frames and select a render scale per app. Retain
// Emscripten's main-thread proxy for the pixel ratio, including on resize.
addToLibrary({
  emscripten_request_animation_frame_loop: (cb, userData) => {
    const request = Module['solunaRequestFrame'] || requestAnimationFrame;
    function tick(time) {
      if ({{{ makeDynCall('idp', 'cb') }}}(time, userData)) request(tick);
    }
    return request(tick);
  },

  emscripten_get_device_pixel_ratio: () => {
    const getRatio = Module['solunaGetPixelRatio'];
    const ratio = getRatio && getRatio();
    return Number.isFinite(ratio) && ratio > 0 ? ratio : globalThis.devicePixelRatio || 1;
  },
});
