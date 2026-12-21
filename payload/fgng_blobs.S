/* fgng_blobs.S -- FGNG's in-game parts (third_party/fgng/bin) as the arrays its loader code links against:
 * `name` and `name_len`, as its tools/bin2c.py makes them. stub/regstub/applystub/sizestub/padstub and core.img
 * are FGNG 1.0.0's GPU/in-game code, taken byte for byte from the official 1.0.0 release (their build needs the
 * PSBC shader compiler); the rest is made from FGNG's own sources (tools/gen_pause_image.py). GPL-3.0-or-later. */
#define BLOB(name, file)                \
    .section .rodata, "a";              \
    .p2align 4;                         \
    .globl name;                        \
name:                                   \
    .incbin file;                       \
    .globl name##_len;                  \
    .p2align 2;                         \
name##_len:                             \
    .long name##_len - name;

BLOB(ng_stub_bin,              "third_party/fgng/bin/stub.bin")
BLOB(ng_regstub_bin,           "third_party/fgng/bin/regstub.bin")
BLOB(ng_applystub_bin,         "third_party/fgng/bin/applystub.bin")
BLOB(ng_sizestub_bin,          "third_party/fgng/bin/sizestub.bin")
BLOB(ng_padstub_bin,           "third_party/fgng/bin/padstub.bin")
BLOB(ng_core_img,              "third_party/fgng/bin/core.img")
BLOB(ng_card_licence,          "third_party/fgng/bin/card_glyphs.LICENCE.txt")
BLOB(ng_pause_pink_line_bin,   "third_party/fgng/bin/pause_pink_line.bin")
BLOB(ng_pause_sunset_line_bin, "third_party/fgng/bin/pause_sunset_line.bin")
BLOB(ng_pause_card_bin,        "third_party/fgng/bin/pause_card.bin")
BLOB(ng_pause_pink_x2_bin,     "third_party/fgng/bin/pause_pink_x2.bin")
BLOB(ng_pause_pink_x3_bin,     "third_party/fgng/bin/pause_pink_x3.bin")
BLOB(ng_pause_sunset_x2_bin,   "third_party/fgng/bin/pause_sunset_x2.bin")
BLOB(ng_pause_sunset_x3_bin,   "third_party/fgng/bin/pause_sunset_x3.bin")
