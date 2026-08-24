// SPDX-License-Identifier: GPL-2.0-only
#include "stdlib.h"
#include "vm_detect.h"
#include "printk.h"

vm_type_t detect_vm_type(void) {
    uint32_t eax, ebx, ecx, edx;

    // 检查 Hypervisor CPUID
    __asm__ volatile (
        "cpuid"
        : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
        : "a"(0x40000000)
        : "memory"
    );

    if (eax < 0x40000000) {
        return VM_NONE;
    }

    char signature[13] = {0};
    *(uint32_t*)(signature) = ebx;
    *(uint32_t*)(signature + 4) = ecx;
    *(uint32_t*)(signature + 8) = edx;

    printk_level(LOGLEVEL_DEBUG, "Hypervisor signature: '%s'\n", signature);

    // KVM: "KVMKVMKVM"
    if (strcmp(signature, "KVMKVMKVM") == 0) {
        return VM_KVM;
    }

    // QEMU TCG: "TCGTCGTCGTCG" (12 字符)
    // 注意：TCG 签名是 12 个字符 "TCGTCGTCGTCG"
    if (strcmp(signature, "TCGTCGTCGTCG") == 0) {
        return VM_QEMU_TCG;
    }

    // QEMU KVM 也会显示 "KVMKVMKVM" (已经在上面的 KVM 处理了)

    // 如果签名包含 "QEMU"
    if (ebx == 0x20554D45 || ecx == 0x20554D45 || edx == 0x20554D45) {
        return VM_QEMU_KVM;
    }

    // VMware: "VMwareVMware"
    if (strcmp(signature, "VMwareVMware") == 0) {
        return VM_VMWARE;
    }

    // VirtualBox: "VBoxVBoxVBox"
    if (strcmp(signature, "VBoxVBoxVBox") == 0) {
        return VM_VIRTUALBOX;
    }

    // Xen: "XenVMMXenVMM"
    if (strcmp(signature, "XenVMMXenVMM") == 0) {
        return VM_XEN;
    }

    // Hyper-V: "Microsoft Hv"
    if (strcmp(signature, "Microsoft Hv") == 0) {
        return VM_HYPERV;
    }

    return VM_UNKNOWN;
}

const char* vm_type_to_string(vm_type_t type) {
    switch (type) {
        case VM_KVM:        return "KVM (QEMU with hardware acceleration)";
        case VM_QEMU_TCG:   return "QEMU TCG (software emulation)";
        case VM_QEMU_KVM:   return "QEMU with KVM";
        case VM_VMWARE:     return "VMware";
        case VM_VIRTUALBOX: return "VirtualBox";
        case VM_XEN:        return "Xen";
        case VM_HYPERV:     return "Microsoft Hyper-V";
        case VM_UNKNOWN:    return "Unknown VM";
        case VM_NONE:       return "Real Hardware";
        default:            return "Unknown";
    }
}
