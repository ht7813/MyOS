#!/bin/bash
# SPDX-License-Identifier: GPL-2.0-only
# scripts/check-gnuefi.sh - Check GNU-EFI installation
#
# Usage: ./scripts/check-gnuefi.sh [-q]
#   -q: quiet mode, only print errors

set -e

# 解析命令行参数
QUIET=0
while getopts "q" opt; do
    case $opt in
        q)
            QUIET=1
            ;;
        *)
            echo "Usage: $0 [-q]"
            echo "  -q: quiet mode, only print errors"
            exit 1
            ;;
    esac
done

# 日志函数
log_info() {
    if [ $QUIET -eq 0 ]; then
        echo "$@"
    fi
}

log_error() {
    echo "$@" >&2
}

EFI_LIB_PATHS="/usr/lib /usr/lib/${ARCH}-linux-gnu /usr/lib64"
EFI_FOUND=0
EFI_PATH=""

# 检查文件是否存在
check_file() {
    if [ -f "$1" ]; then
        return 0
    else
        return 1
    fi
}

# 检查 GNU-EFI
for path in $EFI_LIB_PATHS; do
    if check_file "$path/libefi.a" && check_file "$path/libgnuefi.a" && \
       check_file "$path/crt0-efi-${ARCH}.o" && check_file "$path/elf_${ARCH}_efi.lds"; then
        EFI_FOUND=1
        EFI_PATH="$path"
        break
    fi
done

# 输出结果
if [ $EFI_FOUND -eq 1 ]; then
    log_info "GNU-EFI found at: $EFI_PATH"
    log_info "GNU-EFI is available"
    exit 0
else
    log_error "ERROR: GNU-EFI not found!"
    log_error "Searched in: $EFI_LIB_PATHS"
    log_error ""
    log_error "Please install gnu-efi development libraries:"
    log_error "  Debian/Ubuntu: sudo apt-get install gnu-efi"
    log_error "  Arch Linux:   sudo pacman -S gnu-efi"
    log_error "  Fedora:       sudo dnf install gnu-efi gnu-efi-devel"
    log_error "  OpenSUSE:     sudo zypper install gnu-efi"
    log_error ""
    log_error "If already installed, try setting EFI_LIB_PATH environment variable."
    exit 1
fi
