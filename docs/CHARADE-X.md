# CHARADE-X 1 — experimental presentation protocol

Status: v0.1.0 P5 development candidate. Not a registered terminal standard. The number 777 is a provisional, negotiated namespace, not an assigned CSI/DCS identifier. The wire version is 1, independent of the library's package version. Breaking changes remain possible before publication.

## 1. Session and threat model

The host selects conventional ANSI unless both endpoints explicitly agree to CHARADE-X over an authenticated, ordered, reliable transport. Exchange the 32-byte offers below out of band, compute the intersection and confirm the mode and limits on both sides before any presentation bytes. No automatic terminal probing, in-band downgrade, or midstream mode switching. Authentication, TLS, QUIC stream framing, input-event transport and fallback selection are host responsibilities. Do not route arbitrary MUD text or untrusted application bytes to the protocol parser. CHARADE-X is a data protocol, not a scripting/shader interface.

For a conventional terminal emit the existing compact ANSI renderer, including the base SGR fallback styles. An X stream is dedicated presentation traffic, **not** a general ANSI stream. Even the DCS form is not an ANSI demultiplexer. Never send it to an unnegotiated terminal, tmux, or intermediary and assume it will be safe or supported. ECMA-48 defines DCS/ST control-string framing and private-use ranges, not a reservation of our namespace. See https://ecma-international.org/publications-and-standards/standards/ecma-48/ and https://invisible-island.net/xterm/ctlseqs/ctlseqs.html.

The receiver is single-threaded and fail-closed. A malformed, unsupported, out-of-bounds or over-budget record poisons the stream, discards its uncommitted transaction and preserves the last committed image. The host closes/reconnects and negotiates a fresh session. It never scans for magic bytes inside corrupt input. At EOF call `charade_x_finish`; a partial record or open frame is an error. There is no cryptographic integrity or message authentication inside the protocol; use transport integrity. Host must impose idle/transaction timeouts, total bandwidth and resource quotas appropriate to the connection. No unbounded shader code, path names, clipboard access, URLs or executable data are allowed by v1.

## 2. Negotiation

All multibyte integers are unsigned little endian unless specified. Bytes are octets. No native C structure layout, padding, pointer, floating point or host endianness is transmitted.

Offer: exactly 32 bytes.

| Offset | Size | Field |
|---:|---:|---|
|0|4|`43 48 58 01` (`CHX` and version byte 1)|
|4|4|feature bits|
|8|4|max logical cells|
|12|4|max decoded bytes per transaction, including record headers|
|16|2|max styles|
|18|2|max pooled glyphs|
|20|2|max paints|
|22|2|max record payload, 64..4096|
|24|2|max width in cells|
|26|2|max height in cells|
|28|1|max pooled glyph UTF-8 bytes, 1..255|
|29|3|reserved, zero|

Feature bits: `0x01` gradients, `0x02` effects, `0x04` transforms, `0x08` animation descriptors, `0x10` repeated-cell runs, `0x20` DCS envelope, `0x40` binary stream, `0x80` private CSI commit/abort (DCS only). P5 adds optional `0x100` shared-style ASCII RUN and `0x200` FILL_RECT. `CHARADE_X_FEATURES` is the original P4 mask (0xff); `CHARADE_X_FEATURES_P5` includes the two extensions (0x3ff). Unknown bits are rejected; a P4 implementation rejects offers with new bits, so use a P4-only offer unless the host knows both endpoints understand P5 offers. Negotiation is not automatic downgrade. Counts/dimensions/styles must be nonzero except pooled glyph and paint capacities may be zero. Frame byte limit >=64. The receiver must advertise a glyph limit not exceeding its local `CHARADE_CELL_TEXT_CAP`. The version assumes the same Charade Unicode width/cluster policy on both peers; comprehensive width-policy fingerprint negotiation remains a release gate.

`charade_x_negotiate` intersects features and takes minima of numeric limits; absence of any common framing mode is unsupported. Choose one common framing mode explicitly. Neither a successful negotiation nor these minima guarantee a particular keyframe will fit: the sender checks every record and transaction, with explicit capacity failure. Hosts should size output and frame limits for worst-case content or choose a smaller canvas. A transaction has at most `max_cells` cumulative cell writes (including repeated runs), and at most `max_frame` decoded bytes. This limits repeat amplification. Do not treat remote limits as permission to allocate without applying local budgets.

## 3. Record encodings

Canonical binary record: `opcode:u8 | payload_length:u16 | payload[payload_length]`. Records may be split or coalesced arbitrarily by transport. No record length exceeds the negotiated max. A frame is a series of records, not necessarily one transport packet.

DCS envelope: `ESC P >777;1~` followed by lowercase hexadecimal encoding of the entire canonical binary record (header included), followed by `ESC \` (ST, one backslash byte). No whitespace, C1 controls, uppercase hex, BEL terminator, nested sequences or other text. One record per envelope. Hex is intentionally straightforward and terminal-safe as printable data; binary is preferred on the dedicated QUIC/WebSocket channel.

If `0x80` is negotiated, the following private CSI shortcuts are legal in DCS mode:

- `ESC [ >777;1;SEQ~`: commit transaction `SEQ`.
- `ESC [ >777;2;SEQ~`: abort transaction `SEQ`.

`SEQ` is canonical unsigned decimal, 1..4294967295, no leading zero, at most ten digits. These are exactly equivalent to canonical COMMIT/ABORT records and count as seven decoded transaction bytes each. The DCS encoding of COMMIT/ABORT also remains legal. Other private CSI/SGR operations (e.g. mixed-stream style selection) are not implemented and must not be emitted. Standard SGR remains unchanged in conventional ANSI mode. The dedicated stream has no current ANSI rendition state: each cell carries its own style ID.

## 4. Transactions and resources

| Opcode | Name | Payload |
|---:|---|---|
|1|BEGIN|epoch:u32, seq:u32, width:u16, height:u16 (12 B)|
|2|STYLE|id:u16, style descriptor (43 B)|
|3|GLYPH|id:u16, width:u8, byte length:u8, UTF-8 bytes|
|4|PAINT|id:u16, paint descriptor (37 B)|
|5|RUN|x:u16, y:u16, count:u16, mode:u8, cell(s)|
|6|CURSOR|x:u16, y:u16, visible:u8, shape:u8 (6 B)|
|7|COMMIT|seq:u32|
|8|ABORT|seq:u32|
|9|FILL_RECT|x:u16, y:u16, width:u16, height:u16, one narrow token (16 B); optional 0x200|

State machine: initially epoch=seq=0, no committed image. BEGIN requires seq=last_committed_seq+1 and epoch equal to current epoch or current+1 (first epoch must be 1). Same-epoch dimensions must match. A new epoch starts with empty resource tables, hidden cursor and uninitialized grid; it must define all referenced resources and cover the entire grid before commit. A same-epoch frame begins with the previous committed image and cursor. No nested BEGIN. All other opcodes require an open transaction. IDs are zero-based, contiguous append-only within each resource type and epoch; define paints before any referencing style and styles/glyphs before runs referencing them. No redefinition or recycling. All coordinates are zero-based; dimensions are positive and bounded by the offer. Runs never cross a row.

COMMIT checks seq, validates all logical tokens and wide pairs, and publishes grid, cursor, dimensions, resource counts and epoch together. ABORT checks seq and abandons all staged data; the same sequence may be retried. Unknown opcodes are fatal, not skipped. Sequence/epoch overflow requires a fresh session. Pointer visibility is only atomic in the single-threaded sense; no concurrent readers or callbacks. The receiver uses two grids and two resource banks; same-epoch definitions append beyond the committed prefix and a reset writes the inactive resource bank. Borrowed grid/resource pointers expire at the next successful commit or session reset; never cache an ID across an epoch. In particular, successful writer submission is not a receiver ACK. Resource ACK, replay/reconnect continuation and retirement tied to remote acknowledgements remain future protocol work.

### Cell token (8 B)

`glyph:u32, style:u16, width:u8, flags:u8`. Bit 31 of glyph is the pooled-glyph tag; low 31 bits index a previously defined glyph. Otherwise glyph is a printable Unicode scalar, not a UTF-8 encoding. Width is 1 or 2 for an owner, 0 for continuation. Flags 0=owner, 1=continuation, all others rejected. Continuations have zero glyph, same style as preceding width-2 owner; owner must have exactly one such following cell. Transparency is a layer concept, not a final logical framebuffer token. GLYPH validates the complete bounded UTF-8 cluster with Charade's policy, rejects controls and invalid widths. Mode 0 RUN has count literal tokens, mode 1 one repeated token and requires RLE feature. Zero count, bad mode, bad length, invalid resource/coordinate, malformed wide pair at commit all fail. Wide pairs may temporarily be incomplete within a transaction.

P5 optional encodings (same wire version, only if negotiated): RUN mode 2 has the same seven-byte geometry/mode prefix followed by `style:u16` and `count` printable ASCII bytes (0x20..0x7e). Receiver constructs narrow owner tokens; all counts, style IDs and bytes are validated. FILL_RECT fills a positive in-bounds rectangle with one valid narrow owner token. Both charge the full expanded logical write count against max_cells, not merely encoded bytes. Final wide-pair validation remains mandatory. The sender currently detects uniform full screens for FILL_RECT; arbitrary subrect encoding is accepted by the receiver, but not automatically discovered by the sender. Unnegotiated modes/opcodes are fatal. The ASCII heuristic keeps mixed-style singleton sequences literal where possible, not a globally optimal wire encoder.

CURSOR shapes match standard Charade 0..6; visible 0/1. If visible, coordinates must be in bounds. Hidden cursor coordinates do not affect presentation. The native sender canonicalizes a hidden cursor to all-zero fields.

### Paint descriptor (37 B)

| Offset | Field |
|---:|---|
|0|kind u8: 0 solid, 1 linear, 2 radial|
|1|scope u8: 0 glyph, 1 region, 2 viewport|
|2|stop count u8: 1..4|
|3|angle u16, centidegrees 0..35999|
|5|region x,y,w,h each u16 (8 B)|
|13|4 stop slots: position u16 then RGBA8 (6 B each)|

Solid: one stop at 0, angle=0. Gradient: 2..4 stops strictly increasing from 0 to 65535 inclusive; gradient capability required. Unused slots all zero. Region scope uses an explicit positive-size rectangle in cell coordinates within negotiated max dimensions; other scopes have zero region fields. Paint resource is immutable. P5 reference raster semantics are specified in [CHARADE-X-effects.md](CHARADE-X-effects.md); v1 transports descriptors, not pixel results. Run anchoring can be expressed with an explicit region for a known run; a dynamic run scope is deferred.

### Style descriptor (43 B)

| Offset | Field |
|---:|---|
|0,5,10|foreground/background/underline fallback colors (5 B each: kind,index,r,g,b)|
|15|base attrs u16, low 9 bits (bold/faint/italic/underline/blink/reverse/conceal/strike/overline)|
|17,19|foreground/background paint IDs u16, 65535=use base fallback|
|21|rotation u16, centidegrees 0..35999|
|23|scale u16 in thousandths, 0=default 1000, max 4000|
|25|baseline u16, offset binary (`baseline_milli+32768`), -2000..2000|
|27|opacity u8, 0..255|
|28|blend u8, 0 normal, 1 multiply, 2 screen, 3 overlay, 4 additive|
|29|decoration u8, 0 base, 1 straight, 2 double, 3 dotted, 4 dashed, 5 curly|
|30|mirror bits u8, 1 X, 2 Y|
|31|glow radius u8, sixteenths of a cell, 0..64|
|32|animation u8, 0 none, 1 opacity pulse, 2 gradient phase, 3 glow pulse|
|33|glow RGBA8 (4 B)|
|37|period milliseconds u32, 0 if static, 16..3600000 if animated|
|41|reserved two bytes, zero|

Color kind: default=0 (all other bytes zero), ANSI=1 (index 0..15, RGB zero), indexed=2 (index 0..255, RGB zero), RGB=3 (index zero). Optional effect/transform/animation fields require their capability; animation type 2 also requires gradient capability and a paint reference; types 1 and 3 require effect capability. Missing features are not silently ignored by the wire encoder: application lowers unsupported styles to plain/fallback descriptors or uses ANSI. Rotation, mirror, scale, baseline shift and glow must not alter logical cell advance/cursor/selection/copy. Animation phase is relative to the epoch's first commit; the P5 software reference evaluation is in [CHARADE-X-effects.md](CHARADE-X-effects.md). GPU effects, arbitrary shader programs, font downloads and transformations of logical terminal geometry are not implemented.

## 5. C integration

Headers: `charade_x.h` (limits, codec, parser, reference receiver) and `charade_x_screen.h` (compact sender and driven event loop). Use the ordinary `CHARADE_IMPLEMENTATION` translation unit. All buffers naturally aligned, disjoint, caller-owned, valid for session lifetime; no allocations, no concurrent access/reentry. Parser owns one fixed 4099-byte record scratch. Receiver requires two grids with negotiated max-cell capacity and two banks with negotiated style/glyph/paint capacity. Sender borrows the compact screen's existing output buffer and front/back grids. Do not alternate ANSI and X on the same initialized screen. Output buffer must accommodate the encoded whole transaction; DCS may need up to roughly 2x decoded bytes plus per-record envelope overhead. Use explicit lengths (binary contains NUL). Do not use strlen or send a partially serialized buffer.

1. Negotiate out of band with `charade_x_hello_encode/decode`, `charade_x_negotiate`; select framing.
2. Bind receiver banks/grids and parser (`charade_x_receiver_init`, `charade_x_parser_init`). Feed arbitrary chunks with `charade_x_feed`, which reports bytes consumed including the offending byte on error. Stop on error. Call finish at EOF.
3. Initialize compact screen, bind `charade_x_sender_init`. Draw via existing `charade_paint` or compact canvas.
4. Optional `charade_x_sender_resources`: immutable paint array and extension descriptors indexed by ordinary compact style ID. Base style must equal the pool entry. Absent IDs become plain style descriptors. This legacy binding still canonicalizes by ANSI style. P5 also provides `charade_x_sender_enable_variants`, `charade_x_sender_variant`, and `charade_x_paint_variant_text` for distinct rich IDs with identical base styles; see the effects specification. Resources must not mutate after submission. Legacy binding may stage replacement arrays on request_reset; the managed variant catalog is append-only for its lifetime. All current pool entries are sent on reset, including unused entries.
5. `charade_x_sender_present` consumes exact tracked damage, compares tokens, emits only changed runs and new resources, then snapshots after a successful whole-span writer callback. If no damage/resources/cursor changes, emits nothing. On output capacity or validation error no transport call, snapshot/damage unchanged. On sink failure sender becomes unusable; remote may have committed before error, so reconnect/renegotiate. A writer returning OK promises the complete span is accepted into an ordered reliable transport, not displayed or acknowledged. A writer must not reenter the sender or mutate its inputs.
6. `charade_x_sender_resize` rebinds and forces a new epoch, including same-size rebinds. If bypassing this function or migrating pools, explicitly request a reset before the next presentation. New epoch first frame is a complete keyframe. Program adapter `charade_x_program_init/resize` reuses the existing scheduler, with no ANSI mode commands. Host handles actual transport connection and lifecycle. The current protocol is output-only; key/mouse/paste/resize transport uses existing negotiated host mechanisms.

Spiritty integration proposal: host selects mode after its existing authenticated capability handshake, routes only that stream into `charade_x_feed`, consumes the committed grid and active resource bank, resolves glyph atlases and paint/transform/animation descriptors, and invalidates raster bounds (including effect overspill). Preserve logical cell semantics for copy, search, hit testing and accessibility. The default reference receiver stages and validates the entire grid per commit. RC1 adds an opt-in sparse implementation, differential-tested against that reference. The P5 software raster and retained client adapter implement the reference pixel path. The separate ESCapade feature patch provides a tested client bridge and experimental GLSL; the production GL/WebGL renderers are not yet wired to it.

## 6. Reproduction

`cmake --build build --target charade_extended` then `./build/charade_extended` for safe loopback summary. `--binary` or `--dcs` (add `-p5` to enable the new encodings) writes raw capture to stdout; redirect to a file, not a terminal. Captures in `research/protocol-vectors/`; `python3 research/check_x_vectors.py` independently decodes both and compares expected cells/resources. `tests/test_p4.c` covers fragmentation, transitions, negotiation, errors and compact driver. `tests/fuzz_x.c` supports Clang libFuzzer. `research/bench_p4.c` measures ANSI and X sender and X sender+reference receiver separately. See `docs/P4_VERIFICATION.md`.

### RC1: receiver-local sparse validation

Call `charade_x_receiver_enable_sparse` once after receiver initialization and before any BEGIN. Provide disjoint caller-owned `uint64_t` scratch; `charade_damage_words(w,h,&words)` reports the exact capacity for a particular viewport. Insufficient scratch for an actual viewport selects the original full-grid path, without changing negotiation or accepting an invalid transaction. Same-epoch sparse frames maintain equal front/stage outside an expanded dirty footprint. All writes mark a one-column halo before mutation; COMMIT validates every marked token and its wide-pair dependencies, swaps the grids, and synchronizes marked runs back to staging. At 25% marked cells, on new epochs, or without adequate scratch, full-grid validation remains mandatory. ABORT and framing/semantic errors restore the private staging grid as appropriate; committed state is unchanged. Do not mutate the front, stage, banks or map directly. No allocations, no synchronization primitives, and no wire changes. The old reference path is still the default. See `RC1.md`.
