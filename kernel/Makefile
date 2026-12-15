# Vik kernel for the N0120. make GLASS=<epsilon-glass tree> VERSION=26.4.2
GLASS ?= $(HOME)/.numplay/epsilon-glass
TOOLCHAIN ?= $(HOME)/.numplay/xpack-arm-none-eabi-gcc-15.2.1-1.1/bin/arm-none-eabi-
VERSION ?= 26.4.2
OUT ?= build

CC := $(TOOLCHAIN)gcc
CXX := $(TOOLCHAIN)g++
OBJCOPY := $(TOOLCHAIN)objcopy
SIZE := $(TOOLCHAIN)size

ARCH := -mcpu=cortex-m7 -mfloat-abi=hard -mfpu=fpv5-d16 -mthumb
SVC_COUNT := $(shell sed -n 's/^\#define SVC_NUMBER_OF_CALLS //p' $(GLASS)/shared/ion/src/device/shared/drivers/svcall.h)
COMMON := $(ARCH) -O2 -g -Wall -ffreestanding -nostdlib -ffunction-sections -fdata-sections \
  -DNDEBUG -DASSERTIONS=0 -DPLATFORM_DEVICE -DION_VARIANT_EPSILON \
  -DION_DISPLAY_WIDTH=320 -DION_DISPLAY_HEIGHT=240 -DION_KEYBOARD_COLUMNS=6 -DION_KEYBOARD_ROWS=9 \
  -DION_KEYBOARD_HAS_ALPHA=1 -DSVC_COUNT=$(SVC_COUNT) -DKERNEL_VERSION=\"$(VERSION)\"
INCLUDES := -nostdinc -I$(GLASS)/shared -I$(GLASS)/shared/ion/include \
  -I$(GLASS)/shared/ion/include/ion/keyboard/epsilon -I$(GLASS)/shared/kandinsky/include \
  -I$(GLASS)/shared/liba/include -I$(GLASS)/shared/libaxx/include -I$(GLASS)/shared/omg/include
CXXFLAGS := $(COMMON) $(INCLUDES) -std=c++23 -fno-exceptions -fno-rtti -fno-threadsafe-statics
CFLAGS := $(COMMON) $(INCLUDES)

# The userland's own event code: same event numbers, texts and repetition.
SHARED := $(addprefix $(GLASS)/shared/ion/src/,shared/events.cpp shared/events_modifier.cpp \
  shared/keyboard_queue.cpp shared/keyboard.cpp shared/layout_events/epsilon/layout_events.cpp \
  device/shared/drivers/base64.cpp)
LOCAL := board.cpp preemption.cpp flash.cpp svc.cpp libc.c handlers.S
OBJS := $(addprefix $(OUT)/,$(addsuffix .o,$(LOCAL) $(notdir $(SHARED))))

all: $(OUT)/kernel.bin $(OUT)/iflash.bin

$(OUT)/stage0.elf: stage0.c stage0.ld | $(OUT)
	$(CC) $(ARCH) -Os -g -Wall -ffreestanding -fno-builtin -nostdlib -T stage0.ld stage0.c -o $@
	$(SIZE) $@

$(OUT)/iflash.bin: $(OUT)/stage0.elf
	$(OBJCOPY) -O binary -R .bss --gap-fill=0xff $< $(OUT)/stage0.raw
	python3 -c 'import struct; d = open("$(OUT)/stage0.raw","rb").read(); assert len(d) <= 0x80000; pad = d + b"\xff"*(0x80000-len(d)); opt = b"N0120OB1" + struct.pack("<6I", 0x1606aaf0, 0x000000ff, 0x000000ff, 0x000000ff, 0x1ff00800, 0) + b"\x00"*32; open("$@","wb").write(pad + opt)'

$(OUT)/kernel.elf: $(OBJS) link.ld
	$(CXX) $(ARCH) -nostdlib -Wl,--gc-sections -Wl,-Map=$(OUT)/kernel.map -T link.ld $(OBJS) -lgcc -o $@
	$(SIZE) $@

$(OUT)/kernel.bin: $(OUT)/kernel.elf
	$(OBJCOPY) -O binary -R .bss -R .noinit $< $@

$(OUT)/%.cpp.o: %.cpp kernel.h regs.h | $(OUT)
	$(CXX) $(CXXFLAGS) -c $< -o $@
$(OUT)/%.c.o: %.c | $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@
$(OUT)/%.S.o: %.S | $(OUT)
	$(CC) $(ARCH) -DSVC_COUNT=$(SVC_COUNT) -c $< -o $@
define shared_rule
$(OUT)/$(notdir $(1)).o: $(1) | $(OUT)
	$$(CXX) $$(CXXFLAGS) -c $$< -o $$@
endef
$(foreach s,$(SHARED),$(eval $(call shared_rule,$(s))))

$(OUT):
	mkdir -p $@

.PHONY: all
