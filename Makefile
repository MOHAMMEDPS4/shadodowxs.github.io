# language: Makefile, file: Makefile, target: PS4 (OpenOrbis)
TARGET := shadow
OUT := $(TARGET).elf
OBJS := src/main.o

OO_PS4_TOOLCHAIN ?= /opt/openorbis
SDL2_DIR ?= $(OO_PS4_TOOLCHAIN)

CC := $(OO_PS4_TOOLCHAIN)/bin/linux/clang
LD := $(OO_PS4_TOOLCHAIN)/bin/linux/ld.lld
FSELF := $(OO_PS4_TOOLCHAIN)/bin/linux/create-fself
PKGTOOL ?= $(OO_PS4_TOOLCHAIN)/bin/linux/create-pkg

CFLAGS := -target x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 -Wall \
          -I$(OO_PS4_TOOLCHAIN)/include -I$(SDL2_DIR)/include
LDFLAGS := -m elf_x86_64 -pie --script $(OO_PS4_TOOLCHAIN)/link.x --eh-frame-hdr
LIBS := -L$(OO_PS4_TOOLCHAIN)/lib -L$(SDL2_DIR)/lib \
        -lSceLibKernel -lSceNet -lSceSysmodule -lSceUserService -lScePad -lSDL2

all: $(OUT)

src/main.o: src/main.c
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT): src/main.o
	$(LD) $(LDFLAGS) -o $@ $^ $(LIBS)

eboot.bin: $(OUT)
	$(FSELF) --file $(OUT) --out eboot.bin --paid 0x3800000000000011

pkg: eboot.bin
	$(PKGTOOL) --content-id IV0000-SHAD00001_00-0000000000000000 \
	  --title "Shadow Library" --title-id SHAD00001 \
	  --app-ver 01.00 --pkg-dir pkg --out $(TARGET).pkg

clean:
	rm -f $(OBJS) $(OUT) eboot.bin $(TARGET).pkg