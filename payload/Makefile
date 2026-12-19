# GTAVI XML Patch payload (prospero-clang, ps5-payload-sdk).
# patches.h is generated: python3 tools/gen_payload.py
# vt/ is ViceTuner v1.32 (HSgod). vt/fg_runtime_blob.h and vt/fg_shader_blob.h are committed;
# they were generated with the rules of ViceTuner's own src/Makefile (fg_runtime.c, fg_blend.s).
ifeq ($(PS5_PAYLOAD_SDK),)
    ifneq ($(MAKECMDGOALS),clean)
        $(error PS5_PAYLOAD_SDK is undefined)
    endif
else
    include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
endif

ELF := GTAVI_XML_Patch.elf
CFLAGS := -Wall -Wextra -Werror -Os -I. -Icore -Ivt
LIBS := -lSceSystemService -lSceUserService
SRCS := main.c core/ps5_sys.c core/ptwalk.c vt/vt_thread.c
OBJS := $(SRCS:.c=.o)
HDRS := patches.h core/ps5_sys.h core/proc_io.h core/ptwalk.h vt/gtavi-unlockfps.c vt/fg_runtime.h vt/fg_runtime_blob.h vt/fg_shader_blob.h

all: $(ELF)

%.o: %.c $(HDRS)
	$(CC) $(CFLAGS) -c $< -o $@

$(ELF): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) $(LIBS) -o $@
	$(STRIP) --strip-unneeded $@ || true

clean:
	rm -f $(OBJS) $(ELF)

.PHONY: all clean
