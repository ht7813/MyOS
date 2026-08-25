# scripts/kconfig/Makefile
# ===========================================================================
# MyOS Kconfig Makefile
# 支持在 out/ 目录下构建
# ===========================================================================

include $(srctree)/scripts/Makefile.utils

# 路径设置
ifndef srctree
srctree := $(CURDIR)/../..
endif

ifndef src
src := scripts/kconfig
endif

ifndef obj
obj := $(OUT)/scripts/kconfig
endif

# 源文件目录
src_dir := $(srctree)/$(src)
obj_dir := $(obj)

# 创建目录
$(shell mkdir -p $(obj_dir) $(obj_dir)/lxdialog)

# 配置文件名
Kconfig ?= $(srctree)/src/Kconfig

# 主机工具
HOSTCC = gcc
HOSTCXX = g++
HOSTCFLAGS = -Wall -Wmissing-prototypes -Wstrict-prototypes -O2 -fomit-frame-pointer
HOSTCXXFLAGS = -std=c++11 -fPIC
HOST_EXTRACFLAGS = -DLOCALE
HOST_EXTRACXXFLAGS :=
export HOSTPKG_CONFIG = pkg-config

LEX = flex
YACC = bison -y

# ===========================================================================
# 源文件

# lex/yacc 生成的文件（在 obj 目录）
generated-objs := parser.tab.o lexer.lex.o

# 通用对象
common-objs := confdata.o expr.o menu.o symbol.o util.o preprocess.o

# conf
conf-objs := conf.o $(generated-objs) $(common-objs)

# mconf
lxdialog := lxdialog/checklist.o lxdialog/inputbox.o \
            lxdialog/menubox.o lxdialog/textbox.o \
            lxdialog/util.o lxdialog/yesno.o

mconf-objs := mconf.o mnconf-common.o $(lxdialog) $(generated-objs) $(common-objs)

nconf-objs := nconf.o mnconf-common.o nconf.gui.o $(generated-objs) $(common-objs)

gconf-objs := gconf.o $(generated-objs) $(common-objs)

qconf-objs := qconf.o qconf-moc.o $(generated-objs) $(common-objs)

# ===========================================================================
# 目标

PHONY += config menuconfig

config: $(obj_dir)/conf
	$(Q)$< --oldaskconfig $(Kconfig)

menuconfig: $(obj_dir)/mconf
	$(Q)$< $(Kconfig)

nconfig: $(obj_dir)/nconf
	$(Q)$< $(Kconfig)

gconfig: $(obj_dir)/gconf
	$(Q)$< $(Kconfig)

xconfig: $(obj_dir)/qconf
	$(Q)$< $(Kconfig)

# 简单目标
simple-targets := oldconfig allnoconfig allyesconfig allmodconfig \
                  alldefconfig randconfig olddefconfig

PHONY += $(simple-targets)

$(simple-targets): $(obj_dir)/conf
	$(Q)$< --$@ $(Kconfig)

silentoldconfig: $(obj)/conf
	$(call kecho,GEN,out/autoconf.h)
	$(Q)mkdir -p include/config include/generated
	$(Q)$< -s --oldconfig $(Kconfig)

# ===========================================================================
# 编译规则

define dep
$(Q)$(src_dir)/$1-cfg.sh $(obj_dir)/$1-cflags $(obj_dir)/$1-libs $(obj_dir)/$1-bin
endef

$(obj_dir)/%-cflags:
	$(call dep,$(patsubst $(obj_dir)/%-cflags,%,$@))
$(obj_dir)/%-libs:
	$(call dep,$(patsubst $(obj_dir)/%-libs,%,$@))
$(obj_dir)/%-bin:
	$(call dep,$(patsubst $(obj_dir)/%-bin,%,$@))

$(obj_dir)/mconf.o: | $(obj_dir)/mconf-cflags
$(obj_dir)/mconf: | $(obj_dir)/
$(obj_dir)/nconf.o: | $(obj_dir)/nconf-cflags
$(obj_dir)/nconf: | $(obj_dir)/nconf-libs
$(obj_dir)/gconf.o: | $(obj_dir)/gconf-cflags
$(obj_dir)/gconf: | $(obj_dir)/gconf-libs
$(obj_dir)/qconf: | $(obj_dir)/qconf-libs
$(obj_dir)/qconf.o $(obj_dir)/qconf-moc.o: | $(obj_dir)/qconf-cflags
$(obj_dir)/qconf-moc.cc: | $(obj_dir)/qconf-bin

# lex/yacc 生成
$(obj_dir)/lexer.lex.c: $(src_dir)/lexer.l
	$(call kecho,LEX,$@)
	$(Q)$(LEX) -o$@ $<

$(obj_dir)/parser.tab.c $(obj_dir)/parser.tab.h: $(src_dir)/parser.y
	$(call kecho,YACC,$@)
	$(Q)$(YACC) -d -o $(obj_dir)/parser.tab.c $<

# 编译规则
$(obj_dir)/%.o: $(src_dir)/%.c
	$(call kecho,HOSTCC,$@)
	$(Q)$(HOSTCC) $(HOSTCFLAGS) -I$(obj_dir) -I$(src_dir) \
		$(HOST_EXTRACFLAGS) $(shell cat $(obj_dir)/$(patsubst $(obj_dir)/%.o,%,$@)-cflags 2>/dev/null) -c -o $@ $<

$(obj_dir)/lexer.lex.o: $(obj_dir)/lexer.lex.c
	$(call kecho,HOSTCC,$@)
	$(Q)$(HOSTCC) $(HOSTCFLAGS) -I$(obj_dir) -I$(src_dir) \
		$(HOST_EXTRACFLAGS) -c -o $@ $<

$(obj_dir)/parser.tab.o: $(obj_dir)/parser.tab.c
	$(call kecho,HOSTCC,$@)
	$(Q)$(HOSTCC) $(HOSTCFLAGS) -DYYDEBUG=1 -I$(obj_dir) -I$(src_dir) \
		$(HOST_EXTRACFLAGS) -c -o $@ $<

# lxdialog 编译
$(obj_dir)/lxdialog/%.o: $(src_dir)/lxdialog/%.c
	$(call kecho,HOSTCC,$@)
	$(Q)mkdir -p $(obj_dir)/lxdialog
	$(Q)$(HOSTCC) $(HOSTCFLAGS) -I$(obj_dir) -I$(src_dir)/lxdialog \
		-c -o $@ $<

$(obj_dir)/qconf-moc.cc: $(src_dir)/qconf.h
	$(call kecho,MOC,$@)
	$(Q)$(shell cat $(obj_dir)/qconf-bin)/moc $< -o $@

$(obj_dir)/qconf.o: $(src_dir)/qconf.cc
	$(call kecho,HOSTCXX,$@)
	$(Q)$(HOSTCXX) $(HOSTCXXFLAGS) -I$(obj_dir) -I$(src_dir) \
		$(HOST_EXTRACXXFLAGS) $(shell cat $(obj_dir)/$(patsubst $(obj_dir)/%.o,%,$@)-cflags 2>/dev/null) -c -o $@ $<

$(obj_dir)/qconf-moc.o: $(obj_dir)/qconf-moc.cc
	$(call kecho,HOSTCXX,$@)
	$(Q)$(HOSTCXX) $(HOSTCXXFLAGS) -I$(obj_dir) -I$(src_dir) \
		$(HOST_EXTRACXXFLAGS) $(shell cat $(obj_dir)/$(patsubst $(obj_dir)/%-moc.o,%,$@)-cflags 2>/dev/null) -c -o $@ $<

# 链接 conf
$(obj_dir)/conf: $(addprefix $(obj_dir)/,$(conf-objs))
	$(call kecho,HOSTLD,$@)
	$(Q)$(HOSTCC) -o $@ $^

# 链接 mconf（需要 ncurses）
$(obj_dir)/mconf: $(addprefix $(obj_dir)/,$(mconf-objs))
	$(call kecho,HOSTLD,$@)
	$(Q)$(HOSTCC) -o $@ $^ $(shell cat $(obj_dir)/mconf-libs)

$(obj_dir)/nconf: $(addprefix $(obj_dir)/,$(nconf-objs))
	$(call kecho,HOSTLD,$@)
	$(Q)$(HOSTCC) -o $@ $^ $(shell cat $(obj_dir)/nconf-libs)

$(obj_dir)/gconf: $(addprefix $(obj_dir)/,$(gconf-objs))
	$(call kecho,HOSTLD,$@)
	$(Q)$(HOSTCC) -o $@ $^ $(shell cat $(obj_dir)/gconf-libs)
$(obj_dir)/qconf: $(addprefix $(obj_dir)/,$(qconf-objs))
	$(call kecho,HOSTLD,$@)
	$(Q)$(HOSTCXX) -o $@ $^ $(shell cat $(obj_dir)/qconf-libs)

# 依赖
$(addprefix $(obj_dir)/,$(filter-out lexer.lex.o parser.tab.o,$(conf-objs))): \
    $(obj_dir)/parser.tab.h $(obj_dir)/lexer.lex.c

# ===========================================================================
# Clean
PHONY += clean
clean:
	@rm -rf $(obj_dir)

# ===========================================================================
# Help
PHONY += help
help:
	@echo 'Configuration targets:'
	@echo '  config	  - Update current config utilising a line-oriented program'
	@echo '  nconfig         - Update current config utilising a ncurses menu based program'
	@echo '  menuconfig	  - Update current config utilising a menu based program'
	@echo '  xconfig	  - Update current config utilising a Qt based front-end'
	@echo '  gconfig	  - Update current config utilising a GTK+ based front-end'
	@echo '  oldconfig       - Update current config (no prompts)'
