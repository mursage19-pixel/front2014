ifeq ($(strip $(DEVKITARM)),)
$(error "Не найден DEVKITARM: установите devkitPro с пакетом 3ds-dev")
endif
include $(DEVKITARM)/3ds_rules

TARGET := front2014
DEPSDIR := .
APP_TITLE := Front 2014
APP_DESCRIPTION := Симуляция с 2014 года
APP_AUTHOR := homebrew

ARCH    := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS  := -g -Wall -O2 $(ARCH) -D__3DS__ -I$(CTRULIB)/include
LDFLAGS := -specs=3dsx.specs $(ARCH)
LIBS    := -L$(CTRULIB)/lib -lcitro2d -lcitro3d -lctru -lm
OBJS    := source/main.o source/game.o

all: $(TARGET).3dsx
$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) $(LIBS) -o $@
$(TARGET).3dsx: $(TARGET).elf $(TARGET).smdh
	3dsxtool $(TARGET).elf $@ --smdh=$(TARGET).smdh
$(TARGET).smdh:
	smdhtool --create "$(APP_TITLE)" "$(APP_DESCRIPTION)" "$(APP_AUTHOR)" $(CTRULIB)/default_icon.png $@
clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).3dsx $(TARGET).smdh
