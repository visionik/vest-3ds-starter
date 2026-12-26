.SUFFIXES:

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment, or run scripts/build-arcade2d.sh")
endif

TOPDIR ?= $(CURDIR)
include $(DEVKITARM)/3ds_rules

TARGET      := vest_arcade2d_native
BUILD       := build
SOURCES     := source generated
DATA        := ../assets
INCLUDES    := generated

APP_TITLE       := Vest Star Catcher 2D
APP_DESCRIPTION := Native ARMv6K LLVM Vest 60fps 2D arcade game
APP_AUTHOR      := Viz

ARCH        := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS      := -g -Wall -Wno-attributes -Wno-unused-function -O2 -mword-relocations -ffunction-sections $(ARCH) $(INCLUDE) -D__3DS__
ASFLAGS     := -g $(ARCH)
LDFLAGS     := -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)

LIBS        := $(TOPDIR)/generated/arcade2d_llvm.o -lcitro2d -lcitro3d -lctru -lm
LIBDIRS     := $(CTRULIB)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT   := $(CURDIR)/$(TARGET)
export TOPDIR   := $(CURDIR)
export LD       := $(CC)
export VPATH    := $(CURDIR)/source $(CURDIR)/generated $(CURDIR)/../assets
export DEPSDIR  := $(CURDIR)/$(BUILD)

CFILES      := main_2d.c verin_rt.c verin_sys_3ds.c
T3SFILES    := sprites.t3s
OFILES_SRC  := $(CFILES:.c=.o)
OFILES_BIN  := $(T3SFILES:.t3s=.t3x.o)
export OFILES   := $(OFILES_BIN) $(OFILES_SRC)
export HFILES   := $(T3SFILES:.t3s=_t3x.h)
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

sprites.t3x.o sprites_t3x.h : sprites.t3s
	@echo $(notdir $<)
	@tex3ds -i $< -H sprites_atlas.h -o sprites.t3x
	@bin2s -a 4 -H sprites_t3x.h sprites.t3x | $(PREFIX)as -o sprites.t3x.o

-include $(DEPENDS)

endif
