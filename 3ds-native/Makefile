.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment, or run scripts/build-native-3ds.sh")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

TARGET      := vest_tunnel3d_native
BUILD       := build
SOURCES     := source generated ../3ds/source
DATA        := ../assets
INCLUDES    := generated ../3ds/generated

APP_TITLE       := Vest Tunnel Runner (Native)
APP_DESCRIPTION := Native ARMv6K LLVM Vest stereoscopic 3D game
APP_AUTHOR      := Viz

ARCH        := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS      := -g -Wall -Wno-attributes -Wno-unused-function -O2 -mword-relocations -ffunction-sections $(ARCH) $(INCLUDE) -D__3DS__
ASFLAGS     := -g $(ARCH)
LDFLAGS     := -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS        := $(TOPDIR)/generated/tunnel3d_llvm.o -lcitro2d -lcitro3d -lctru -lm
LIBDIRS     := $(CTRULIB)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT   := $(CURDIR)/$(TARGET)
export TOPDIR   := $(CURDIR)
export LD       := $(CC)
export VPATH    := $(CURDIR)/source $(CURDIR)/generated $(CURDIR)/../3ds/source $(CURDIR)/../assets
export DEPSDIR  := $(CURDIR)/$(BUILD)

CFILES      := main_native.c verin_rt.c verin_sys_3ds.c
PICAFILES   := vshader.v.pica
T3SFILES    := sprites.t3s
PNGTEXFILES := tile.png
OFILES_SRC  := $(CFILES:.c=.o)
OFILES_BIN  := $(PICAFILES:.v.pica=.shbin.o) $(T3SFILES:.t3s=.t3x.o) $(PNGTEXFILES:.png=.t3x.o)
export OFILES   := $(OFILES_BIN) $(OFILES_SRC)
export HFILES   := $(PICAFILES:.v.pica=_shbin.h) $(T3SFILES:.t3s=_t3x.h) $(PNGTEXFILES:.png=_t3x.h)
export INCLUDE  := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                   $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
                   -I$(CURDIR)/$(BUILD)
export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

.PHONY: $(BUILD) clean all

all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@rm -fr $(BUILD) $(TARGET).3dsx $(TARGET).elf $(TARGET).smdh

else

DEPENDS := $(OFILES:.o=.d)

$(OUTPUT).3dsx: $(OUTPUT).elf
$(OFILES_SRC): $(HFILES)
$(OUTPUT).elf: $(OFILES)

define shader-as
	$(eval CURBIN := $*.shbin)
	$(eval CURHDR := $*_shbin.h)
	picasso -o $(CURBIN) $<
	bin2s -a 4 -H $(CURHDR) $(CURBIN) | $(PREFIX)as -o $@
endef

%.shbin.o %_shbin.h : %.v.pica
	@echo $(notdir $<)
	@$(shader-as)

sprites.t3x.o sprites_t3x.h : sprites.t3s
	@echo $(notdir $<)
	@tex3ds -i $< -H sprites_atlas.h -o sprites.t3x
	@bin2s -a 4 -H sprites_t3x.h sprites.t3x | $(PREFIX)as -o sprites.t3x.o

tile.t3x.o tile_t3x.h : tile.png
	@echo $(notdir $<)
	@tex3ds -f rgba8888 -z auto -o tile.t3x $<
	@bin2s -a 4 -H tile_t3x.h tile.t3x | $(PREFIX)as -o tile.t3x.o

-include $(DEPENDS)

endif
