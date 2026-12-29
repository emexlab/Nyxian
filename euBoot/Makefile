# Makefile

# Toolchain
SDK := $(shell xcrun --show-sdk-path --sdk iphoneos)
LLVM := $(PWD)/../EmexToolchain/llvm/install/bin
CC := $(LLVM)/clang
LD := $(LLVM)/ld.lld

# Architecture Target
TARGET := emex64-unknown-elf
ARCH := la64-v25

# Defaults (make it compile in the first place)
CC_FLAGS :=	\
    -ffreestanding -nostdlib \
	-target $(TARGET) \
	-march=$(ARCH) \
	-fPIC \
	-isystem $(SDK)/usr/include \
	-F $(SDK)/System/Library/Frameworks \
	-lclang_rt.builtins \
	\
	-D__APPLE__=1 \
	-D__APPLE_CC__=6000 \
	-D__MACH__=1 \
	-D__arm64__=1 \
	-D__aarch64__=1 \
	-D__ENVIRONMENT_IPHONE_OS_VERSION_MIN_REQUIRED__=170000 \
	\
	-fuse-ld=lld --ld-path=$(LD) \
	-L../EmexToolchain/llvm/install/lib/emex64 \
	-Wl,--export-dynamic \
	-Wl,-T,./euboot.ld \
	-Wl,-shared \
	-Wl,-Bsymbolic \
	-Wl,-Bdynamic

# Target
TEST_SRC := main.c
LIB_SRC := lib.c

all: build/euboot.so

build:
	mkdir -p build

build/euboot.so: build
	$(CC) $(CC_FLAGS) -O2 -o $@ $(TEST_SRC) -Wl,-e,main -Wl,-rpath,@loader_path -Wl,-e,main

clean:
	rm -rf build
