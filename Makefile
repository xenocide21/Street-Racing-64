ROMNAME := street_racing_64
BUILD_DIR = build
LIBDRAGON_PREVIEW = 2

ifeq ($(N64_INST),)
  $(error N64_INST is not set: point it at your libdragon install)
endif
# without it a real console can stop for good, see README.md; no emulator shows that
ifeq ($(shell grep -c SYNC_FULL_GUARD $(N64_INST)/mips64-elf/include/rsp_queue.inc),0)
  $(error this libdragon can stop a real console: update it to 73df9c6 or later of github.com/xenocide21/libdragon (preview), install it again, then clean, build and install Tiny3D again)
endif
include $(N64_INST)/include/n64.mk
include $(N64_INST)/include/t3d.mk

N64_CFLAGS += -std=gnu2x -O2 -Isrc -Wno-error
N64_CFLAGS += $(DEFS)
N64_LDFLAGS += --wrap=__rsp_crash     # src/hang.c
ifneq ($(BENCH),)
  N64_CFLAGS += -DAUTOBENCH
endif
ifneq ($(TRAFFIC),)
  N64_CFLAGS += -DTRAFFIC=$(TRAFFIC)
endif

SRC := $(wildcard src/*.c)
GFX := $(wildcard assets/gfx/*.png)
gfxname = $(firstword $(subst ., ,$(basename $(notdir $(1)))))
SPRITES := $(foreach f,$(GFX),filesystem/gfx/$(call gfxname,$(f)).sprite)
SOUNDS := $(patsubst assets/audio/%.wav,filesystem/audio/%.wav64,$(wildcard assets/audio/*.wav))
FONTS := filesystem/fonts/small.font64 filesystem/fonts/big.font64 filesystem/fonts/head.font64
ASSETS := $(SPRITES) $(SOUNDS) $(FONTS) filesystem/city.bin filesystem/track.bin filesystem/hills.bin filesystem/highway.bin filesystem/airport.bin filesystem/drift.bin filesystem/derby.bin filesystem/rally.bin filesystem/hall.bin filesystem/cars.bin filesystem/carbits.bin filesystem/engines.bin filesystem/radio.bin filesystem/horns.bin

all: $(ROMNAME).z64
	python3 tools/netcart_tag.py $(ROMNAME).z64 "STREET RACER 64"
.PHONY: all clean assets

# name.format.png: the format is part of the file name; road textures get mipmaps so they don't shimmer
PLAINMAPS := map trackmap hillmap hwaymap airmap driftmap derbymap rallymap
MIPS := road4 road2 asph walk grass xwalk bays track hway apron dirt
define sprite_rule
filesystem/gfx/$(call gfxname,$(1)).sprite: $(1)
	@mkdir -p filesystem/gfx $(BUILD_DIR)/gfx
	@echo "    [SPRITE] $$@"
	@cp $$< $(BUILD_DIR)/gfx/$(call gfxname,$(1)).png
	@$(N64_MKSPRITE) -f $$(shell echo $(word 2,$(subst ., ,$(notdir $(1)))) | tr a-z A-Z) $(if $(filter $(call gfxname,$(1)),$(MIPS)),-m BOX) $(if $(filter $(call gfxname,$(1)),$(PLAINMAPS)),-c 0) -o filesystem/gfx $(BUILD_DIR)/gfx/$(call gfxname,$(1)).png
endef
$(foreach f,$(GFX),$(eval $(call sprite_rule,$(f))))

# the music plays from the cartridge as it goes, packed four to one
filesystem/audio/film.wav64 filesystem/audio/title.wav64: filesystem/audio/%.wav64: assets/audio/%.wav
	@mkdir -p $(dir $@)
	@echo "    [MUSIC] $@"
	@$(N64_AUDIOCONV) --wav-compress 1 $(if $(filter title,$*),--wav-loop true) -o $(dir $@) $<
filesystem/audio/%.wav64: assets/audio/%.wav
	@mkdir -p $(dir $@)
	@echo "    [AUDIO] $@"
	@$(N64_AUDIOCONV) --wav-compress 0 -o $(dir $@) $<
filesystem/fonts/small.font64: assets/fonts/Silkscreen-Regular.ttf
	@mkdir -p $(dir $@); $(N64_MKFONT) --monochrome --outline 1 -s 8 -o $(BUILD_DIR) $< && mv $(BUILD_DIR)/Silkscreen-Regular.font64 $@
filesystem/fonts/big.font64: assets/fonts/SairaStencilOne-Regular.ttf
	@mkdir -p $(dir $@) $(BUILD_DIR)/b; $(N64_MKFONT) --outline 1 -s 21 -o $(BUILD_DIR)/b $< && mv $(BUILD_DIR)/b/SairaStencilOne-Regular.font64 $@
filesystem/fonts/head.font64: assets/fonts/SairaStencilOne-Regular.ttf
	@mkdir -p $(dir $@) $(BUILD_DIR)/h; $(N64_MKFONT) --outline 1 -s 13 -o $(BUILD_DIR)/h $< && mv $(BUILD_DIR)/h/SairaStencilOne-Regular.font64 $@
# not compressed: the engines and the radio are read piece by piece, and the worlds go straight to their place in memory
PLAIN := $(patsubst %,filesystem/%.bin,engines radio horns city track hills highway airport drift derby rally hall carbits)
$(PLAIN): filesystem/%.bin: assets/data/%.bin
	@mkdir -p filesystem; echo "    [DATA] $@"; cp $< $@
filesystem/%.bin: assets/data/%.bin
	@mkdir -p filesystem; echo "    [DATA] $@"; $(N64_BINDIR)/mkasset -c 2 -o filesystem $<

# rebuild everything the scripts make (needs python3 with numpy and Pillow)
assets:
	python3 tools/gen_tex.py
	python3 tools/gen_city.py
	python3 tools/gen_track.py
	python3 tools/gen_hills.py
	python3 tools/gen_highway.py
	python3 tools/gen_airport.py
	python3 tools/gen_drift.py
	python3 tools/gen_derby.py
	python3 tools/gen_rally.py
	python3 tools/rooster.py
	python3 tools/world_map.py
	python3 tools/gen_hall.py
	python3 tools/gen_car.py
	python3 tools/gen_audio.py
	python3 tools/gen_music.py

$(BUILD_DIR)/$(ROMNAME).dfs: $(ASSETS)
$(BUILD_DIR)/$(ROMNAME).elf: $(SRC:src/%.c=$(BUILD_DIR)/src/%.o)
$(ROMNAME).z64: N64_ROM_TITLE = "Street Racer 64"
$(ROMNAME).z64: N64_ROM_EXPANSIONPAK = required
$(ROMNAME).z64: N64_ROM_SAVETYPE = sram256k
$(ROMNAME).z64: $(BUILD_DIR)/$(ROMNAME).dfs

clean:
	rm -rf build build_* filesystem *.z64
-include $(wildcard $(BUILD_DIR)/src/*.d)
