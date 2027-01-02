// Each Emscripten pthread has an independent 2D context. Allocate its backing
// store before entering the render loop: a worker's first Canvas allocation
// can otherwise wait on a browser main thread already waiting for that worker.
mergeInto(LibraryManager.library, {
  $solunaSystemFont__postset: 'solunaSystemFont.init();',
  $solunaSystemFont: {
    ctx: null,
    init: function () {
      if (typeof OffscreenCanvas === 'undefined') return;
      try {
        var ctx = new OffscreenCanvas(64, 64).getContext('2d', {willReadFrequently: true});
        ctx.font = '48px system-ui, sans-serif';
        ctx.fillText('M', 8, 50);
        ctx.getImageData(0, 0, 64, 64);
        this.ctx = ctx;
      } catch (e) {
        // Applications can still import a TrueType font.
      }
    },
  },
  soluna_font_available__deps: ['$solunaSystemFont'],
  soluna_font_available__sig: 'i',
  soluna_font_available: function () {
    return solunaSystemFont.ctx !== null;
  },
  soluna_font_advance__deps: ['$solunaSystemFont'],
  soluna_font_advance__sig: 'ii',
  soluna_font_advance: function (cp) {
    var text = String.fromCodePoint(cp);
    return Math.min(48, Math.round(solunaSystemFont.ctx.measureText(text).width));
  },
  soluna_font_mask__deps: ['$solunaSystemFont'],
  soluna_font_mask__sig: 'vii',
  soluna_font_mask: function (cp, dst) {
    var ctx = solunaSystemFont.ctx;
    ctx.clearRect(0, 0, 64, 64);
    ctx.fillText(String.fromCodePoint(cp), 8, 50, 48);
    var rgba = ctx.getImageData(0, 0, 64, 64).data;
    var heap = HEAPU8;
    // The image distance transform expects black ink on white.
    for (var i = 0; i < 64 * 64; ++i) heap[dst + i] = 255 - rgba[i * 4 + 3];
  },
});
