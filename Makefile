TARGET = My-3ds-game
all:
	arm-none-eabi-gcc -specs=3dsx.specs -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft -O2 -I$(DEVKITPRO)/libctru/include -L$(DEVKITPRO)/libctru/lib source/main.c -o $(TARGET).elf -lctru -lm
	3dsxtool $(TARGET).elf $(TARGET).3dsx
