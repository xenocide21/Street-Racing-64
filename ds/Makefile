# needs BlocksDS (wf-pacman -S blocksds-toolchain). data/world.bin comes from: python3 tools/convert.py <folder of Street-Racing-64>
NAME := StreetRacer64Pocket
GAME_TITLE := Street Racer 64: Pocket
GAME_SUBTITLE := Test 10
GAME_AUTHOR := xenocide21
export BLOCKSDS ?= /opt/wonderful/thirdparty/blocksds/core
SOURCEDIRS := source
CFLAGS += -include source/fast.h
NITROFSDIR := nitro
include $(BLOCKSDS)/sys/default_makefiles/rom_arm9/Makefile
# an original R4 wants the small header of older homebrew
NDSTOOL_ARGS += -h 0x200 -uc 0

# the city data is pulled in by world.s, which make cannot see
$(shell [ data/world.bin -nt source/world.s ] && touch source/world.s)
