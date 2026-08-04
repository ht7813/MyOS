# SPDX-License-Identifier: GPL-2.0-only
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
CFLAGS := -m64 -ffreestanding -I$(OUT) \
         -Wall -Wextra \
         -fno-stack-protector -fno-pic -fno-pie \
         -nostdlib -nostdinc -mno-red-zone
LDFLAGS := -z max-page-size=0x1000 \
          --no-warn-rwx-segments
# Source files
DIRS := src src/uart
obj- :=
obj-n :=
obj-m :=
obj-y := $(OUT)src/kernel.o $(OUT)src/stdlib.o $(OUT)src/printk.o $(OUT)src/panic.o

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
obj-$(CONFIG_GOP_SUPPORT) += $(OUT)src/gop.o
obj-$(CONFIG_COM1_UART_SUPPORT) += $(OUT)src/uart/uart_com1.o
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
	$(Q)$(NASM) -f elf64 $< -o $@

################ Kernel build rules

$(OUT)kernel.elf: src/linker.ld $(obj-y)
	$(call kecho,LD,$@)
	$(Q)$(LD) $(LDFLAGS) -o $@ -T $^

$(OUT)kernel.bin: $(OUT)kernel.elf
	$(call kecho,OBJCOPY,$@)
	$(Q)$(OBJCOPY) -O binary $< $@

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
