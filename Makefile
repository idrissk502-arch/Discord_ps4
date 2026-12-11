# discord_ps4 - OpenOrbis PS4 Toolchain Makefile (Linux / GitHub Actions)
# No tabs needed: recipe lines start with ">"
.RECIPEPREFIX := >

TARGET     := discord_ps4
TITLE_ID   := BREW00001
CONTENT_ID := IV0000-$(TITLE_ID)_00-DISCORDPS4000000

ifndef OO_PS4_TOOLCHAIN
$(error OO_PS4_TOOLCHAIN is not set)
endif

TOOLCHAIN := $(OO_PS4_TOOLCHAIN)
BINDIR    := $(TOOLCHAIN)/bin/linux
INTDIR    := build
IMGUI_DIR := third_party/imgui

CC  := clang
CXX := clang++
LD  := ld.lld

ifneq ($(MAKECMDGOALS),clean)
ifeq ($(wildcard $(IMGUI_DIR)/imgui.cpp),)
$(error Dear ImGui not found in $(IMGUI_DIR))
endif
ifeq ($(wildcard $(TOOLCHAIN)/include/SDL2/SDL.h),)
$(error SDL2 headers not found in $(TOOLCHAIN)/include/SDL2)
endif
ifeq ($(wildcard sce_sys/param.sfo),)
$(error sce_sys/param.sfo missing)
endif
endif

# Only ImGui core is compiled: we use our own renderer (src/soft_renderer.h)
# and our own pad input (src/pad_input.h), not ImGui's SDL backends.
APP_SRC   := $(wildcard src/*.cpp)
IMGUI_SRC := $(IMGUI_DIR)/imgui.cpp \
             $(IMGUI_DIR)/imgui_draw.cpp \
             $(IMGUI_DIR)/imgui_tables.cpp \
             $(IMGUI_DIR)/imgui_widgets.cpp

OBJS := $(patsubst %.cpp,$(INTDIR)/%.o,$(APP_SRC) $(IMGUI_SRC))

LIBS := -lSDL2 -lc -lc++ -lkernel \
        -lSceVideoOut -lScePad -lSceUserService -lSceSysmodule \
        -lSceSystemService -lSceAudioOut

CFLAGS := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -c \
          -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include

CXXFLAGS := $(CFLAGS) -std=c++17 -isystem $(TOOLCHAIN)/include/c++/v1 \
            -I$(TOOLCHAIN)/include/SDL2 -I$(IMGUI_DIR) -Isrc \
            -DIMGUI_DISABLE_FILE_FUNCTIONS

LDFLAGS := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x --eh-frame-hdr \
           -L$(TOOLCHAIN)/lib $(LIBS) $(TOOLCHAIN)/lib/crt1.o

PKG_FILES := eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png \
             sce_module/libc.prx sce_module/libSceFios2.prx

.PHONY: all clean

all: $(CONTENT_ID).pkg

$(CONTENT_ID).pkg: pkg.gp4
> 	$(BINDIR)/PkgTool.Core pkg_build pkg.gp4 .
