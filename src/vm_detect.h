// SPDX-License-Identifier: GPL-2.0-only

typedef enum {
    VM_NONE = 0,
    VM_KVM,
    VM_VMWARE,
    VM_VIRTUALBOX,
    VM_QEMU_TCG,   // QEMU TCG (软件模拟)
    VM_QEMU_KVM,   // QEMU + KVM
    VM_XEN,
    VM_HYPERV,
    VM_UNKNOWN
} vm_type_t;

vm_type_t detect_vm_type(void);
const char* vm_type_to_string(vm_type_t type);
