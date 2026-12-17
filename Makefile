.PHONY: all test clean
all: build/ds4_color.prx

# The PS4 SDK supplies the headers, libraries and PRX runtime.
# Keep the normal host tests independent of that toolchain.
build/ds4_color.prx: source/main.c source/color.h
	mkdir -p build
	clang --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -Wall -isysroot "$(OO_PS4_TOOLCHAIN)" -isystem "$(OO_PS4_TOOLCHAIN)/include" -I"$(GOLDHEN_SDK)/include" -c source/main.c -o build/main.o
	ld.lld -m elf_x86_64 -pie --script "$(OO_PS4_TOOLCHAIN)/link.x" -e _init --eh-frame-hdr -L"$(OO_PS4_TOOLCHAIN)/lib" -L"$(GOLDHEN_SDK)" "$(GOLDHEN_SDK)/build/crtprx.o" build/main.o -lSceLibcInternal -lGoldHEN_Hook -lkernel -lSceSysmodule -lScePad -o build/ds4_color.elf
	"$(OO_PS4_TOOLCHAIN)/bin/linux/create-fself" -in=build/ds4_color.elf -out=build/ds4_color.oelf --lib=build/ds4_color.prx --paid 0x3800000000000011

test:
	mkdir -p build
	cc -std=c11 -Wall -Wextra -Werror tests/test_color.c -o build/test_color
	./build/test_color

clean:
	rm -rf build
