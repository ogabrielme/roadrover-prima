# make -C examples          builds listener.exe and ports.dll (used by the simulator). Requires CeGCC, see tools/README.md
# make -C examples test     runs the tests on the PC

CROSS  ?= $(HOME)/cegcc/bin/arm-mingw32ce-
OUTPUT := ../build/examples
CFLAGS := -std=gnu99 -O2 -Wall -Wextra
WINCE  := -mtune=arm1136j-s -marm -mno-unaligned-access -DUNICODE -D_UNICODE -D_WIN32_WCE=0x600 -static-libgcc

.PHONY: all test
all:
	@mkdir -p $(OUTPUT)/Listener
	@cp RR_AUTORUN.mscr $(OUTPUT)/
	$(CROSS)gcc $(CFLAGS) $(WINCE) -o $(OUTPUT)/Listener/listener.exe mcu_listener.c mcu.c
	$(CROSS)strip $(OUTPUT)/Listener/listener.exe
	$(CROSS)gcc $(CFLAGS) $(WINCE) -shared -Wl,--export-all-symbols -o $(OUTPUT)/ports.dll i2c.c gpio.c

test:
	@mkdir -p $(OUTPUT)
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined -o $(OUTPUT)/test_mcu tests/test_mcu.c mcu.c
	$(CC) $(CFLAGS) -g -fsanitize=address,undefined -o $(OUTPUT)/test_bcsp tests/test_bcsp.c bcsp.c
	$(OUTPUT)/test_mcu
	$(OUTPUT)/test_bcsp
