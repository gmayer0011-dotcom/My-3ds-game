TARGET = My-3ds-game
GCC = $(DEVKITARM)/bin/arm-none-eabi-gcc
all:
	$(GCC) -specs=3dsx.specs -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -O2 -I$(DEVKITPRO)/libctru/include -L$(DEVKITPRO)/libctru/lib source/main.c source/qrcode.c -o $(TARGET).elf -lctru -lm
	$(DEVKITPRO)/tools/bin/3dsxtool $(TARGET).elf $(TARGET).3dsx
