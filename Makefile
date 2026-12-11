# discord_ps4 - OpenOrbis PS4 Toolchain
.RECIPEPREFIX := >

TARGET := discord_ps4
TITLE_ID := BREW00001
CONTENT_ID := IV0000-$(TITLE_ID)_00-DISCORDPS4000000

ifndef OO_PS4_TOOLCHAIN
$(error OO_PS4_TOOLCHAIN is not set)
endif

TOOLCHAIN := $(OO_PS4_TOOLCHAIN)
BINDIR := $(TOOLCHAIN)/bin/linux
INTDIR := build
IMGURI_DIR := third_party/imgui

CC := clang
CXX := clang++
LD := ld.lld

ifneq ($(MAKECMDGOALS),clean)
ifeq ($(wildcard $(IMGURI_DIR)/imgui.cpp),)
$(error Dear ImGui not found in $(IMGURI_DIR))
endif
ifeq ($(wildcard $(TOOLCHAIN)/include/SDL2/SDL.h),)
$(error SDL2 headers not found in $(TOOLCHAIN))
endif
ifeq ($(wildcard sce_sys/param.sfo),)
$(error sce_sys/param.sfo missing)
endif
endif

APP_SRC := $(wildcard src/*.cpp)
IMGURI_SRC := $(IMGURI_DIR)/imgui.cpp \
              $(IMGURI_DIR)/imgui_draw.cpp \
              $(IMGURI_DIR)/imgui_tables.cpp \
              $(IMGURI_DIR)/imgui_widgets.cpp \
              $(IMGURI_DIR)/backends/imgui_impl_sdl2.cpp

OBJS := $(patsubst %.cpp,$(INTDIR)/%.o,$(APP_SRC) $(IMGURI_SRC))

LIBS := -lSDL2 -lc -lc++ -lkernel \
        -lSceVideoOut -lScePad -lSceUserService \
        -lSceSystemService -lSceAudioOut

CFLAGS := --target=x86_64-pc-freebsd12-elf \
          -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include

CXXFLAGS := $(CFLAGS) -std=c++17 -isystem $(TOOLCHAIN)/include \
            -I$(TOOLCHAIN)/include/SDL2 -I$(IMGURI_DIR) -I$(IMGURI_DIR)/backends -Isrc \
            -DIMGUI_DISABLE_FILE_FUNCTIONS $(CXXFLAGS_EXTRA)

LDFLAGS := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x \
           -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o

.PHONY: all clean

all: $(CONTENT_ID).pkg

$(INTDIR)/%.o: %.cpp
> mkdir -p $(dir $@)
> $(CXX) $(CXXFLAGS) -c $< -o $@

$(INTDIR)/$(TARGET).elf: $(OBJS)
> mkdir -p $(dir $@)
> $(LD) $(LDFLAGS) $(OBJS) -o $@

eboot.bin: $(INTDIR)/$(TARGET).elf
> $(BINDIR)/create-fself -in $< -out $@ -ptype fake

$(CONTENT_ID).pkg: eboot.bin pkg.gp4
> $(BINDIR)/PkgTool.Core pkg_build pkg.gp4 .

clean:
> rm -rf $(INTDIR) eboot.bin $(CONTENT_ID).pkg
