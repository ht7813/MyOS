# Output directory
OUT=out/

# Common command definitions
export HOSTCC             := $(CC)
export CONFIG_SHELL       := sh
export KCONFIG_AUTOHEADER := autoconf.h
export KCONFIG_CONFIG     := $(CURDIR)/.config
export srctree            := $(CURDIR)
CROSS_PREFIX=
ifneq ($(CROSS_PREFIX),)
CC=$(CROSS_PREFIX)gcc
endif
AS=$(CROSS_PREFIX)as
LD=$(CROSS_PREFIX)ld
OBJCOPY=$(CROSS_PREFIX)objcopy
OBJDUMP=$(CROSS_PREFIX)objdump
STRIP=$(CROSS_PREFIX)strip
PYTHON=python
CPP=cpp
NASM=nasm
CFLAGS := -m32 -ffreestanding -I$(OUT) \
         -Wall -Wextra \
         -fno-stack-protector -fno-pic -fno-pie \
         -nostdlib -nostdinc
LDFLAGS := -m elf_i386 \
          -z max-page-size=0x1000 \
          --no-warn-rwx-segments
# Source files
DIRS := src
KERNEL_OBJS := $(OUT)src/boot.nasm.o $(OUT)src/kernel.o

# Run with "make V=1" to see the actual compile commands
ifdef V
Q=
else
Q=@
MAKEFLAGS += --no-print-directory
endif

# Default targets
-include $(KCONFIG_CONFIG)
EXTRAVERSION=$(CONFIG_LOCALVERSION)
ifeq ($(CONFIG_WERROR),y)
CFLAGS += -Werror
endif
target-y := $(OUT)kernel.bin

all: $(target-y)

# Make definitions
.PHONY : all clean distclean FORCE
.DELETE_ON_ERROR:


################ Common build rules

include $(srctree)/scripts/Makefile.utils

$(OUT)%.o: %.c $(OUT)autoconf.h
	$(call kecho,CC,$@)
	$(Q)$(CC) $(CFLAGS) -c $< -o $@

$(OUT)%.nasm.o: %.asm $(OUT)autoconf.h
	$(call kecho,NASM,$@)
	$(Q)$(NASM) -f elf32 $< -o $@

################ Kernel build rules

$(OUT)kernel.bin: $(KERNEL_OBJS) src/linker.ld
	$(call kecho,LD,$@)
	$(Q)$(LD) $(LDFLAGS) -T src/linker.ld -o $(OUT)kernel.bin $(KERNEL_OBJS)

################ Kconfig rules

define do-kconfig
$(Q)mkdir -p $(OUT)/scripts/kconfig/lxdialog
$(Q)mkdir -p $(OUT)/include/config
$(Q)mkdir -p $(addprefix $(OUT), $(DIRS))
$(Q)$(MAKE) -C $(OUT) -f $(CURDIR)/scripts/kconfig/Makefile srctree=$(CURDIR) src=scripts/kconfig obj=scripts/kconfig Q=$(Q) Kconfig=$(CURDIR)/src/Kconfig $1
endef

$(OUT)autoconf.h : $(KCONFIG_CONFIG) ; $(call do-kconfig, silentoldconfig)
$(KCONFIG_CONFIG): src/Kconfig ; $(call do-kconfig, olddefconfig)
%onfig: ; $(call do-kconfig, $@)
help: ; $(call do-kconfig, $@)


################ Generic rules

clean:
	$(Q)rm -rf $(OUT)

distclean: clean
	$(Q)rm -f .config .config.old

-include $(OUT)*.d $(patsubst %,$(OUT)%/*.d,$(DIRS))
