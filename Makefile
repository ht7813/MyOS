# SPDX-License-Identifier: GPL-2.0-only
VERSION = 0
PATCHLEVEL = 2
SUBLEVEL = 0
EXTRAVERSION =
NAME = Tapping Turtle

ifeq ($(filter output-sync,$(.FEATURES)),)
$(error GNU Make >= 4.0 is required. Your Make version is $(MAKE_VERSION))
endif

$(if $(filter __%, $(MAKECMDGOALS)), \
	$(error targets prefixed with '__' are only for internal use))

export KERNELVERSION := $(VERSION).$(PATCHLEVEL).$(SUBLEVEL)$(EXTRAVERSION)
# Output directory
OUT ?= out/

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

# UEFI specific tools
export ARCH = $(shell uname -m | sed s,i[3456789]86,ia32,)
EFIINC = /usr/include/efi
EFIINCS = -I$(EFIINC) -I$(EFIINC)/$(ARCH) -I$(EFIINC)/protocol
export EFILIB = /usr/lib
EFICRT0 = $(EFILIB)/crt0-efi-$(ARCH).o
EFILIBFILE = -lefi -lgnuefi

# Kernel CFLAGS
override CFLAGS := -m64 -ffreestanding -I$(OUT) \
         -Wall -Wextra \
         -fno-stack-protector -fno-pic -fno-pie \
         -nostdlib -nostdinc -mno-red-zone -D__KERNEL__
EXTRA_CFLAGS ?=

override ASFLAGS :=
EXTRA_ASFLAGS ?= 


# Loader CFLAGS (UEFI)
override LOADER_CFLAGS := -fno-stack-protector \
                 -fPIC -mno-red-zone -fshort-wchar \
                 -Wall -Wextra -D__LOADER__ \
                 -I$(srctree)/loader -I$(srctree)/src -I$(OUT) \
                 $(EFIINCS)

ifeq ($(ARCH),x86_64)
override LOADER_CFLAGS += -DEFI_FUNCTION_WRAPPER
else
$(error Current only x86_64 is supported)
endif

# Loader LDFLAGS
override LOADER_LDFLAGS := -shared -Bsymbolic -nostdlib -L $(EFILIB) \
                  -znocombreloc -T $(EFILIB)/elf_x86_64_efi.lds

# Kernel LDFLAGS
override LDFLAGS := -z max-page-size=0x1000 \
          --no-warn-rwx-segments

# Source files
DIRS := src src/uart loader
obj- :=
obj-n :=
obj-m :=
obj-y := $(OUT)src/kernel.o $(OUT)src/stdlib.o $(OUT)src/printk.o $(OUT)src/panic.o $(OUT)src/alloc.o \
		$(OUT)src/cpu_freq.o $(OUT)src/vm_detect.o $(OUT)src/reboot.o 
obj-y += $(OUT)src/gdt.o $(OUT)src/gdt_load.o $(OUT)src/idt.o $(OUT)src/idt_stubs.o
obj-y += $(OUT)src/irq.o $(OUT)src/irq_stubs.o

# Run with "make V=1" to see the actual compile commands
ifdef V
Q=
else
Q=@
MAKEFLAGS += --no-print-directory
endif

# Default targets
-include $(KCONFIG_CONFIG)
CONFIG_LOCALVERSION := $(patsubst "%",%,$(CONFIG_LOCALVERSION))
VERSION := $(KERNELVERSION)$(CONFIG_LOCALVERSION)
override CFLAGS += -DKVERSION=\"$(VERSION)\"
ifeq ($(CONFIG_WERROR),y)
override CFLAGS += -Werror
endif
obj-$(CONFIG_GOP_SUPPORT) += $(OUT)src/gop.o $(OUT)src/gop_text.o
obj-$(CONFIG_TEXT_TERM_SUPPORT) += $(OUT)src/text_terminal.o
obj-$(CONFIG_UART_SUPPORT) += $(OUT)src/uart/uart.o
obj-$(CONFIG_COM1_UART_SUPPORT) += $(OUT)src/uart/uart_com1.o
obj-$(CONFIG_PS2_KEYBOARD) += $(OUT)src/ps2.o
obj-$(CONFIG_SHELL) += $(OUT)src/shell.o
obj-$(CONFIG_ACPI) += $(OUT)src/acpi.o
ifeq ($(CONFIG_DEBUG_KERNEL),y)
override CFLAGS += -g
endif
ifeq ($(CONFIG_CC_OPTIMIZE_NONE),y)
override CFLAGS += -O0
endif
ifeq ($(CONFIG_CC_OPTIMIZE_FOR_PERFORMANCE),y)
override CFLAGS += -O2
endif
ifeq ($(CONFIG_CC_OPTIMIZE_FOR_SIZE),y)
override CFLAGS += -Os
endif
override CFLAGS += $(EXTRA_CFLAGS)
override ASFLAGS += $(EXTRA_ASFLAGS)
# Targets
target- :=
target-m :=
target-n :=
target-y := $(OUT)kernel.elf
target-$(CONFIG_EFI_LOADER) += $(OUT)loader.efi

all: $(target-y)

# Make definitions
.PHONY : all clean distclean FORCE loader-clean
.DELETE_ON_ERROR:


################ Common build rules

include $(srctree)/scripts/Makefile.utils

$(OUT)%.o: %.c $(OUT)autoconf.h
	$(call kecho,CC,$@)
	$(Q)$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(OUT)%.o: %.S $(OUT)autoconf.h
	$(call kecho,AS,$@)
	$(Q)$(CC) $(CFLAGS) $(ASFLAGS) -MMD -MP -c $< -o $@
################ Loader build rules

# Loader object files
LOADER_OBJS := $(OUT)loader/loader.o $(OUT)loader/core.o

gnuefiavailable:
	$(Q)$(srctree)/scripts/check-gnuefi.sh

__gnuefiavailable:
	$(Q)$(srctree)/scripts/check-gnuefi.sh -q

.PHONY: gnuefiavailable __gnuefiavailable

# Loader ELF shared object
$(OUT)loader.so: $(LOADER_OBJS)
	$(call kecho,LD,$@)
	$(Q)$(LD) $(LOADER_LDFLAGS) $(EFICRT0) $^ -o $@ $(EFILIBFILE)

# Loader EFI application
$(OUT)loader.efi: $(OUT)loader.so | __gnuefiavailable
	$(call kecho,OBJCOPY,$@)
	$(Q)$(OBJCOPY) -j .text -j .sdata -j .data -j .rodata \
	                -j .dynamic -j .dynsym -j .rel -j .rela \
	                -j .reloc -j .eh_frame -j .got -j .got.plt \
	                --output-target=efi-app-x86_64 \
	                $< $@

# Compile loader source
$(OUT)loader/%.o: loader/%.c $(OUT)autoconf.h
	$(call kecho,CC,$@)
	$(Q)mkdir -p $(OUT)loader
	$(Q)$(CC) $(LOADER_CFLAGS) -MMD -MP -c $< -o $@

################ Kernel build rules

$(OUT)kernel.elf.unstripped: src/linker.ld $(obj-y)
	$(call kecho,LD,$@)
	$(Q)$(LD) $(LDFLAGS) -o $@ -T $^

$(OUT)kernel.elf: $(OUT)kernel.elf.unstripped
	$(call kecho,STRIP,$@)
	$(Q)$(STRIP) $< -o $@

################ Kconfig rules

define do-kconfig
$(Q)mkdir -p $(OUT)/scripts/kconfig/lxdialog
$(Q)mkdir -p $(OUT)/include/config
$(Q)mkdir -p $(addprefix $(OUT), $(DIRS))
$(Q)mkdir -p $(OUT)/loader
$(Q)$(MAKE) -C $(OUT) -f $(CURDIR)/scripts/kconfig/Makefile srctree=$(CURDIR) src=scripts/kconfig obj=scripts/kconfig Q=$(Q) Kconfig=$(CURDIR)/src/Kconfig $1
endef

$(OUT)autoconf.h : $(KCONFIG_CONFIG) ; $(call do-kconfig, silentoldconfig)
$(KCONFIG_CONFIG): src/Kconfig ; $(call do-kconfig, olddefconfig)
%onfig: ; $(call do-kconfig, $@)
help:
	@echo "Main Targets: "
	@echo "  all             - Build All Targets"
	@echo "  loader          - Build EFI Loader"
	@echo "  kernel          - Build Kernel"
	@echo "  clean           - Clean Build Objects"
	@echo "  loader-clean    - Clean Build Objects (Loader only)"
	@echo "  distclean       - Clean Build Objects (With configs)"
	@echo "  gnuefiavailable - Check GNU-EFI Available (Needs for loader build)"
	$(call do-kconfig, $@)

################ Clean rules

clean:
	$(Q)rm -rf $(OUT)

loader-clean:
	$(Q)rm -f $(OUT)loader.efi $(OUT)loader.so $(OUT)loader/*.o $(OUT)loader/*.d

distclean: clean
	$(Q)rm -f .config .config.old

################ Help rules

ifeq ($(CONFIG_EFI_LOADER),y)
loader: $(OUT)loader.efi
else
loader: 
	@echo "Error: CONFIG_EFI_LOADER is not enabled. Cannot Compile EFI Loader"
	@false
endif
kernel: $(OUT)kernel.elf
.PHONY: loader kernel

-include $(OUT)*.d $(patsubst %,$(OUT)%/*.d,$(DIRS))
