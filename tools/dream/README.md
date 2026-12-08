# Charade / Dream — real ESCapade captures

All pixels originate in ESCapade's native OpenGL renderer. The capture harness calls Charade RC1's stock component `*_view` APIs, styles the logical cells, uses Charade's ANSI screen presenter, and feeds the emitted byte stream directly to an ESCapade terminal. Offscreen Mesa EGL creates a pbuffer; `glReadPixels` supplies RGB pixels. The exporter only crops and encodes those readbacks. No generated illustrations, HTML imitations or Pillow-rendered text.

- Font: actual bundled ObelMono Regular, OS/2 weight 400, 32 px individual components and 24 px kitchen sink. No font files included.
- Background: #262334 (checked at raw framebuffer corner on every captured frame).
- Dream: #FF6AD5 #C774E8 #AD8CFF #8795E8 #94D0FF. Dark selected-row ink for legibility. Five-stop ANSI cell-level gradient styling is demo-owned, not a new continuous CHARADE-X paint format.
- 389 captured frames, 14 isolated stock component specimens plus one kitchen sink. The help specimen is static; each other specimen has a looping GIF. The kitchen also has lossless APNG, no palette quantization.
- Timing: 100 ms/sample (10 fps), 4 s kitchen sink; GIF duration checked after encoding. Timers, input and selection reset at the loop boundary; progress uses cosine ease-in/out. Not a benchmark of achievable frame rate.
- Native desktop GL 4.5 Mesa 25.0.7 llvmpipe/EGL. No browser or physical-GPU testing in this capture pass.

The example uses the inline reference canvas through the stock view wrappers. All states are scripted for repeatability, not user input replay. This is a component demonstration, not a claim of Bubbles/Bubble Tea behavioral parity. The city population values are fixed demonstration fixtures, not current demographic estimates.

## Reproduce

Build ESCapade with E4 production integration (see [ESCapade](https://github.com/StraylightRunMOO/spiritty/tree/feature/charade-x) and its E4 production integration patch) and Charade RC1, using the default bundled ObelMono Regular and Lite backend. Enable `ESC_BUILD_GL_RENDERER=ON`, `ESC_BUILD_FONTS=ON`, `ESC_FONT_BACKEND=LITE`, `ESC_BUILD_CHX=ON`, and point `ESC_CHX_CHARADE_INCLUDE` at the RC1 include directory. The capture code uses the Charade implementation already linked into the CHX bridge and compiles the stock component implementation once; the guard macros avoid duplicate Charade definitions. It targets this exact build configuration, not a generic installed API.

```sh
# ESC, BUILD and CHARADE point to the source/build checkouts.
cc -std=c11 -O2 -pedantic -Wall -Wextra -Werror \
  -DESC_HAVE_GL -DESC_HAVE_FONTS \
  -I"$CHARADE/include" -I"$ESC/include" capture.c \
  "$BUILD/src/libescapade_core.a" \
  "$BUILD/extensions/charade_x/libescapade_chx.a" \
  -lm -ldl -o capture
mkdir -p frames media
./capture frames
python3 export.py frames media  # Pillow required
# Or capture a single component: ./capture frames table
```

The harness uses Linux libEGL.so.1 with surfaceless EGL, no display server. It is a standalone media tool, not a production API. Captures use actual ANSI colors at cell resolution; future E5 rich effects can add true pixel gradients and glow without simulating them in the media exporter.


Run the commands in this directory. Copy the resulting media into `docs/media/dream/` when refreshing the gallery. See [COMPONENTS.md](../../COMPONENTS.md).
