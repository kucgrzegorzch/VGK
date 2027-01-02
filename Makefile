# VGK kernel and native UEFI Stage 0 build targets.
CC      := gcc
LD      := ld
CFLAGS  := -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fno-stack-protector -fno-pic -fno-pie -m64 -march=x86-64 -mtune=generic -mno-red-zone -mcmodel=kernel -mno-mmx -mno-sse -mno-sse2 -mno-bmi2 -fno-unwind-tables -fno-asynchronous-unwind-tables -Iinclude
ASFLAGS := -m64 -fno-pic -fno-pie
LDFLAGS := -nostdlib -z max-page-size=0x1000 -T linker.ld
CLANG   := clang
LLD_LINK := lld-link
UEFI_CFLAGS := --target=x86_64-pc-win32-coff -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fshort-wchar -fno-stack-protector -fno-builtin -mno-red-zone
UEFI_LDFLAGS := /subsystem:efi_application /entry:efi_main /nodefaultlib /machine:x64
CRYPTO_DIR := boot/crypto
MONOCYPHER_DIR := $(CRYPTO_DIR)/monocypher

.PHONY: native-kernel-qemu-paging-state-test
.PHONY: native-kernel-qemu-pci-scan-test
.PHONY: native-kernel-qemu-pci-bridge-test
.PHONY: all clean iso check-tools test paging-requirements-test gdt-test ist-stacks-test native-kernel native-kernel-test native-kernel-qemu-pf-test native-kernel-qemu-df-test uefi uefi-test uefi-keyed-compile-test uefi-keyed-link-test uefi-qemu-image uefi-abi-test uefi-services-abi-test uefi-reader-test uefi-manifest-test security-test keygen-test vgkm-test sha256-test integrity-test ed25519-test manifest-test boot-info-test uefi-memory-map-test uefi-elf-test uefi-elf-allocator-test memory-test cpu-features-test interrupts-test gdt-idt-contract-test idtr-test exception-test framebuffer-test pci-test pci-config-test pci-config-native-compile-test pci-scan-test uefi-pci-test paging-test paging-ranges-test paging-ranges-compile-test paging-preflight-test acpi-test apic-mapping-test apic-mapping-compile-test uefi-page-table-pool-test paging-state-test
all: build/vgk-kernel.elf

test: build/vgk-kernel.elf
	python3 tests/verify_kernel.py build/vgk-kernel.elf

build:
	mkdir -p build

build/entry.o: boot/entry.asm | build
	$(CC) $(ASFLAGS) -x assembler -c $< -o $@

build/kernel.o: src/kernel.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/vgk-kernel.elf: build/entry.o build/kernel.o linker.ld
	$(LD) $(LDFLAGS) -o $@ build/entry.o build/kernel.o

# Niezalezny obraz jadra VGK – bez naglowka GRUB/Multiboot2.
build/entry_native.o: boot/entry_native.S | build
	$(CC) -m64 -ffreestanding -fno-pic -fno-pie -c $< -o $@

build/exception_stubs_native.o: boot/exception_stubs.S | build
	$(CC) -m64 -ffreestanding -fno-pic -fno-pie -c $< -o $@

build/kernel_native_qemu_paging_state_test.o: src/kernel_native.c include/vgk_paging_state.h | build
	$(CC) $(CFLAGS) -mcmodel=small -DVGK_QEMU_PAGING_STATE_TEST -c $< -o $@

build/kernel_native_qemu_pci_scan_test.o: src/kernel_native.c include/vgk_pci_config.h include/vgk_pci_scan.h | build
	$(CC) $(CFLAGS) -mcmodel=small -DVGK_QEMU_PCI_SCAN_TEST -c $< -o $@

build/kernel_native_qemu_pci_bridge_test.o: src/kernel_native.c include/vgk_pci_config.h include/vgk_pci_scan.h include/vgk_pci_topology.h | build
	$(CC) $(CFLAGS) -mcmodel=small -DVGK_QEMU_PCI_BRIDGE_SCAN_TEST -c $< -o $@

build/vgk-kernel-native-qemu-pci-bridge-test.elf: build/entry_native.o build/exception_stubs_native.o build/kernel_native_qemu_pci_bridge_test.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o build/pci_native.o build/pci_scan_native.o build/pci_topology_native.o build/pci_config_native.o build/pci_config_x86_native.o linker-native.ld
	$(LD) -nostdlib -z max-page-size=0x1000 -T linker-native.ld -o $@ build/entry_native.o build/exception_stubs_native.o build/kernel_native_qemu_pci_bridge_test.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o build/pci_native.o build/pci_scan_native.o build/pci_topology_native.o build/pci_config_native.o build/pci_config_x86_native.o

native-kernel-qemu-pci-bridge-test: build/vgk-kernel-native-qemu-pci-bridge-test.elf

build/vgk-kernel-native-qemu-pci-scan-test.elf: build/entry_native.o build/exception_stubs_native.o build/kernel_native_qemu_pci_scan_test.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o build/pci_native.o build/pci_scan_native.o build/pci_config_native.o build/pci_config_x86_native.o linker-native.ld
	$(LD) -nostdlib -z max-page-size=0x1000 -T linker-native.ld -o $@ build/entry_native.o build/exception_stubs_native.o build/kernel_native_qemu_pci_scan_test.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o build/pci_native.o build/pci_scan_native.o build/pci_config_native.o build/pci_config_x86_native.o

native-kernel-qemu-pci-scan-test: build/vgk-kernel-native-qemu-pci-scan-test.elf

build/kernel_native.o: src/kernel_native.c include/vgk_boot_info.h include/vgk_framebuffer.h include/vgk_acpi.h include/vgk_apic_mapping.h include/vgk_memory.h include/vgk_cpu_features.h include/vgk_paging.h include/vgk_paging_preflight.h include/vgk_paging_ranges.h include/vgk_paging_requirements.h include/vgk_ist_stacks.h include/vgk_gdt.h include/vgk_interrupts.h include/vgk_idtr.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

# Isolated test image: only this kernel build activates GDTR/TR/IDTR and triggers #PF.
build/exception_stubs_qemu_pf_test.o: boot/exception_stubs.S | build
	$(CC) -m64 -fno-pic -fno-pie -DVGK_QEMU_PAGE_FAULT_TEST -c $< -o $@

build/exception_native_qemu_pf_test.o: src/exception.c include/vgk_exception.h | build
	$(CC) $(CFLAGS) -mcmodel=small -DVGK_QEMU_PAGE_FAULT_TEST -c $< -o $@

build/kernel_native_qemu_pf_test.o: src/kernel_native.c include/vgk_paging_state.h include/vgk_exception.h include/vgk_boot_info.h include/vgk_framebuffer.h include/vgk_acpi.h include/vgk_apic_mapping.h include/vgk_memory.h include/vgk_cpu_features.h include/vgk_paging.h include/vgk_paging_preflight.h include/vgk_paging_ranges.h include/vgk_paging_requirements.h include/vgk_ist_stacks.h include/vgk_gdt.h include/vgk_interrupts.h include/vgk_idtr.h | build
	$(CC) $(CFLAGS) -mcmodel=small -DVGK_QEMU_PAGE_FAULT_TEST -c $< -o $@

build/vgk-kernel-native-qemu-pf-test.elf: build/entry_native.o build/exception_stubs_qemu_pf_test.o build/exception_native_qemu_pf_test.o build/kernel_native_qemu_pf_test.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o linker-native.ld
	$(LD) -nostdlib -z max-page-size=0x1000 -T linker-native.ld -o $@ build/entry_native.o build/exception_stubs_qemu_pf_test.o build/exception_native_qemu_pf_test.o build/kernel_native_qemu_pf_test.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o

native-kernel-qemu-pf-test: build/vgk-kernel-native-qemu-pf-test.elf
	python3 tests/check_qemu_pf_test_kernel.py build/vgk-kernel-native-qemu-pf-test.elf

# Separate isolated image: a not-present #PF gate forces the CPU to deliver #DF.
build/exception_stubs_qemu_df_test.o: boot/exception_stubs.S | build
	$(CC) -m64 -fno-pic -fno-pie -DVGK_QEMU_PAGE_FAULT_TEST -DVGK_QEMU_DOUBLE_FAULT_TEST -c $< -o $@

build/exception_native_qemu_df_test.o: src/exception.c include/vgk_exception.h | build
	$(CC) $(CFLAGS) -mcmodel=small -DVGK_QEMU_PAGE_FAULT_TEST -DVGK_QEMU_DOUBLE_FAULT_TEST -c $< -o $@

build/kernel_native_qemu_df_test.o: src/kernel_native.c include/vgk_paging_state.h include/vgk_exception.h include/vgk_boot_info.h include/vgk_framebuffer.h include/vgk_acpi.h include/vgk_apic_mapping.h include/vgk_memory.h include/vgk_cpu_features.h include/vgk_paging.h include/vgk_paging_preflight.h include/vgk_paging_ranges.h include/vgk_paging_requirements.h include/vgk_ist_stacks.h include/vgk_gdt.h include/vgk_interrupts.h include/vgk_idtr.h | build
	$(CC) $(CFLAGS) -mcmodel=small -DVGK_QEMU_PAGE_FAULT_TEST -DVGK_QEMU_DOUBLE_FAULT_TEST -c $< -o $@

build/vgk-kernel-native-qemu-df-test.elf: build/entry_native.o build/exception_stubs_qemu_df_test.o build/exception_native_qemu_df_test.o build/kernel_native_qemu_df_test.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o linker-native.ld
	$(LD) -nostdlib -z max-page-size=0x1000 -T linker-native.ld -o $@ build/entry_native.o build/exception_stubs_qemu_df_test.o build/exception_native_qemu_df_test.o build/kernel_native_qemu_df_test.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o

native-kernel-qemu-df-test: build/vgk-kernel-native-qemu-df-test.elf
	python3 tests/check_qemu_df_test_kernel.py build/vgk-kernel-native-qemu-df-test.elf

build/cpu_features_native.o: src/cpu_features.c include/vgk_cpu_features.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/memory_native.o: src/memory.c include/vgk_memory.h include/vgk_boot_info.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/acpi_native.o: src/acpi.c include/vgk_acpi.h include/vgk_boot_info.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/paging_native.o: src/paging.c include/vgk_paging.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/paging_requirements_native.o: src/paging_requirements.c include/vgk_paging_requirements.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/gdt_native.o: src/gdt.c include/vgk_gdt.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/interrupts_native.o: src/interrupts.c include/vgk_interrupts.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/idtr_native.o: src/idtr.c include/vgk_idtr.h include/vgk_interrupts.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/ist_stacks_native.o: src/ist_stacks.c include/vgk_ist_stacks.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/paging_state_native.o: src/paging_state.c include/vgk_paging_state.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/pci_native.o: src/pci.c include/vgk_pci.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/pci_scan_native.o: src/pci_scan.c include/vgk_pci_scan.h include/vgk_pci_config.h include/vgk_pci.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/pci_topology_native.o: src/pci_topology.c include/vgk_pci_topology.h include/vgk_pci_scan.h include/vgk_pci_config.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/pci_config_native.o: src/pci_config.c include/vgk_pci_config.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/pci_config_x86_native.o: src/pci_config_x86.c include/vgk_pci_config.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

pci-config-native-compile-test: build/pci_config_native.o build/pci_config_x86_native.o

ist-stacks-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/ist_stacks.c tests/test_ist_stacks.c -o build/test_ist_stacks
	./build/test_ist_stacks

gdt-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/gdt.c tests/test_gdt.c -o build/test_gdt
	./build/test_gdt

build/vgk-kernel-native-qemu-paging-state-test.elf: build/entry_native.o build/exception_stubs_native.o build/kernel_native_qemu_paging_state_test.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o linker-native.ld
	$(LD) -nostdlib -z max-page-size=0x1000 -T linker-native.ld -o $@ build/entry_native.o build/exception_stubs_native.o build/kernel_native_qemu_paging_state_test.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o

native-kernel-qemu-paging-state-test: build/vgk-kernel-native-qemu-paging-state-test.elf
	python3 tests/check_native_kernel.py build/vgk-kernel-native-qemu-paging-state-test.elf

build/vgk-kernel-native.elf: build/entry_native.o build/exception_stubs_native.o build/kernel_native.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o build/pci_native.o build/pci_scan_native.o build/pci_config_native.o build/pci_config_x86_native.o linker-native.ld
	$(LD) -nostdlib -z max-page-size=0x1000 -T linker-native.ld -o $@ build/entry_native.o build/exception_stubs_native.o build/kernel_native.o build/memory_native.o build/acpi_native.o build/cpu_features_native.o build/paging_native.o build/paging_requirements_native.o build/gdt_native.o build/interrupts_native.o build/idtr_native.o build/ist_stacks_native.o build/paging_ranges_native.o build/paging_preflight_native.o build/apic_mapping_native.o build/paging_state_native.o build/pci_native.o build/pci_scan_native.o build/pci_config_native.o build/pci_config_x86_native.o

native-kernel: build/vgk-kernel-native.elf

native-kernel-test: build/vgk-kernel-native.elf gdt-test ist-stacks-test idtr-test pci-config-test pci-scan-test
	python3 tests/check_native_kernel.py build/vgk-kernel-native.elf
	python3 tests/check_exception_stubs.py build/vgk-kernel-native.elf

memory-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/memory.c tests/test_memory.c -o build/test_memory
	./build/test_memory

apic-mapping-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/acpi.c src/paging.c src/apic_mapping.c tests/test_apic_mapping.c -o build/test_apic_mapping
	./build/test_apic_mapping

build/apic_mapping_native.o: src/apic_mapping.c include/vgk_apic_mapping.h include/vgk_acpi.h include/vgk_cpu_features.h include/vgk_paging.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/apic_mapping_uefi.obj: src/apic_mapping.c include/vgk_apic_mapping.h include/vgk_acpi.h include/vgk_cpu_features.h include/vgk_paging.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -c $< -o $@

apic-mapping-compile-test: build/apic_mapping_native.o build/apic_mapping_uefi.obj

acpi-test: apic-mapping-compile-test | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/acpi.c tests/test_acpi.c -o build/test_acpi
	./build/test_acpi
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/acpi.c src/paging.c tests/test_acpi_madt.c -o build/test_acpi_madt
	./build/test_acpi_madt
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/acpi.c src/paging.c src/apic_mapping.c tests/test_apic_mapping.c -o build/test_apic_mapping
	./build/test_apic_mapping

paging-requirements-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/paging_requirements.c tests/test_paging_requirements.c -o build/test_paging_requirements
	./build/test_paging_requirements

build/paging_ranges_native.o: src/paging_ranges.c include/vgk_paging_ranges.h include/vgk_boot_info.h include/vgk_framebuffer.h include/vgk_paging_requirements.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/paging_preflight_native.o: src/paging_preflight.c include/vgk_paging_preflight.h include/vgk_paging_ranges.h include/vgk_paging_requirements.h include/vgk_boot_info.h | build
	$(CC) $(CFLAGS) -mcmodel=small -c $< -o $@

build/paging_ranges_uefi.obj: src/paging_ranges.c include/vgk_paging_ranges.h include/vgk_boot_info.h include/vgk_framebuffer.h include/vgk_paging_requirements.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -c $< -o $@

build/paging_preflight_uefi.obj: src/paging_preflight.c include/vgk_paging_preflight.h include/vgk_paging_ranges.h include/vgk_paging_requirements.h include/vgk_boot_info.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -c $< -o $@

paging-ranges-compile-test: build/paging_ranges_native.o build/paging_ranges_uefi.obj build/paging_preflight_native.o build/paging_preflight_uefi.obj

paging-ranges-test: paging-ranges-compile-test paging-preflight-test | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/paging_ranges.c src/paging_requirements.c tests/test_paging_ranges.c -o build/test_paging_ranges
	./build/test_paging_ranges

paging-preflight-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/paging_preflight.c src/paging_ranges.c src/paging_requirements.c tests/test_paging_preflight.c -o build/test_paging_preflight
	./build/test_paging_preflight

paging-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/paging.c src/paging_requirements.c tests/test_paging.c -o build/test_paging
	./build/test_paging

cpu-features-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/cpu_features.c tests/test_cpu_features.c -o build/test_cpu_features
	./build/test_cpu_features

paging-state-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/paging_state.c tests/test_paging_state.c -o build/test_paging_state
	./build/test_paging_state

idtr-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/idtr.c tests/test_idtr.c -o build/test_idtr
	./build/test_idtr

interrupts-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/interrupts.c tests/test_interrupts.c -o build/test_interrupts
	./build/test_interrupts

build/exception_stubs_test.o: boot/exception_stubs.S | build
	$(CC) -m64 -fno-pic -fno-pie -c $< -o $@

gdt-idt-contract-test: build/exception_stubs_test.o | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -no-pie -Iinclude src/gdt.c src/interrupts.c src/ist_stacks.c tests/test_gdt_idt_contract.c build/exception_stubs_test.o -o build/test_gdt_idt_contract
	./build/test_gdt_idt_contract

exception-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/exception.c tests/test_exception.c -o build/test_exception
	./build/test_exception

build/bootx64.obj: boot/uefi/bootx64.c boot/uefi/uefi_page_table_pool.h include/vgk_paging_pool_policy.h include/vgk_boot_info.h include/vgk_acpi.h include/vgk_cpu_features.h include/vgk_paging_preflight.h include/vgk_paging_ranges.h include/vgk_paging_requirements.h boot/uefi/uefi_graphics.h include/vgk_framebuffer.h boot/uefi/uefi_file.h boot/uefi/uefi_services.h boot/uefi/uefi_release_verify.h boot/crypto/manifest.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -Iboot/uefi -Iboot/crypto -c $< -o $@

# Most UEFI functions use Microsoft x64 ABI; this bridge prepares the native
# kernel entry register contract (System V: VGK_BOOT_INFO in RDI).
build/uefi_kernel_entry.obj: boot/uefi/uefi_kernel_entry.S boot/uefi/uefi_kernel_entry.h include/vgk_boot_info.h | build
	$(CLANG) --target=x86_64-pc-win32-coff -mno-red-zone -c boot/uefi/uefi_kernel_entry.S -o $@

build/uefi_file_reader.obj: boot/uefi/uefi_file_reader.c boot/uefi/uefi_file_reader.h boot/uefi/uefi_file.h boot/crypto/manifest.h boot/crypto/integrity.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iboot/uefi -Iboot/crypto -c $< -o $@

build/elf_loader.obj: boot/uefi/elf_loader.c boot/uefi/elf_loader.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iboot/uefi -c $< -o $@

build/uefi_elf_allocator.obj: boot/uefi/uefi_elf_allocator.c boot/uefi/uefi_elf_allocator.h boot/uefi/elf_loader.h boot/uefi/uefi_services.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iboot/uefi -c $< -o $@

build/uefi_pci.obj: boot/uefi/uefi_pci.c boot/uefi/uefi_pci.h boot/uefi/uefi_services.h include/vgk_pci.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -Iboot/uefi -c $< -o $@

build/pci_uefi.obj: src/pci.c include/vgk_pci.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -c $< -o $@

build/uefi_memory_map.obj: boot/uefi/uefi_memory_map.c boot/uefi/uefi_memory_map.h boot/uefi/uefi_services.h include/vgk_boot_info.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -Iboot/uefi -c $< -o $@

# Shared preflight modules are compiled and linked into the UEFI loader.
build/paging_requirements_uefi.obj: src/paging_requirements.c include/vgk_paging_requirements.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -c $< -o $@


build/acpi_uefi.obj: src/acpi.c include/vgk_acpi.h include/vgk_boot_info.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -c $< -o $@

build/cpu_features_uefi.obj: src/cpu_features.c include/vgk_cpu_features.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -c $< -o $@

build/uefi_release_verify.obj: boot/uefi/uefi_release_verify.c boot/uefi/uefi_release_verify.h boot/uefi/uefi_file_reader.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iboot/uefi -Iboot/crypto -c $< -o $@

build/sha256.obj: $(CRYPTO_DIR)/sha256.c | build
	$(CLANG) $(UEFI_CFLAGS) -I$(CRYPTO_DIR) -c $< -o $@

build/integrity.obj: $(CRYPTO_DIR)/integrity.c | build
	$(CLANG) $(UEFI_CFLAGS) -I$(CRYPTO_DIR) -c $< -o $@

build/manifest.obj: $(CRYPTO_DIR)/manifest.c | build
	$(CLANG) $(UEFI_CFLAGS) -I$(CRYPTO_DIR) -I$(MONOCYPHER_DIR) -c $< -o $@

build/ed25519.obj: $(CRYPTO_DIR)/ed25519.c | build
	$(CLANG) $(UEFI_CFLAGS) -I$(CRYPTO_DIR) -I$(MONOCYPHER_DIR) -c $< -o $@

build/monocypher.obj: $(MONOCYPHER_DIR)/monocypher.c | build
	$(CLANG) $(UEFI_CFLAGS) -I$(MONOCYPHER_DIR) -c $< -o $@

build/monocypher_ed25519.obj: $(MONOCYPHER_DIR)/monocypher-ed25519.c | build
	$(CLANG) $(UEFI_CFLAGS) -I$(MONOCYPHER_DIR) -c $< -o $@

build/BOOTX64.EFI: build/bootx64.obj build/uefi_page_table_pool.obj build/paging_pool_policy_uefi.obj build/uefi_pci.obj build/pci_uefi.obj build/uefi_kernel_entry.obj build/elf_loader.obj build/uefi_elf_allocator.obj build/uefi_memory_map.obj build/paging_requirements_uefi.obj build/paging_ranges_uefi.obj build/paging_preflight_uefi.obj build/acpi_uefi.obj build/cpu_features_uefi.obj build/uefi_file_reader.obj build/uefi_release_verify.obj build/sha256.obj build/integrity.obj build/manifest.obj build/ed25519.obj build/monocypher.obj build/monocypher_ed25519.obj
	$(LLD_LINK) $(UEFI_LDFLAGS) /out:$@ $^

uefi: build/BOOTX64.EFI

uefi-test: build/BOOTX64.EFI build/uefi_page_table_pool.obj build/paging_pool_policy_uefi.obj uefi-page-table-pool-test
	python3 tests/check_uefi_image.py build/BOOTX64.EFI

build/paging_pool_policy_uefi.obj: src/paging_pool_policy.c include/vgk_paging_pool_policy.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -c $< -o $@

build/uefi_page_table_pool.obj: boot/uefi/uefi_page_table_pool.c boot/uefi/uefi_page_table_pool.h include/vgk_paging_pool_policy.h | build
	$(CLANG) $(UEFI_CFLAGS) -Iinclude -Iboot/uefi -c $< -o $@

uefi-page-table-pool-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude -Iboot/uefi src/paging_pool_policy.c boot/uefi/uefi_page_table_pool.c tests/test_uefi_page_table_pool.c -o build/test_uefi_page_table_pool
	./build/test_uefi_page_table_pool

# Compile and link the trusted-key path with a test-only key.
# This image is for CI only and is never published as a release artifact.
build/bootx64-keyed-test.obj: boot/uefi/bootx64.c boot/uefi/uefi_graphics.h include/vgk_framebuffer.h boot/uefi/uefi_file.h boot/uefi/uefi_services.h boot/uefi/uefi_release_verify.h boot/uefi/uefi_file_reader.h boot/uefi/elf_loader.h boot/uefi/uefi_elf_allocator.h boot/uefi/uefi_memory_map.h boot/uefi/uefi_kernel_entry.h boot/uefi/uefi_page_table_pool.h include/vgk_boot_info.h include/vgk_paging_pool_policy.h include/vgk_acpi.h include/vgk_cpu_features.h include/vgk_paging_preflight.h include/vgk_paging_ranges.h include/vgk_paging_requirements.h tests/fixtures/vgk_trusted_public_key.h | build
	$(CLANG) $(UEFI_CFLAGS) -Itests/fixtures -Iinclude -Iboot/uefi -Iboot/crypto -c $< -o $@

build/BOOTX64-KEYED-TEST.EFI: build/bootx64-keyed-test.obj build/uefi_page_table_pool.obj build/paging_pool_policy_uefi.obj build/uefi_pci.obj build/pci_uefi.obj build/uefi_kernel_entry.obj build/elf_loader.obj build/uefi_elf_allocator.obj build/uefi_memory_map.obj build/paging_requirements_uefi.obj build/paging_ranges_uefi.obj build/paging_preflight_uefi.obj build/acpi_uefi.obj build/cpu_features_uefi.obj build/uefi_file_reader.obj build/uefi_release_verify.obj build/sha256.obj build/integrity.obj build/manifest.obj build/ed25519.obj build/monocypher.obj build/monocypher_ed25519.obj
	$(LLD_LINK) $(UEFI_LDFLAGS) /out:$@ $^

# QEMU image uses a fresh ephemeral key generated by the CI job.
build/bootx64-qemu-test.obj: boot/uefi/bootx64.c boot/uefi/uefi_page_table_pool.h include/vgk_paging_pool_policy.h boot/uefi/uefi_graphics.h include/vgk_framebuffer.h boot/uefi/uefi_file.h boot/uefi/uefi_services.h boot/uefi/uefi_release_verify.h boot/uefi/uefi_file_reader.h boot/uefi/elf_loader.h boot/uefi/uefi_elf_allocator.h boot/uefi/uefi_memory_map.h boot/uefi/uefi_kernel_entry.h include/vgk_boot_info.h include/vgk_acpi.h include/vgk_cpu_features.h include/vgk_paging_preflight.h include/vgk_paging_ranges.h include/vgk_paging_requirements.h build/vgk_trusted_public_key.h | build
	$(CLANG) $(UEFI_CFLAGS) -DVGK_UEFI_TEST_FORCE_POOL_GROWTH -Ibuild -Iinclude -Iboot/uefi -Iboot/crypto -c $< -o $@

build/BOOTX64-QEMU-TEST.EFI: build/bootx64-qemu-test.obj build/uefi_page_table_pool.obj build/paging_pool_policy_uefi.obj build/uefi_pci.obj build/pci_uefi.obj build/uefi_kernel_entry.obj build/elf_loader.obj build/uefi_elf_allocator.obj build/uefi_memory_map.obj build/paging_requirements_uefi.obj build/paging_ranges_uefi.obj build/paging_preflight_uefi.obj build/acpi_uefi.obj build/cpu_features_uefi.obj build/uefi_file_reader.obj build/uefi_release_verify.obj build/sha256.obj build/integrity.obj build/manifest.obj build/ed25519.obj build/monocypher.obj build/monocypher_ed25519.obj
	$(LLD_LINK) $(UEFI_LDFLAGS) /out:$@ $^

uefi-qemu-image: build/BOOTX64-QEMU-TEST.EFI

uefi-keyed-compile-test: build/bootx64-keyed-test.obj

uefi-keyed-link-test: build/BOOTX64-KEYED-TEST.EFI
	python3 tests/check_uefi_image.py $<

uefi-abi-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iboot/uefi tests/test_uefi_file_abi.c -o build/test_uefi_file_abi
	./build/test_uefi_file_abi

boot-info-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/test_boot_info.c -o build/test_boot_info
	./build/test_boot_info

uefi-services-abi-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iboot/uefi tests/test_uefi_services_abi.c -o build/test_uefi_services_abi
	./build/test_uefi_services_abi

uefi-elf-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iboot/uefi boot/uefi/elf_loader.c tests/test_elf_loader.c -o build/test_elf_loader
	./build/test_elf_loader

uefi-elf-allocator-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iboot/uefi boot/uefi/uefi_elf_allocator.c tests/test_uefi_elf_allocator.c -o build/test_uefi_elf_allocator
	./build/test_uefi_elf_allocator

uefi-memory-map-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude -Iboot/uefi boot/uefi/uefi_memory_map.c tests/test_uefi_memory_map.c -o build/test_uefi_memory_map
	./build/test_uefi_memory_map

uefi-reader-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iboot/uefi -Iboot/crypto tests/test_uefi_file_reader.c boot/uefi/uefi_file_reader.c -o build/test_uefi_file_reader
	./build/test_uefi_file_reader

uefi-manifest-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iboot/uefi -Iboot/crypto -Iboot/crypto/monocypher boot/crypto/sha256.c boot/crypto/integrity.c boot/crypto/manifest.c boot/crypto/ed25519.c boot/crypto/monocypher/monocypher.c boot/crypto/monocypher/monocypher-ed25519.c boot/uefi/uefi_file_reader.c boot/uefi/uefi_release_verify.c tests/test_uefi_manifest_integration.c -o build/test_uefi_manifest_integration
	./build/test_uefi_manifest_integration

vgkm-test: | build
	PYTHONPATH=tools python3 -m unittest discover -s tests -p 'test_vgkm.py' -v

keygen-test: | build
	python3 -m unittest discover -s tests -p 'test_klucz_zaufania.py' -v

security-test: keygen-test vgkm-test sha256-test integrity-test ed25519-test manifest-test uefi-manifest-test uefi-memory-map-test uefi-elf-test uefi-elf-allocator-test framebuffer-test
	python3 -m unittest discover -s tests -p 'test_sprawdz_wydanie.py' -v

sha256-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iboot/crypto boot/crypto/sha256.c tests/test_sha256.c -o build/test_sha256
	./build/test_sha256

integrity-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iboot/crypto boot/crypto/sha256.c boot/crypto/integrity.c tests/test_integrity.c -o build/test_integrity
	./build/test_integrity

ed25519-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iboot/crypto -Iboot/crypto/monocypher boot/crypto/monocypher/monocypher.c boot/crypto/monocypher/monocypher-ed25519.c boot/crypto/ed25519.c tests/test_ed25519.c -o build/test_ed25519
	./build/test_ed25519

manifest-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iboot/crypto -Iboot/crypto/monocypher boot/crypto/sha256.c boot/crypto/integrity.c boot/crypto/monocypher/monocypher.c boot/crypto/monocypher/monocypher-ed25519.c boot/crypto/ed25519.c boot/crypto/manifest.c tests/test_manifest.c -o build/test_manifest
	./build/test_manifest

check-tools:
	@command -v grub-mkrescue >/dev/null || (echo "Missing tool: grub-mkrescue"; exit 1)
	@command -v xorriso >/dev/null || (echo "Missing tool: xorriso"; exit 1)
	@command -v grub-file >/dev/null || (echo "Missing tool: grub-file"; exit 1)

iso: check-tools build/vgk-kernel.elf
	mkdir -p build/iso/boot/grub
	cp build/vgk-kernel.elf build/iso/boot/vgk-kernel.elf
	cp boot/grub.cfg build/iso/boot/grub/grub.cfg
	grub-mkrescue -o build/VGK-0.1.iso build/iso

clean:
	rm -rf build

framebuffer-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/test_framebuffer.c -o build/test_framebuffer
	./build/test_framebuffer

pci-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/pci.c tests/test_pci.c -o build/test_pci
	./build/test_pci

pci-config-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/pci_config.c tests/test_pci_config.c -o build/test_pci_config
	./build/test_pci_config

pci-scan-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/pci.c src/pci_config.c src/pci_scan.c tests/test_pci_scan.c -o build/test_pci_scan
	./build/test_pci_scan

uefi-pci-test: | build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Iinclude -Iboot/uefi src/pci.c boot/uefi/uefi_pci.c tests/test_uefi_pci.c -o build/test_uefi_pci
	./build/test_uefi_pci
