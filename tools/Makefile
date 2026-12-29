# Builds the tools that run on the head unit. Requires CeGCC: https://github.com/MaxKellermann/cegcc-build
#
#   make -C tools                                 with CeGCC in ~/cegcc
#   make -C tools CROSS=/path/bin/arm-mingw32ce-  with CeGCC in another folder
#
# Each tool goes to build/NAME, with the same folders it has on the SD card.

CROSS  ?= $(HOME)/cegcc/bin/arm-mingw32ce-
OUTPUT := ../build
CFLAGS := -std=gnu99 -O2 -Wall -Wextra -mtune=arm1136j-s -marm -mno-unaligned-access
WINCE  := -DUNICODE -D_UNICODE -D_WIN32_WCE=0x600 -static-libgcc
# reader.dll runs inside the device manager and imports nothing
DRIVER := -ffreestanding -fno-builtin -nostdlib -shared -Wl,-e,DllEntry -Wl,--image-base,0x01000000

.PHONY: all recorder memory_dump file_collector clean
all: recorder memory_dump file_collector

recorder: DIR := $(OUTPUT)/recorder/Recorder/I9
recorder:
	@mkdir -p $(DIR)
	@cp $@/RR_AUTORUN.mscr $(OUTPUT)/$@/
	$(CROSS)dlltool -d $@/coredll.def -l $(OUTPUT)/$@/libcoredll_ordinals.a
	$(CROSS)gcc $(CFLAGS) $(WINCE) -shared -o $(DIR)/recorder.dll $@/recorder.c $@/recorder.def $(OUTPUT)/$@/libcoredll_ordinals.a
	$(CROSS)strip --strip-unneeded $(DIR)/recorder.dll
	@rm $(OUTPUT)/$@/libcoredll_ordinals.a

memory_dump: DIR := $(OUTPUT)/memory_dump/Dump
memory_dump:
	@mkdir -p $(DIR)
	@cp $@/RR_AUTORUN.mscr $(OUTPUT)/$@/
	$(CROSS)gcc $(CFLAGS) $(WINCE) -o $(DIR)/dump.exe $@/dump.c
	$(CROSS)strip $(DIR)/dump.exe
	$(CROSS)gcc $(CFLAGS) $(DRIVER) -o $(DIR)/reader.dll $@/reader.c
	$(CROSS)strip $(DIR)/reader.dll

file_collector: DIR := $(OUTPUT)/file_collector/Collector
file_collector:
	@mkdir -p $(DIR)
	@cp $@/RR_AUTORUN.mscr $(OUTPUT)/$@/
	$(CROSS)gcc $(CFLAGS) $(WINCE) -o $(DIR)/collector.exe $@/collector.c
	$(CROSS)strip $(DIR)/collector.exe

clean:
	rm -rf $(OUTPUT)/recorder $(OUTPUT)/memory_dump $(OUTPUT)/file_collector
