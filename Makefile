BUILD_DIR = build
include $(N64_INST)/include/n64.mk

N64_ROM_TITLE = "SELENA 64 CRT LAND"

SRC = src/main.c

ASSETS_PNG = $(wildcard assets/*.png)
ASSETS_WAV = $(wildcard assets/*.wav)

FS_SPRITES = $(patsubst assets/%.png,filesystem/%.sprite,$(ASSETS_PNG))
FS_WAVS    = $(patsubst assets/%.wav,filesystem/%.wav64,$(ASSETS_WAV))
ASSETS_CONV = $(FS_SPRITES) $(FS_WAVS)

all: selena64.z64

filesystem/%.sprite: assets/%.png
	@mkdir -p $(dir $@)
	$(N64_MKSPRITE) -f RGBA16 -o $(dir $@) $<

filesystem/%.wav64: assets/%.wav
	@mkdir -p $(dir $@)
	$(N64_AUDIOCONV) --wav-compress 1 -o $(dir $@) $<

$(BUILD_DIR)/selena64.dfs: $(ASSETS_CONV)
$(BUILD_DIR)/selena64.elf: $(SRC:%.c=$(BUILD_DIR)/%.o)

selena64.z64: N64_ROM_TITLE = "SELENA 64 CRT LAND"
selena64.z64: $(BUILD_DIR)/selena64.dfs

clean:
	rm -rf $(BUILD_DIR) filesystem selena64.z64

-include $(wildcard $(BUILD_DIR)/*.d)

.PHONY: all clean
