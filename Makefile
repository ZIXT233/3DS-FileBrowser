#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------

ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>devkitARM")
endif

TOPDIR ?= $(CURDIR)
# 3DSX 在 Homebrew Launcher 中显示的名称与描述（smdhtool 用）
APP_TITLE       := 3DS File Browser
APP_DESCRIPTION := A HTTP file manager for Nintendo 3DS
APP_AUTHOR      := ZIXT
include $(DEVKITARM)/3ds_rules

TARGET		:=	3ds-filebrowser
BUILD		:=	build
SOURCES		:=	framework app helper libs
DATA		:=
INCLUDES	:=	framework app helper libs
ASSETS		:=
# ROMFS 目录（相对项目根），用于打包内置只读资源到 3DSX
ROMFS		:=	romfs

ARCH	:=	-march=armv6k -mtune=mpcore -mfloat-abi=hard
CFLAGS	:=	-g -Wall -O2 -mword-relocations \
			-fomit-frame-pointer -ffunction-sections \
			$(ARCH)
CFLAGS	+=	$(INCLUDE) -D__3DS__
CXXFLAGS	:= $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++11 -Wno-abi
ASFLAGS	:=	-g $(ARCH)
LDFLAGS	=	-specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(notdir $*.map)
LIBS	:= -lcitro2d -lcitro3d -lctru -lm
LIBDIRS	:= $(CTRULIB) $(DEVKITPRO)/libctru

#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)
export TOPDIR	:=	$(CURDIR)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
			$(foreach dir,$(DATA),$(CURDIR)/$(dir)) \
			$(foreach dir,$(ASSETS),$(CURDIR)/$(dir))
export DEPSDIR	:=	$(CURDIR)/$(BUILD)

CFILES		:=	$(filter-out test.c bench.c cJSON_Utils.c,$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c))))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

export OFILES	:=	$(addsuffix .o,$(BINFILES)) \
			$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export INCLUDE	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
			-I$(CURDIR)/$(BUILD)

export LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

# 3DSX 图标：优先用 meta/icon.png（与 CIA 共用），否则项目根目录 TARGET.png 或 icon.png
ifeq ($(strip $(ICON)),)
	ifneq (,$(wildcard $(TOPDIR)/meta/icon.png))
		export APP_ICON := $(TOPDIR)/meta/icon.png
	else
		icons := $(wildcard $(TOPDIR)/*.png)
		ifneq (,$(findstring $(TARGET).png,$(icons)))
			export APP_ICON := $(TOPDIR)/$(TARGET).png
		else
			ifneq (,$(findstring icon.png,$(icons)))
				export APP_ICON := $(TOPDIR)/icon.png
			endif
		endif
	endif
else
	export APP_ICON := $(TOPDIR)/$(ICON)
endif

ifeq ($(strip $(NO_SMDH)),)
	export _3DSXFLAGS += --smdh=$(CURDIR)/$(TARGET).smdh
endif

ifneq ($(ROMFS),)
	export _3DSXFLAGS += --romfs=$(CURDIR)/$(ROMFS)
endif

# CIA 打包：图标/横幅取自 meta/；需安装 makerom、bannertool
CIA_RSF     := $(TOPDIR)/meta/3ds-filebrowser-cia.rsf
CIA_ICON    := $(TOPDIR)/meta/icon.png
CIA_BANNER  := $(TOPDIR)/meta/banner.png
CIA_BANNER_WAV := $(TOPDIR)/meta/banner.wav
CIA_ICN     := $(TOPDIR)/$(BUILD)/cia_icon.icn
CIA_BNR     := $(TOPDIR)/$(BUILD)/cia_banner.bnr
# 作者/发行商（主机菜单显示）：在 Makefile 改此处，或 make cia CIA_PUBLISHER="你的名字"
CIA_PUBLISHER ?= ZIXT
# 标题版本（major.minor.micro，用于更新判断）：可 make cia CIA_VER_MAJOR=1 CIA_VER_MINOR=0 CIA_VER_MICRO=0
CIA_VER_MAJOR ?= 1
CIA_VER_MINOR ?= 0
CIA_VER_MICRO ?= 0
# 优先使用 meta/tools/ 下的工具（可用 make cia-tools 下载），否则用 PATH
BANNERTOOL  := $(if $(wildcard $(TOPDIR)/meta/tools/bannertool),$(TOPDIR)/meta/tools/bannertool,bannertool)
MAKEROM_BIN := $(if $(wildcard $(TOPDIR)/meta/tools/makerom),$(TOPDIR)/meta/tools/makerom,makerom)

.PHONY: $(BUILD) clean all cia cia-tools

all: $(BUILD)
#---------------------------------------------------------------------------------

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

#---------------------------------------------------------------------------------
cia: $(BUILD)
	@echo "Building CIA..."
	@$(BANNERTOOL) 2>/dev/null; test $$? -ne 127 || { echo ""; echo "Error: bannertool not found. Either:"; echo "  (1) Put bannertool in PATH, or"; echo "  (2) Run: make cia-tools   (downloads to meta/tools/)"; echo "  Download: https://github.com/Steveice10/bannertool/releases"; echo ""; exit 1; }
	@$(MAKEROM_BIN) 2>/dev/null; test $$? -ne 127 || { echo ""; echo "Error: makerom not found. Either:"; echo "  (1) Put makerom in PATH, or"; echo "  (2) Run: make cia-tools   (downloads to meta/tools/)"; echo "  Download: https://github.com/3DSGuy/Project_CTR/releases"; echo ""; exit 1; }
	@if [ ! -f $(CIA_RSF) ]; then echo "Error: $(CIA_RSF) not found"; exit 1; fi
	@if [ ! -f $(CIA_ICON) ]; then echo "Error: icon not found (put meta/icon.png)"; exit 1; fi
	@if [ ! -f $(CIA_BANNER) ]; then echo "Error: banner not found (put meta/banner.png)"; exit 1; fi
	@$(BANNERTOOL) makesmdh -s "3DSFileBrowser" -l "3DS File Browser" -p "$(CIA_PUBLISHER)" -i $(CIA_ICON) -o $(CIA_ICN)
	@if [ -f "$(CIA_BANNER_WAV)" ]; then \
		$(BANNERTOOL) makebanner --image "$(CIA_BANNER)" --audio "$(CIA_BANNER_WAV)" --output "$(CIA_BNR)"; \
	else \
		$(BANNERTOOL) makebanner --image "$(CIA_BANNER)" --output "$(CIA_BNR)"; \
	fi
	@$(MAKEROM_BIN) -f cia -o $(TOPDIR)/$(TARGET).cia -rsf $(CIA_RSF) -target t -exefslogo -elf $(OUTPUT).elf -icon $(CIA_ICN) -banner $(CIA_BNR) -major $(CIA_VER_MAJOR) -minor $(CIA_VER_MINOR) -micro $(CIA_VER_MICRO)
	@echo "Done: $(TARGET).cia"

# 下载 bannertool、makerom 到 meta/tools/（需 curl、unzip/7z）
cia-tools:
	@mkdir -p $(TOPDIR)/meta/tools
	@if [ ! -x "$(TOPDIR)/meta/tools/bannertool" ]; then \
		echo "Downloading bannertool..."; \
		curl -sL "https://github.com/Steveice10/bannertool/releases/download/1.2.0/bannertool.zip" -o $(TOPDIR)/meta/tools/bt.zip; \
		(cd $(TOPDIR)/meta/tools && unzip -o -j bt.zip 'linux-x86_64/bannertool' 2>/dev/null || 7z e -y bt.zip 'linux-x86_64/bannertool' -o. 2>/dev/null); \
		chmod +x $(TOPDIR)/meta/tools/bannertool 2>/dev/null; rm -f $(TOPDIR)/meta/tools/bt.zip; \
		echo "bannertool done."; \
	else echo "bannertool already in meta/tools/"; fi
	@if [ ! -x "$(TOPDIR)/meta/tools/makerom" ]; then \
		echo "Downloading makerom..."; \
		curl -sL "https://github.com/3DSGuy/Project_CTR/releases/download/makerom-v0.18.3/makerom-v0.18.3-ubuntu_x86_64.zip" -o $(TOPDIR)/meta/tools/mr.zip; \
		(cd $(TOPDIR)/meta/tools && unzip -o -j mr.zip 'makerom' 2>/dev/null || 7z e -y mr.zip 'makerom' -o. 2>/dev/null); \
		chmod +x $(TOPDIR)/meta/tools/makerom 2>/dev/null; rm -f $(TOPDIR)/meta/tools/mr.zip; \
		echo "makerom done."; \
	else echo "makerom already in meta/tools/"; fi
	@echo "Run: make cia"

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -f $(BUILD)/cia_icon.icn $(BUILD)/cia_banner.bnr $(TARGET).cia
	@rm -fr $(BUILD) $(TARGET).3dsx $(OUTPUT).smdh $(TARGET).elf

#---------------------------------------------------------------------------------
else

DEPENDS	:=	$(OFILES:.o=.d)

# qrcode.c 使用 Xcode 的 #pragma mark，GCC 会报 unknown-pragmas，仅对该文件关闭
qrcode.o: CFLAGS += -Wno-unknown-pragmas

#---------------------------------------------------------------------------------
ifeq ($(strip $(NO_SMDH)),)
$(OUTPUT).3dsx: $(OUTPUT).elf $(OUTPUT).smdh
else
$(OUTPUT).3dsx: $(OUTPUT).elf
endif
#---------------------------------------------------------------------------------

$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

#---------------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------------
