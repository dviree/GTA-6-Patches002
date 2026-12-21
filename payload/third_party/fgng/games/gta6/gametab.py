"""games/gta6/gametab.py - where FGNG's rows of the game's Settings menu live in GTA VI 01.002.001 (tools/gen_gametab.py).

NG's own choices, and what NG's own reading of the game's code (a memory dump of 01.002.001, read only) showed.
Every place is checked all zero at each start before anything is written (loader/gametab.c); the code's place in
the code padding is found at each start (loader/place.c), clear of NG's own pieces and of other mods' places.
"""

TITLE_ID = "PPSA38500"
VERSION = "01.002.001"

# read only for the game: the tail of the segment that ends before 0x9EC96D0, zero to its page end 0x9ECC000 (zero
# in the dump and read zero on the console). Not 0x9EC9F00..0x9EC9F0F, words VI-Patch's view cave reads (ps5-mvfg's XML
# entries "Field of view N %" write its percent at 0x9EC9F08, as NG's own field of view did before it moved to the
# camera; the gap is kept so that nothing of the menu moves. The cave also reads its first-person percent at 0x9EC9F10,
# which the data here covers: an XML copy of it must not run beside this tab, docs/PATCHES.md), not
# 0x9ECB800..0x9ECBAF0 (not read on the console).
# VI-Patch's "Unlock hidden settings" keeps its own tab here too; it and NG cannot run together (NG's shared block), so
# NG stands aside when it sees it (loader/gametab.c)
DATA = [(0x9EC96D0, 0x9EC9F00), (0x9EC9F10, 0x9ECB800), (0x9ECBAF0, 0x9ECC000)]

# writable: the tail of the game's .bss (it ends at 0xE7C54E8; the last non-zero byte seen is 0xE7C54DB), zero to
# 0xE7C6000 at the title screen and in the world with the pause menu open; no instruction of the game names it. Not
# VI-Patch's places (0xE7C5500..0xE7C5518, 0xE7C5600..0xE7C56D0), not ps5-mvfg's block (0xE7C6000..), not NG's
# shared block (0xE7C7000..)
BSS = [(0xE7C5520, 0xE7C5600), (0xE7C56D0, 0xE7C6000)]

# code: anywhere in the game's code padding (game.c pad_lo..pad_hi); this is only where the generator makes the
# bytes, the loader moves them to the place it finds
CODE_ORIGIN = 0x8F69300

# --- the layout the owner chose: the tab "FGNG Settings", its rows under the section headers of switches.def ---
TAB_TITLE = "FGNG Settings"
TAB_NAME = "fgng"                # its joaat is the tab's identity in the game's tab code: kept from the first build
PAGE_KEY = "fgng_page"           # FGNG's own tab: a page id of its own (joaat), as VI-Patch's working tab has one
ROW_ORDER_FIRST = 0x3C8          # counting down: rows show in table order (a section sorts its rows largest first)
# Restore Default (Square) and Restore All (Triangle) on the Settings screen (its message switch 0x2F8BA50: 0x52CB670 for
# the selected row, 0x52CB4B0 for every row of every section of the page) call the game's reset of a member,
# 0x8C42830 (its only callers 0x52CB543 and 0x52CB6C5), which calls 0x8D4B090 (0x8C4292F). That asks the member's
# attribute object, get (call [rax + 8] at 0x8D4B0B8), for the attribute named by the word 0xE79938C and returns at
# once, writing nothing, when the answer is not 0 (0x8D4B0BB, 0x8D4B0C0); else, when the record's flags (+0x1E) have
# no bit 4, the visit 0x19EA20 writes the record's default (+0x24, a double for a bool or u32: 0x84448D0, 0x8444FC0)
# into the member. The row fill lights Restore Default (pool row +0x3A) the same way: no answer to that word, no flag
# bit 4 (0x52CA0A9..0x52CA102), and the member not at its default (0x8C426B0, the compare visitor 0xA3C0150); Restore
# All is lit while any row of the page is (handler +0x1AD9, set at 0x52BEB39 and 0x52CB781). NG's field table leaves
# that word out (VI-Patch's answers it), so the game resets NG's rows to the default the loader keeps in each row's
# record (the preset's, or NG's default), lights the buttons for a row away from it, and shows the value at once (its
# own refresh after the reset, the row class's table +0x78). NG's get notes the question from that call (return
# address `back`) in a byte a row, which the loader reads: such a row's line of settings.txt goes behind a #.
# 0x8D4B090 is also an entry of a table of functions (at 0xA3C05F0; most likely the reset visitor's own, 0xA3C03B0 +
# 0x240), for members inside a struct a visit walks: NG's rows are in no game struct
RESET_ASK = dict(back=0x8D4B0BB, name=0xE79938C)
# Rows the game never resets (record flag 0x4, tested at 0x52CA0C8 `f6 40 1e 04` and 0x8D4B0D9: Restore Default grey,
# Restore All leaves them alone; struct ng_gametab_row keep): the Preset, which Restore All is to make the rows follow
# again, not change (its default is the preset chosen, so the game would write it back and the loader would forget the
# line); and the rows a change of mid-game is not what Restore All is for (a web page or a report turned on, a game
# start without FGNG cancelled, the kept FGNG Graphics forgotten)
RESTORE_KEEPS = ("preset", "auto_launch", "web", "web_qr", "report", "graphics_forget")
# The first BASE_ROWS rows live in the game's own memory proven free (DATA, BSS above), as every row did before; the
# rows after them live in NG's menu block (MENU_* below). The BSS alone held 21 rows and no more ("no room for values"
# at 22); 20 left room for the code's two words of the block (MENU, MCALLS). Now the second tab's attribute objects
# take the room the data and the BSS have left (tools/gen_gametab.py), and 19 rows no longer fit ("no room for gobj").
# 18: the sections Frame Generation to Overlay, whole (no section split between the image and the block, so a refused
# block leaves whole sections)
BASE_ROWS = 18
# The most rows and section headers FGNG's page may have together: the game's row pool holds 80 rows as shipped
# (console probe P2, work/reports/menu-probes-1.txt) and GRAPHICS_MARGIN of them are kept free. The code reads that a
# header takes no pool row (the member add keeps sections in the page's own array, 0x52C014C..0x52C01CA, and takes a
# pool row only after it, 0x52C0231..0x52C0278), but the console has not shown it: each header is counted as a row. The
# loader publishes the block's rows only when the pool it reads holds rows + headers + GRAPHICS_MARGIN
PAGE_ROWS_MAX = 64
# NG's menu block: the most the launch blob asks for (a multiple of the 0x20000 alignment of every block it takes,
# core/regstub.c), and how much of it the generator may fill. Its second half holds the pause image (IMG_BLOCK below):
# without pause_image = 2 the loader asks only for the part before the image's texels (loader/gametab.c menu_size)
MENU_BYTES = 0x40000
MENU_CONTENT_MAX = 0x10000
# The block rows' text keys are one run K0 .. K0 + 2 * rows - 1 (title, description, row by row), K0 = joaat of this:
# the text piece checks the run with one compare. The generator refuses a run that wraps, holds 0 or one of the keys
# in the game's image
MENU_KEY_SEED = "fgng_menu_keys"

# --- what NG read in the game's code (the dump; addresses are offsets from the base) ---
# The settings pages, by the page-id-to-name switch at 0x8310280: Display is the tab that holds the picture settings
# on PS5 (the "GraphicsSetting" page 0x7A62CA2D has no tab on PS5). The DEBUG switch menu_page = 1 puts FGNG's rows
# there instead of into a tab of their own: not proven on the screen yet (the tab titles are in heap data)
DISPLAY_PAGE = 0x8CB118F1
# every page id the game has (the same switch, and the two pages without a tab): FGNG's own must be none of them
GAME_PAGES = [0x7A62CA2D, 0x8CB118F1, 0xBD09C566, 0xE1FAE40B, 0xB2A81841, 0x1B243ADF, 0xB86613FF, 0x5926D505,
              0x85556C49, 0x8AD58210, 0xEA7B6536]
# A section is born from its rows' section attribute {key, order}; the page build (0x52BEE60) sorts sections by
# order, unsigned, largest first (0x52C2F70, inferred from the sort's compares). The largest under either sign reading
# for the first section of switches.def; section i has SECTION_ORDER_FIRST - i. The base rows come first and the
# register piece adds them first, so the rows keep table order whether the game sorts by order or keeps insertion order
SECTION_ORDER_FIRST = 0x7FFFFFFF
# The member add (0x52C0010) keeps two stacks at the context's +0 and +8 (count at +0x80 of the first, at +0x10 of
# the second); it pushes only for a member without a page attribute (0x52C2ED3). Every FGNG row has one, so the game
# writes nothing there; NG still keeps this much zero behind the context
STACK_MIN = 0x90

# --- the second tab "FGNG Graphics": the game's own Graphics page (always on: the DEBUG switch menu_graphics, 1) ---
# The game's "Graphics" settings page has no tab on PS5. The tab piece adds a second tab with this page id after
# FGNG's own (loader/gametab.c turns it on while the game runs), so the game's page build puts its own Graphics rows
# there. NG's rows stay in the tab "FGNG Settings": the register piece adds them only to FGNG's own page.
GRAPHICS_PAGE = 0x7A62CA2D       # joaat("Graphics"), one of GAME_PAGES
GRAPHICS_TAB_TITLE = "FGNG Graphics"
GRAPHICS_TAB_NAME = "fgng_graphics"
# Every page of the Settings menu is built into one page object of the Settings screen: the tab loop (0x51D280B,
# 0x51D2895) into [r14 + 0xFD0] and the selected tab's build in 0x52BE3E0 (0x52BE744) into [rdi + 0xF58], where rdi is
# r14 + 0x78 (0x51D1F5E, kept at [rbp - 0x68]). Each build frees that object's rows first (0x52BEEA3 -> 0x51BF450). So
# the row pool must hold the largest page, not all pages together.
# The page word of the root settings member 0xD662DADD (its rows are in section 0xE195934B). Only its attribute getter
# 0x8B191F0 reads it. It holds {Graphics, 0}; with the first word 0, the member add (0x52C00E8 -> 0x52C2F02) leaves
# this structure and its 80 rows off the page. The loader writes it only when the pool is too small for the whole page.
# The second structure (page word 0xAB99520, section 0x28A43C76) and the 19 rows of section 0x9A46CDB1 stay.
# Entries: (where, the game's bytes, NG's bytes); the loader writes NG's bytes only where it reads the game's.
GRAPHICS_OFF = [(0xAB99510, bytes.fromhex("2dca627a"), bytes(4))]
# How many of the game's rows the Graphics page takes, at most. Without the first structure: the 19 rows of section
# 0x9A46CDB1 and the rows of the second structure. The console probe P4 (work/reports/menu-probes-1.txt) counted 14
# there; the dump allows at most 12, because two of the 14 are members of a type the member add makes no row for.
# The whole page adds the first structure: P4 counted 82 there, the dump allows 80. The larger counts are kept.
GRAPHICS_ROWS = 19 + 14
GRAPHICS_ROWS_FULL = 19 + 82 + 14
# Rows of the pool kept free beyond the Graphics page's rows before the loader turns the tab on.
GRAPHICS_MARGIN = 16

# --- the game's row pool, which every row of a settings page is taken from (decoded from the dump, layout read on
# the console by probes P1 and P2) ---
POOL_PTR = 0xAFAC7B0             # u64: the pool. It is made at the game's start, after NG's launch stop or before it
POOL_ROW_BYTES = 0x90            # pool +0x08: the size of one row
POOL_MARK = 0x1FFFF              # pool +0x28: the word the pool's maker writes there
# pool +0x0C: how many rows it holds (the game's config, 80 on the console); +0x10: how many are in use (0 while the
# Settings menu is closed). A full pool stops the game (int 0x41) when a page is built.
# A larger pool for the whole Graphics page, asked for at NG's launch stop (with the second tab), and only while the pool
# pointer still reads 0. The pool's maker 0x2BAF2E0 is reached once: from the startup 0x41EB5B0 (call 0x524F6A0 at
# 0x41EC191), through 0x2BAF1D0 and the app object's table slot 0x110 (0xA3BCD50; no other code calls that slot, and no
# other pointer to the maker is in the image). It looks up the config key 0xB74AE5DD twice: the first walk sets ebx to
# the value, or 1 when the value is -1 (0x2BAF32F..0x2BAF33A); the second walk, which finds the same entry, ends with
# cmovne ebx,eax at 0x2BAF356. ebx is then the count: storage ebx*0x90 bytes (0x2BAF3A3..0x2BAF3BB) and the pool's
# constructor 0x3C80130(pool, storage, ebx, 0x90) at 0x2BAF3CD. NG puts lea ebx,[rbx+rbx*2] there: the same length on
# the same instruction boundary, no flags read after it (0x2BAF359 is mov rax,fs:0), and 3 times the count the first
# walk set (240 rows for the console's 80; a value of -1 gives 3, never a negative count). A thread stopped before
# 0x2BAF356 takes the new count, one stopped after it keeps 80: the loader reads the count before it uses it.
POOL_GROW = [(0x2BAF356, bytes.fromhex("0f45d8"), bytes.fromhex("8d1c5b"))]
POOL_GROW_TIMES = 3
# A row of the pool keeps the value it shows itself (+0x68, read from the member by its class's init, table +0x68:
# 0x52EAD30, 0x52ECA3E); only the class's refresh (table +0x78: 0x52EAF80, 0x52ECAC0) reads the member again, and the
# game calls it only when the page's list is filled again (0x52E8180 at 0x52E88BE) and after its own Restore (the row
# refresh 0x52E7CC0). A value written into a member from outside shows after a tab switch; NG writes none into the open
# page's rows (console fact 19: such a write was drawn by nothing)

# --- named options: a row shows the game's own Stepper widget, "MOTION 1 / 2", instead of a number (work/reports/
# lists-design.md, route C4). Off until BORROWED_LISTS holds a list: rows without one stay numbers with the names in
# their description ---
# The kind attribute (word 0xE799350, record +0x18) is {u8 kind, 3 bytes, u32 id}: the game stores the id at row +0x58
# before it switches on the kind (0x52CA13A..0x52CA13D), and kind 2 (jump table 0x9D293C0, 0x52CA1F7) makes the widget
# the Stepper 0xE87016BD, whose id is its option list. Game Steppers carry their range in the int words 0xE5606C8 /
# 0xE5606D8 (record +0x34 / +0x38 by FIELDS), max = options - 1; NG writes them and the min/max at +0x28 / +0x2C alike.
KIND_STEPPER = 2
STEPPER_LIST = 0x1C
STEPPER_IMIN, STEPPER_IMAX = 0x34, 0x38
# An option list maps option index -> text key (class vtable 0xA3BB0F0, its lookup 0x52F07F0); the Stepper shows the
# key's text, which comes through the text lookup NG hooks. So a row may borrow a list no screen of the game shows: NG's
# text hook answers that list's keys with FGNG's names (and does so wherever the game asks for those keys).
# The lists are heap data the game loads at run time: not in the dump. Fill this only from the console probe R1..R3
# (runs/listprobe.py: the registry read, every tab's rows taken away, keys used by one list only), only with lists of
# 2 to 15 options. {list id: [text key of option 0, option 1, ...]}: every key of the list as the probe read it, index
# 0 up. A row takes the list BORROW_ROWS gives it and uses its first options only (as many as the row has).
# Filled from the console probe of 2026-12-09 (runs/listprobe.py, registry of 193 lists; work/reports/listprobe.json).
# A list here: no row of the 25 tab reads shows it; it is not in LISTS_TAKEN (the attribute getters, the member
# constructor, a list whose keys a game row shows); its indices run 0 up without a gap; no list a game row shows holds
# one of its keys; and, for the options a row uses, no game row of the 25 tab reads has one of its keys as a word (the
# row titles at pool row +0x1C among them), and neither the list id nor such a key is in any file of the dump as bytes
# (code, data, the menu-open data and bss: an imm32 or a stored word). Two hits of that byte search are no use of the
# list: 0xB3D8D3F0 at 0x6CB0D38 is the displacement of a lea (-0x4C272C10), and key 5 of 0xBA02916A is an option no row
# uses. One exception, Colour's 0x689E28E5: see LISTS_CTOR_CHECKED. The first 12 (2 to 4 options) are the probe's free
# lists: no other list holds one of their keys. Whether a key is a text the game shows outside the Settings pages could
# not be read (the probe's text-map look found none of 205 keys, those of the lists the game's own rows show among
# them): a game row or text that shows one of FGNG's option names means its list must go from here.
BORROWED_LISTS = {
    0x047A381F: [0x16D2D2A8, 0x5E35197B, 0xE36AA248, 0x86F0B991],
    0x12CE3FA6: [0x5B9B9E2D, 0xFD9B955D, 0x4522F370],
    0x2DB6307E: [0x57D214FA, 0x85ED33F1],
    0x40182176: [0x2712DAB2, 0x4CBB2606],
    0x483C77F4: [0x64C5AE15, 0xF99540C8, 0xE50DD3D4],
    0x689E28E5: [0x359D404F, 0x0E9FA605, 0xF6324477, 0xAE440ED2],
    0x6C49ECA4: [0x5837D4E5, 0x0B86B9BA, 0x7B5D5314],
    0x84CBF115: [0x980EF3B7, 0x7C99412F, 0x54A50BDC],
    0x946B57E2: [0x76E68EBC, 0xE0C4E0F3, 0x359E8BD4, 0x4E1FE4DF],
    0x9596CB17: [0xE0F54DD7, 0x86EDEF8F, 0xDCE71386],
    0xA47A3956: [0x55303E62, 0x5C2F607E],
    0xECDA51AD: [0x9FBECD41, 0xC0E774BA],
    # The same probe, lists of more options (a row uses their first options; see BORROW_ROWS). No default key, no key
    # in any other list:
    0x6959B361: [0x4D9E65D0, 0x57242F20, 0x72934C22, 0x852572C6, 0xD3811004, 0xDF5D28DC],
    # no default key; only its key 8 is in another list (0xCB0F7A05, no game row shows it), and no row uses option 8
    0x6D126853: [0x3EE7FD18, 0x2C1D9043, 0xE15BD158, 0x3D5DFBCB, 0x1BB37A9B, 0x68292FDC, 0x4A995F1D, 0x7E01B79A,
                 0x24403D9D, 0xF4C2B832],
    # no default key; keys 1 to 4 are options 0 to 3 of 0x185812A5 and key 3 option 1 of 0xACA14CDA, free lists no
    # game row shows (so neither of them may be borrowed beside it)
    0x8B460A0E: [0xB34D0700, 0x6A27E0DD, 0xFB836C24, 0xE0D1B48B, 0xACCEE0E7],
    # no default key; its six keys are options 1 to 6 of 0x235A4004 in another order (indices 1 to 7, no game row
    # shows it)
    0x3726CCCF: [0xCA4DB2F6, 0xF6B3594B, 0x993E1677, 0x288A1603, 0x0AE812BF, 0x26703812],
    # With a default key (the game's converter gives it only for an index the list does not hold, 0x52F0985; every
    # index a row asks for is in it). Keys in no other list. A key that comes again in the same list does so only past
    # the options its row uses: the last two of 0x90AE5FA7 and 0xF940DF08 are their option 0 again, options 4 and 5 of
    # 0x03251294 its options 1 and 0, options 6 and 7 of 0xBA02916A its option 5
    0x03251294: [0x76464362, 0xF4F62EFA, 0xB201E8E5, 0xB5E3D8B2, 0xF4F62EFA, 0x76464362],
    0x90AE5FA7: [0xE1C78EB3, 0x14691D22, 0x7E7AB41A, 0x7F237831, 0x45E6082B, 0x3DE37D27, 0xE1C78EB3, 0xE1C78EB3],
    0xB3D8D3F0: [0x21E7915E, 0x579CFCC8, 0x456B5865, 0x772E3BDE, 0x8C65664C, 0x3493A44F],
    0xBA02916A: [0xF452850B, 0x1F20DAA7, 0x50EEBE42, 0xC3C9A40A, 0x928BC18F, 0x45210A13, 0x45210A13, 0x45210A13],
    0xF940DF08: [0x3E6CC7FC, 0x2FF6D43D, 0x83263D6D, 0x44EE83C8, 0xDDAEB7BA, 0xC1F20546, 0x3E6CC7FC, 0x3E6CC7FC],
}
# The rows that show the game's Stepper, each on its own list: {row: list id of BORROWED_LISTS}. A row of n options
# uses the list's options 0 to n - 1, its range 0 to n - 1; the list may hold more. The game does the same: the console's
# pool census (listprobe.json, the rows of the 25 tab reads) holds game Steppers on list 0xFF1C2A78 (6 options) with
# the range 0..2, 0..3 and 0..4, and on 0xFE143EC0 (3 options) with 0..1 (pool row +0x6C min, +0x70 max: NG's own rows
# read there as written, Frame Queue 1..4); and the list class has no function that gives its size (lists-design.md
# 1.5): the Stepper counts the row's range. A row of the menu block takes a list as an image row does: its record holds
# the list id, its option texts are in the image's key list. The first eight passed the console's screen check of
# 2026-12-09 ("MOTION 1 / 2", "Cinema 4 / 4"); the other ten wait for it (a row whose check fails leaves this map: it
# shows its number again, the names in its description). No check of a list runs on the console at play time: the
# rows go in only into the game version whose code NG read (every write's byte check; another version gets no tab at
# all), and the lists of that version are the ones the probe read.
BORROW_ROWS = {
    "generator": 0x2DB6307E, "mode": 0x047A381F, "color": 0x689E28E5, "hud": 0x12CE3FA6, "ui_masks": 0x483C77F4,
    "scenes": 0x6C49ECA4, "hdr": 0x84CBF115, "fps_counter": 0x946B57E2,
    "preset": 0x8B460A0E, "upscaler": 0x6959B361, "graphics": 0x9596CB17, "render": 0x3726CCCF,
    "shadows": 0xB3D8D3F0, "weather": 0x03251294, "fov": 0xBA02916A, "xml_patches": 0x90AE5FA7,
    "vi_ultrawide": 0xF940DF08, "vi_dismember": 0x6D126853,
}
# Lists the generator refuses to borrow: the game's rows show them. On/off (0x471B54F1) and the slider default
# (0x0D2A5170), which the game gives rows without a list of their own (0x52CA198..); the two lists of the Graphics page,
# shown by the second tab "FGNG Graphics" (0xA24F3F28, 0x5921450D); the Steppers of the tab with Aim Response Curve
# (console pool census of 2026-12-09, work/reports/menu-lists-probe.txt). Then every other list id the game's own row
# attributes name (the dump's attribute getters, kinds 1..9; runs/listprobe.py STATIC, each id also found in the
# dump's data). Then the member constructor's lists the getters do not name (LISTS_CTOR, Colour's excepted), and
# 0x5213FA19, whose eight keys are the titles of a game tab's eight rows (census walk37 and walk38, pool row +0x1C;
# the game's code adds those rows through 0x52C8FF0 at 0x52BF20B..0x52BF2A8, the same keys as immediates). The probe
# takes away every list of every tab.
LISTS_TAKEN = [0x471B54F1, 0x0D2A5170, 0xA24F3F28, 0x5921450D, 0x7355673D, 0x79022C54, 0x387FF592, 0xAC589E61,
               0x2231D56F, 0xA3310B3A, 0x04030996, 0xEA2FC3CD, 0x74E0EBE7, 0xAD763201, 0x1E866758, 0x8459B1FD,
               0xCCFF35EE, 0x22B4796A, 0x7DA3AB3B, 0xDC45AAB6, 0xD614855D, 0x2A7224DB,
               0x01F18F0F, 0x022DBDED, 0x0FD5BEC6, 0x1296BFE5, 0x2CC6DC36, 0x2D89E78A, 0x377A0956, 0x3D0FCBA1,
               0x552216A9, 0x564FFABF, 0x56B259DD, 0x606AE898, 0x67C0FFBB, 0x67DD521E, 0x6BE9B038, 0x722F4266,
               0x87AFA8A7, 0x9151659D, 0x92C7E766, 0x98D9A5D9, 0x994AABE3, 0x9CCA8E4E, 0xA288166D, 0xA3D5AC32,
               0xA8A46EE8, 0xADEA1E1F, 0xC1277862, 0xC5D95202, 0xE03A1339, 0xE65683E1, 0xEC119C02, 0xECADC2AA,
               0xF1F19ADD, 0xF44FCCF6, 0xF68382E6, 0xFE143EC0, 0xFE894D58,
               0xFF1C2A78, 0x717DD03C, 0xE4FEA542, 0xE5F20A40, 0x5213FA19]
# The game's member constructor (dispatch on the member's enum type from 0x52C06xx, each case ends in a jump to
# 0x52C2292) builds the 0x90-byte pool row of a member and writes the list id into the row's list word: mov dword
# [rbx+r14+0x58], imm32. Its 19 sites, a byte scan of code_0.bin 0x52BF000..0x52C2400 for that form:
# 0x52C099F 0x98D9A5D9, 0x52C0F40 0xFF1C2A78, 0x52C1057 0x717DD03C, 0x52C116E 0xD614855D, 0x52C1285 0x2231D56F,
# 0x52C139C 0xE4FEA542 (enum type 0xAB74F30, 0x52C06D6), 0x52C14B3 0xAD763201, 0x52C15CA 0x2A7224DB, 0x52C16E1 0x377A0956,
# 0x52C17F8 0x04030996, 0x52C190F 0x56B259DD, 0x52C1A26 0xCCFF35EE, 0x52C1B3D 0x689E28E5 (enum type 0xAB74E70),
# 0x52C1C4E 0xA3310B3A, 0x52C1D5F 0xEA2FC3CD, 0x52C1E70 0xE5F20A40, 0x52C1F81 0xEC119C02, 0x52C2092 0xDC45AAB6,
# 0x52C23E4 0x74E0EBE7. The getters behind LISTS_TAKEN miss five of them: 0xFF1C2A78 and 0x717DD03C (game rows show
# both in the census), 0xE4FEA542, 0xE5F20A40 and 0x689E28E5. The generator refuses every one of them but those in
# LISTS_CTOR_CHECKED.
LISTS_CTOR = [0x98D9A5D9, 0xFF1C2A78, 0x717DD03C, 0xD614855D, 0x2231D56F, 0xE4FEA542, 0xAD763201, 0x2A7224DB,
              0x377A0956, 0x04030996, 0x56B259DD, 0xCCFF35EE, 0x689E28E5, 0xA3310B3A, 0xEA2FC3CD, 0xE5F20A40,
              0xEC119C02, 0xDC45AAB6, 0x74E0EBE7]
# Constructor lists a row may still borrow: Colour's 0x689E28E5 (borrowed since the first console build, its screen
# check of 2026-12-09 passed: "Cinema 4 / 4", the game's tabs unchanged). The constructor gives it to members of the
# enum type 0xAB74E70; in the menu-open dump (data_a990000_menu.bin, member descriptors 0xAB70000..0xAB77000) every
# other enum type of the dispatch has a member and 0xAB74E70 has none (one more reference to the type, 0xA72DB1F, is
# not read). A game screen that does build such a member would show FGNG's colour names (Off / Subtle / Vivid /
# Cinema) in place of the game's: a wrong text, no wrong write. The console check looks for that.
LISTS_CTOR_CHECKED = [0x689E28E5]

# --- the pause menu's image (pause_image; loader/gametab.c, the piece img_hook in gametab_caves.S): the game's own
# "VI" mark on the pause menu's front page is a texture of a dictionary of the game's texture store, and every request
# for it comes through one lookup. NG's own reading of the dump (work/reports/vi-replace/plan.md, design-18.md) and of
# the console's read-only probe of 2026-12-09 (console-probe.md) ---
# The lookup 0x8CF0D10 (rdx = the dictionary's u64 key, ecx = the texture's u32 hash), its first 9 bytes as the game
# ships them: push rbp; push rbx; mov r10d,[rip+0x5AA1727] (the store's bucket count). The hook: a jump and 4 nops
IMG_SITE = (0x8CF0D10, bytes.fromhex("5553448b152717aa05"))
IMG_FORM = (0xE9, bytes.fromhex("90909090"))
# where the piece goes on in the game (the instruction after the 9 bytes), the image maker the game's tail jumps to,
# the u32 bucket count the third instruction reads
IMG_BACK, IMG_MAKE, TXD_COUNT = 0x8CF0D19, 0x8CF0E10, 0xE792440
# The pause menu's dictionary (the key that came with the front page on the console), its 260 x 256 texture: the VI
# (its texels decode to the VI, design-18.md 2.2; its name entry reads "index_options_main", whose joaat is this
# hash), and the answer of stage 1: one of the six icons of the same dictionary the front page shows
IMG_KEY, IMG_HASH, IMG_ICON = 0xF12C8D5E71C5119B, 0x8803478E, 0x22160851
# Read only before stage 2 is armed: the game's tail (the same two instructions the piece makes first, then the
# texture to rsi, edx 0, r9d 0, the two pops and the jump to the image maker) and the image maker's two places that
# skip the store's slot reference for r8d = 0x3FFFFF (and r15d,0x3FFFFF; cmp r15d,0x3FFFFF)
IMG_MAKER_BYTES = [(0x8CF0DF2, bytes.fromhex("89f1c5f9c6c8014889c631d24531c95b5de908000000")),
                   (0x8CF10EA, bytes.fromhex("4181e7ffff3f00")), (0x8CF1155, bytes.fromhex("4181ffffff3f00"))]
# The texture store as the lookup walks it (0x8CF0D19..0x8CF0DED): u64 entries {u64 key, u32 value, u32 next}, u64
# buckets of u32 heads, the u32 bucket count; slot = value & 0x3FFFFF (0x3FFFFF none); u64 pool, u32 stride: the
# dictionary is the u64 at pool + slot * stride. Dictionary: +0x20 u64 the sorted u32 hashes, +0x28 u16 how many, +0x30
# u64 the texture objects
TXD = dict(entries=0xE792428, buckets=0xE792438, count=0xE792440, pool=0xE7923E8, stride=0xE7923F0)
TXD_DICT = dict(hashes=0x20, count=0x28, objects=0x30)
# The VI's texture object as the console's probe read it (0x80 bytes): NG's object is made from this, not copied from
# the live one, and the live one must hold every byte of it NG checks. (offset, bytes, what): "check" = the live object
# holds the same (a pointer as an offset from the game's base: "gptr"); "ng" = NG's own value, written only in NG's
# object. The texture's size and format are in it; the image maker reads +0x38 and counts references at +0x46
IMG_OBJECT = [
    (0x00, 0xA398C50, "gptr"),            # the class's table (the icon's the same)
    (0x08, 0x00001400, "u32"),            # 0x14000 / 16: the texel blocks
    (0x0C, 0x00080010, "u32"),
    (0x10, 0x980, "u64"),
    (0x18, "texels", "ng"),               # the texels (the descriptor's address)
    (0x20, 0, "u64"),
    (0x28, "self+0x60", "ng"),            # the object's own +0x60 (both dumped objects)
    (0x30, "name", "ng"),                 # the name entry: 8 zero bytes, then the texture's name
    (0x38, 0x01000104, "u32"),            # u16 width 260, u16 height 256
    (0x3C, 0x62010001, "u32"),
    (0x40, 0x00010005, "u32"),
    (0x44, 0, "u16"),
    (0x46, 0x4000, "ng16"),               # references: NG's object never reaches 0
    (0x48, 0, "u32"),
    (0x4C, 2, "u32"),
    (0x50, 0, "u32"),
    (0x54, 0x14000, "u32"),               # the texel bytes
    (0x58, 0, "u64"),
    (0x60, 0xA398DE0, "gptr"),            # a second table
    (0x68, "self", "ng"),                 # the object itself
    (0x70, 0xFFFFFFFFFFFF0241, "u64"),
    (0x78, "desc", "ng"),                 # the 8 descriptor words
]
IMG_OBJECT_BYTES = 0x80
# The descriptor's 8 words as the console read them (gpu/ng_gpu_words.c's layout): the address (word 0, word 1 bits
# 0..7: the texels >> 8) is NG's; everything else is kept and checked: BC7 (181), width 260, height 256, 2D, RGBA, one
# level, swizzle mode 5 (4 KiB tiles)
IMG_DESC = [0x002E8000, 0xCB500008, 0x003FC040, 0x90500FAC, 0x00000000, 0x00700000, 0x00000000, 0x00000000]
IMG_NAME_BYTES = 0x20             # the name entry (the next entry starts 0x20 on)
# The texture's name as its live name entry holds it after 8 zero bytes (console-probe.md: the rest of the 0x20 bytes
# zero); its joaat is IMG_HASH. NG's own name entry is made from it, so NG's object can be built before the pause
# menu's dictionary is loaded
IMG_NAME = "index_options_main"
IMG_WIDTH, IMG_HEIGHT, IMG_TEXEL_BYTES = 260, 256, 0x14000
# Where the image lives in NG's menu block (offsets from its start): after the rows' content
IMG_BLOCK = dict(texels=0x20000, desc=0x34000, name=0x34040, object=0x34080)
# The five calls of the lookup in the dump (work/reports/pause-v2/quad-size.md 1.2): the return address each leaves
# on the stack, the path's letter and what it is. The piece keeps the return address of the last request for the VI
# (IMG_FROM) and the loader names it by this list
IMG_CALLERS = [(0x8CF0CE7, "A", "Scaleform's img:// image"), (0x8CF14B4, "B", "Scaleform's exported image"),
               (0x1EEC329, "C", "a shape's bitmap fill"), (0x1EEC3D1, "C'", "a shape's bitmap fill, second list"),
               (0x240A348, "D", "the draw command's quad")]
# Path D (quad-size.md 1.4, quad-size-2.md 1): 0x240A280 keeps the quad's width and height (two f32) at [rbp-0x48] of
# its own frame from 0x240A2A2, before it calls the lookup at 0x240A343, and passes them to the quad maker 0x137C420
# (lea rdx at 0x240A36E) only after it returns, with rsi = &{u32, fill} at [rbp-0x40] (the fill style it made at
# [rbp-0x38]). When a request img_hook answers returns to IMG_QUAD_BACK, rbp is still that function's frame (the jump at
# the lookup's first byte comes before its push rbp): with IMG_MODE 3 the piece keeps that fill (IMG_FILL, the
# gate of the quad maker's hook below) and a copy of IMG_QUAD_FRAME (offset from rbp, bytes): the rect at -0x60, the
# flag at -0x4C, the width and height at -0x48, the pair at -0x40 and the fill at -0x38
IMG_QUAD_BACK, IMG_QUAD_WH = 0x240A348, -0x48
IMG_QUAD_FRAME, IMG_QUAD_FILL, IMG_QUAD_FLAG = (-0x60, 0x30), -0x38, -0x4C
# The quad maker 0x137C420 (rdi the heap's owner, rsi = &{u32, fill}, rdx = &(w, h)): the quad's vertices are 20 w x
# 20 h twips and the fill's matrix fits the whole image onto it (quad-size-2.md 2). Every build of NG's quad comes
# through it: path D's first build and each rebuild by the resize handler 0x1EF3240, which the draw command's size-only
# form (key 0, hash 0) reaches right after the image form, with the same fill and the element's unscaled size; no
# texture lookup is made there, so img_hook never sees it (quad-size-2.md 3). The quad maker is called from four places
# only (0x1EF33F8, 0x240300C, 0x240652B, 0x240A375: every rel32 call or jump in the dump that reaches 0x137C420..0x137C426;
# no pointer to it in the code or data), none of them lands inside its first 6 bytes, and in both callers that can pass
# the gate rdx points at the caller's own copy that nothing reads after the call: path D's [rbp-0x48], stored from xmm0
# at 0x240A2A2, and the resize handler's [rbp-0x38], stored from its argument xmm0 at 0x1EF332C on each call. So scaling
# [rdx] in place scales each build once and never the element's own size. The hook: a jump and a nop over push rbp;
# mov rbp,rsp; push r15, which the piece makes again before it goes on at QUAD_BACK
QUAD_SITE = (0x137C420, bytes.fromhex("554889e54157"))
QUAD_FORM = (0xE9, bytes.fromhex("90"))
QUAD_BACK = 0x137C426
# The image the image maker makes of a whole texture (no rect): class table 0xA2DD4D0 (lea at 0x8CF121C, stored at
# 0x8CF1239) and its u32 width and height at +0x2C (0x8CF1251, from the texture object's +0x38); the quad maker asks it
# for its size through slot 7 (0x137C800 -> slot 6 0x137C860, which reads +0x2C)
QUAD_IMAGE_VTABLE, QUAD_IMAGE_SIZE = 0xA2DD4D0, 0x2C
# path D's two calls (their return addresses, which IMG_CALLER keeps): the draw command's two handlers (quad-size-2.md 3.1)
IMG_D_CALLERS = [(0x240B219, "handler 1", "0x240AE00"), (0x240D7B2, "handler 2", "0x240C860")]
# the quad maker's calls that build NG's quad (their return addresses), named in the line pause_image_trace=
QUAD_CALLERS = [(0x240A37A, "the first build", "path D, 0x240A280"),
                (0x1EF33FD, "the resize handler", "0x1EF3240, the draw command's size-only form")]
# Read only before the scale is armed: the whole of 0x240A280 up to the quad maker's call (its frame, the store of the
# two floats, the lookup's call, the lea of their address), the quad maker after the hook's 6 bytes up to its last read
# of them, the resize handler to its end (its local copy of the size, read by nothing after the call), and the image
# maker where it makes the image class the gate checks
IMG_QUAD_BYTES = [
    (0x240A280, bytes.fromhex(
        "554889e54157415641554154534883ec384989ce488b0d0dfdfd07488b01488945d0c5f81345b84d85f60f84f70000004989f54889fe"
        "4189d44889fb448945b4c5f8294da0e8a6e85600be500000004889c7e8d93510fe4989c7488d156f3eed07c7400801000000c5f857c0"
        "48b800000000ffffffffbe010000004489e1498917c4c17811471041c747200000803fc4c178114724c5fa1005bfff86074c89eac4c1"
        "78134734c5f82845a04989473c6641c74744000041c64746004c897dc8498b7e10e8c8698e06498b7f104989c64885ff7406488b07ff"
        "50188b45b44d897710418847464d85f67441488d75c0488d55b84889dfe8a620f7fe")),
    (0x137C426, bytes.fromhex(
        "415641554154534883ec18488b0570db06094989f4488b00488945d0488b4608488b70104885f60f84f6020000488b06"
        "4c8d75c04889fb4989d74c89f7ff5038c4c17a7e4608c4c17a7e0ec4e279181512fe8f08498b4424084889dec5f9fac1c4e279590d61"
        "7f9108c4e27935c0c5f9ebc1c5f95cc1c4c17b100fc5f95ac0c5f859c2c5f85ec1c5f057c9c5f859c9c5f816d1c5f8c6c111c5e8c6d1"
        "08c5f8c6c152c5f8114030c5f811502066c740440101e893c65f01be780000004889c7e8c61319ff4989c64889c34883c060488d0dcd"
        "d40609ba01000000c5f857c0498d7e1041c7460801000000c4c17c11460cc4c17c11462049894640c5f857c0c4c17811464841c74658"
        "0000000049890ec4c17811466049c74670000000004889fee8c5060000498b5618498b4e10418b342448c1e204897411f0488d041149"
        "8b4c24084885c90f85a101000031c94889dfbe0100000031d2488948f8e80a0300004889dfc5f857c0c5f057c9e8aaf6ffffc5fa1005"
        "86f88f08c4c17a59074889dfc5f057c9e8f10c0000c5fa100d6df88f08c4c1725907c4c172594f044889dfe8d60c0000c5fa100552f8"
        "8f08c4c17a594f044889dfc5f857c0e8bc0c0000")),
    (0x1EF3240, bytes.fromhex(
        "554889e541574156534883ec384c8b3d546d4f084889fb4889fa89d94881e200f0ffff81e1ff0f00004883c1d0498b0748c1e90369c9"
        "398ee338488945e0488b4220488b44c82866837808020f855a020000488b88900000004885c90f844a0200004805900000004889caf6"
        "c1010f85780100004883c210f6c101480f44d0488b124885d20f847301000089d74889d681e7ff0f00004881e600f0ffff4883c7d04c"
        "8b462048c1ef0369ff398ee338498b7cf82866837f08030f853f0100004829f2488b4e204883c2d048c1ea0369c2398ee338488b44c1"
        "2866837808030f85c801000048c745d800000000c5f81345c8c5f82945b04c8bb0900000004d85f60f84a6010000498b7e58488b07ff"
        "501885c00f8494010000498b7e584c8d75d0be010000004c89f2488b07ff5028498b7e084885ff0f8471010000488b77104885f60f84"
        "3b010000488b064c8d75c04c89f7ff5030c4c279350ec4e27959054d10da074c8d75d0488d55c84889df498b46084c89f6c5f1ebc8c5"
        "f15cc0c4e279180dc68ed807c5f95ac0c5f859c1c5f85e45b0c5f057c9c5f859c9c5f816d1c5f8c6c111c5e8c6d108c5f8c6c152c5f8"
        "114030c5f8115020e8239048ff498b7e084889c34885ff7405e8721661fe498b07483b45e0750e4889d84883c4385b415e415f5dc3e8"
        "d65507070f0b")),
    (0x8CF121C, bytes.fromhex(
        "488d05adc25e01c5f057c949890e4d897e10c4c17a7f4618f041ff470849890641895e28c4e279334590c5f8289570ffffff8b45bcc4"
        "c179d6462c")),
]
