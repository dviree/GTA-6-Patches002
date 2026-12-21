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
OBJS := $(SRCS:.c=.o) fgng_blob.o
HDRS := patches.h radio.h web.h web_ui.h tile.h snow.h update.h core/ps5_sys.h core/proc_io.h core/ptwalk.h

all: $(ELF)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

fgng_blob.o: fgng_blob.S third_party/ps5-fg-ng.elf
	$(CC) -c $< -o $@

$(ELF): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) $(LIBS) -o $@
	$(STRIP) --strip-unneeded $@ || true

clean:
	rm -f $(OBJS) $(ELF)

.PHONY: all clean
