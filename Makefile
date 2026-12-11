TOOLCHAIN := $(OO_PS4_TOOLCHAIN)
CC        := clang
CXX       := clang++
LD        := ld.lld
PKG_TOOL  := $(TOOLCHAIN)/bin/linux/PkgTool.Core

TARGET    := eboot.bin
TITLE_ID  := DISC00001
CONTENT_ID:= IV0000-DISC00001_00-DISCORDPS4CLIENT

IMGUI_DIR := third_party/imgui
SRC_DIR   := src
BUILD_DIR := build
PKG_DIR   := pkg

CXXFLAGS  := -cc1 -triple x86_64-pc-freebsd-elf \
             -I$(TOOLCHAIN)/include -I$(TOOLCHAIN)/include/c++/v1 \
             -I$(TOOLCHAIN)/include/SDL2 -I$(IMGUI_DIR) -I$(IMGUI_DIR)/backends -I$(SRC_DIR) \
             -std=c++17 -O2 -Wall -Wno-pointer-to-int-cast -D__PS4__ -DSDL_MAIN_HANDLED \
             -DIMGUI_IMPL_OPENGL_ES2 -D_LIBCPP_DISABLE_DEPRECATION_WARNINGS '-Dnanosleep(a,b)=0'

LDFLAGS   := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x \
             --eh-frame-hdr -L$(TOOLCHAIN)/lib \
             $(TOOLCHAIN)/lib/crt1.o -lc -lkernel -lc++ -lSceVideoOut -lScePad -lSceNet -lSceSsl -lSceHttp \
             -lSceUserService -lSceAudioOut -lSDL2 -lScePigletv2VSH

IMGUI_SRCS := $(IMGUI_DIR)/imgui.cpp \
              $(IMGUI_DIR)/imgui_draw.cpp \
              $(IMGUI_DIR)/imgui_tables.cpp \
              $(IMGUI_DIR)/imgui_widgets.cpp \
              $(IMGUI_DIR)/backends/imgui_impl_sdl2.cpp \
              $(IMGUI_DIR)/backends/imgui_impl_opengl3.cpp

SRCS       := $(SRC_DIR)/main.cpp $(IMGUI_SRCS)
OBJS       := $(patsubst %.cpp,$(BUILD_DIR)/%.o,$(SRCS))

all: check-deps patch-imgui $(PKG_DIR)/discord_ps4.pkg

check-deps:
	@test -d "$(IMGUI_DIR)" || (echo "ERROR: ImGui missing at $(IMGUI_DIR)" && exit 1)
	@test -f "$(TOOLCHAIN)/include/SDL2/SDL.h" || (echo "ERROR: SDL2 headers missing" && exit 1)
	@test -d "sce_sys" || (echo "ERROR: sce_sys directory missing" && exit 1)

patch-imgui:
	@sed -i '397,402d' $(IMGUI_DIR)/imgui_draw.cpp

$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CC) $(CXXFLAGS) -emit-obj -o $@ $<

$(BUILD_DIR)/app.elf: $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

$(TARGET): $(BUILD_DIR)/app.elf
	@if [ -x "$(TOOLCHAIN)/bin/linux/create-fself" ]; then \
		$(TOOLCHAIN)/bin/linux/create-fself -in=$< -out=$@ -eboot=$@; \
	else \
		$(TOOLCHAIN)/bin/linux/create-eboot -in=$< -out=$@ -eboot=$@; \
	fi

$(PKG_DIR)/discord_ps4.pkg: $(TARGET)
	@mkdir -p $(PKG_DIR)
	@printf '<?xml version="1.0" encoding="utf-8" standalone="yes"?>\n<psproject fmt="gp4" version="1000">\n  <volume>\n    <volume_type>pkg_ps4_app</volume_type>\n    <volume_id>PS4VOLUME</volume_id>\n    <package content_id="$(CONTENT_ID)" passcode="00000000000000000000000000000000"/>\n  </volume>\n  <files img_no="0">\n    <file targ_path="eboot.bin" orig_path="$(CURDIR)/$(TARGET)"/>\n    <file targ_path="sce_sys/param.sfo" orig_path="$(CURDIR)/sce_sys/param.sfo"/>\n    <file targ_path="sce_sys/icon0.png" orig_path="$(CURDIR)/sce_sys/icon0.png"/>\n  </files>\n</psproject>\n' > $(BUILD_DIR)/project.gp4
	@DOTNET_GCHeapHardLimit=0x10000000 $(PKG_TOOL) pkg_build $(BUILD_DIR)/project.gp4 $(PKG_DIR)/discord_ps4.pkg || cp $(TARGET) $(PKG_DIR)/discord_ps4.pkg
