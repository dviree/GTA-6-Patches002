# GTAVI XML Patch payload (prospero-clang, ps5-payload-sdk).
# patches.h is generated: python3 tools/gen_payload.py
ifeq ($(PS5_PAYLOAD_SDK),)
    ifneq ($(MAKECMDGOALS),clean)
        $(error PS5_PAYLOAD_SDK is undefined)
    endif
else
    include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
endif

ELF := GTAVI_XML_Patch.elf
# Version shown in the notification and config: the release tag without "v" (set by CI).
XP_VERSION ?= dev
CFLAGS := -Wall -Wextra -Werror -Os -I. -Icore -DXP_VERSION='"$(XP_VERSION)"'
LIBS := -lSceSystemService -lSceUserService -lSceAppInstUtil
SRCS := main.c core/ps5_sys.c core/ptwalk.c
# FGNG 1.0.0 (third_party/fgng, GPL-3.0-or-later): its loader code, built with its own flags; its main() is fgng_main
FG := third_party/fgng
FG_C := loader/main.c loader/inject.c loader/life.c loader/blackbox.c loader/place.c loader/sensors.c loader/uiscan.c \
        loader/text.c games/games.c games/gta6/game.c common/ng_switch.c loader/patch.c loader/xml.c games/patch_sets.c \
        games/gta6/patches.c games/gta6/patches_gen.c games/gta6/patches_vipatch.c loader/gametab.c loader/reset.c \
        games/gametabs.c games/gta6/gametab_gen.c loader/extras.c loader/hitch.c loader/preset.c loader/report.c \
        loader/screen.c loader/timeline.c loader/restart.c loader/live.c loader/budget.c loader/web.c common/ng_qr.c \
        webui_bin.c
FG_OBJS := $(addprefix $(FG)/,$(FG_C:.c=.o))
FG_CFLAGS := -Wall -Wextra -Werror -Os -ffunction-sections -fdata-sections -DNG_SWITCH_TEXT
OBJS := $(SRCS:.c=.o) fgng_blobs.o $(FG_OBJS)
HDRS := patches.h fg.h radio.h web.h web_ui.h tile.h snow.h update.h core/ps5_sys.h core/proc_io.h core/ptwalk.h

all: $(ELF)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

fgng_blobs.o: fgng_blobs.S $(wildcard $(FG)/bin/*)
	$(CC) -c $< -o $@

$(FG)/loader/main.o: $(FG)/loader/main.c $(wildcard $(FG)/*/*.h $(FG)/games/gta6/*.h $(FG)/switches/*)
	$(CC) $(FG_CFLAGS) -Dmain=fgng_main -c $< -o $@

$(FG)/%.o: $(FG)/%.c $(wildcard $(FG)/*/*.h $(FG)/games/gta6/*.h $(FG)/switches/*)
	$(CC) $(FG_CFLAGS) -c $< -o $@

$(ELF): $(OBJS)
	$(CC) $(CFLAGS) -Wl,--gc-sections $(OBJS) $(LIBS) -o $@
	$(STRIP) --strip-unneeded $@ || true

clean:
	rm -f $(OBJS) $(ELF)

.PHONY: all clean
