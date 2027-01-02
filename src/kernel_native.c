#include <stdint.h>
#include <stddef.h>
#include "vgk_boot_info.h"
#include "vgk_acpi.h"
#include "vgk_memory.h"
#include "vgk_cpu_features.h"
#include "vgk_paging.h"
#include "vgk_paging_preflight.h"
#include "vgk_apic_mapping.h"
#include "vgk_ist_stacks.h"
#include "vgk_gdt.h"
#include "vgk_interrupts.h"
#include "vgk_idtr.h"
#include "vgk_exception.h"
#include "vgk_paging_state.h"
#include "vgk_pci_config.h"
#include "vgk_pci_scan.h"
#include "vgk_pci_topology.h"

#define COM1_PORT 0x3F8U
#define VGK_X86_64_LOW_CANONICAL_LIMIT (UINT64_C(1) << 47)
#define VGK_ACPI_RSDP_MAX_READ_SIZE UINT64_C(4096)

/* Prepared in BSS; deliberately not loaded with LGDT or LTR yet. */
static VGK_TSS64 vgk_kernel_tss __attribute__((aligned(16)));
static uint64_t vgk_kernel_gdt[VGK_GDT_ENTRY_COUNT] __attribute__((aligned(16)));
/* Prepared in BSS but deliberately not loaded with LIDT yet. */
static VGK_IDT_GATE vgk_kernel_idt[VGK_IDT_VECTOR_COUNT] __attribute__((aligned(16)));
/* Prepared in BSS; deliberately not loaded with LIDT. */
static VGK_IDTR vgk_kernel_idtr __attribute__((aligned(16)));

extern char vgk_boot_stack[];
extern char vgk_boot_stack_top[];
#ifdef VGK_QEMU_PAGE_FAULT_TEST
extern void vgk_double_fault_test_stub(void);
#endif

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void serial_init(void)
{
    outb(COM1_PORT + 1U, 0x00U);
    outb(COM1_PORT + 3U, 0x80U);
    outb(COM1_PORT + 0U, 0x01U);
    outb(COM1_PORT + 1U, 0x00U);
    outb(COM1_PORT + 3U, 0x03U);
    outb(COM1_PORT + 2U, 0xC7U);
    outb(COM1_PORT + 4U, 0x0BU);
}

static void serial_write_char(char value)
{
    unsigned int timeout = 100000U;
    while ((inb(COM1_PORT + 5U) & 0x20U) == 0U && timeout != 0U)
        --timeout;
    if (timeout != 0U)
        outb(COM1_PORT, (uint8_t)value);
}

static void serial_write(const char *message)
{
    while (*message != '\0')
        serial_write_char(*message++);
}

static void serial_write_hex(uint64_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    char buffer[16];
    size_t count = 0;

    do {
        buffer[count++] = digits[value & 0xFU];
        value >>= 4;
    } while (value != 0U && count < sizeof(buffer));

    serial_write("0x");
    while (count != 0U)
        serial_write_char(buffer[--count]);
}

/*
 * Record the firmware-inherited paging state before VGK considers any future
 * transition. This is diagnostic only: the capture routine reads control
 * registers and EFER but never changes them or invalidates TLB entries.
 */
static int report_firmware_paging_state(void)
{
    VGK_PAGING_STATE state;
    VGK_PAGING_STATE_RESULT result = vgk_paging_state_capture(&state);

    if (result != VGK_PAGING_STATE_OK) {
        serial_write("VGK: nie udalo sie odczytac stanu stronicowania, kod = ");
        serial_write_hex((uint64_t)result);
        serial_write("\r\n");
        return 0;
    }

    serial_write("VGK: stan stronicowania firmware CR0=");
    serial_write_hex(state.cr0);
    serial_write(" CR3=");
    serial_write_hex(state.cr3);
    serial_write(" CR4=");
    serial_write_hex(state.cr4);
    serial_write(" EFER=");
    serial_write_hex(state.efer);
    serial_write(" root=");
    serial_write_hex(state.root_physical);
    serial_write(" fizyczne_bity=");
    serial_write_hex(state.physical_address_bits);
    serial_write(" poziomy=");
    serial_write(state.five_level_paging_active != 0U ? "5" : "4");
    serial_write(" PCID=");
    serial_write(state.pcid_enabled != 0U ? "ON" : "OFF");
    serial_write(" NXE=");
    serial_write(state.nx_enabled != 0U ? "ON" : "OFF");
    serial_write(" PGE=");
    serial_write(state.global_pages_enabled != 0U ? "ON" : "OFF");
    serial_write(" WP=");
    serial_write(state.write_protect_enabled != 0U ? "ON" : "OFF");
    serial_write("\r\n");
    serial_write("VGK: odczyt stanu stronicowania zakonczony; rejestry nie zostaly zmienione.\r\n");
    if (!vgk_paging_state_allows_four_level_builder(&state)) {
        if (state.five_level_paging_active != 0U) {
            serial_write("VGK: LA57 jest aktywne; czteropoziomowy budowniczy tablic stron zostaje zablokowany.\r\n");
        } else {
            serial_write("VGK: NXE nie jest aktywne; budowniczy stron z wpisami NX zostaje zablokowany.\r\n");
        }
        return 0;
    }
    return 1;
}

typedef struct {
    uint64_t rsdp_length;
    VGK_ACPI_MADT_INFO madt;
    VGK_ACPI_MADT_MMIO_RANGE ranges[VGK_ACPI_MADT_MAX_MMIO_RANGES];
    size_t range_count;
    uint8_t plan_valid;
} VGK_APIC_BOOT_CONTEXT;

/*
 * ACPI routines validate each physical range against the normalized firmware
 * map before calling this reader. At this early boot stage the firmware's
 * physical-address view is still available; this callback only copies bytes.
 */
static int kernel_acpi_read_physical(
    void *context,
    uint64_t physical_address,
    uint8_t *destination,
    size_t length)
{
    const volatile uint8_t *source;

    (void)context;
    if (physical_address == 0U || destination == 0 || length == 0U ||
        physical_address >= VGK_X86_64_LOW_CANONICAL_LIMIT ||
        (uint64_t)length >
            VGK_X86_64_LOW_CANONICAL_LIMIT - physical_address ||
        physical_address > UINT64_MAX - (uint64_t)(length - 1U) ||
        physical_address > (uint64_t)UINTPTR_MAX ||
        (uintptr_t)(length - 1U) >
            UINTPTR_MAX - (uintptr_t)physical_address)
        return 0;

    source = (const volatile uint8_t *)(uintptr_t)physical_address;
    for (size_t i = 0U; i < length; ++i)
        destination[i] = source[i];
    return 1;
}

/*
 * Validate RSDP/MADT and construct the APIC plan before page-table allocation.
 * A missing/unsupported APIC plan is non-fatal: VGK can still prepare its
 * other inactive mappings, but it will not prepare APIC MMIO windows.
 */
static uint32_t kernel_read_le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] |
           ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) |
           ((uint32_t)bytes[3] << 24);
}

static uint64_t kernel_read_le64(const uint8_t *bytes)
{
    return (uint64_t)kernel_read_le32(bytes) |
           ((uint64_t)kernel_read_le32(bytes + 4U) << 32);
}

static void kernel_log_apic_memory_coverage(
    const VGK_MEMORY_MAP_ENTRY *memory_map,
    size_t memory_map_count,
    uint64_t physical_base)
{
    uint64_t range_end = physical_base + VGK_BOOT_PAGE_SIZE;
    size_t overlaps = 0U;

    serial_write("VGK: MADT MMIO base=");
    serial_write_hex(physical_base);
    serial_write(" firmware-map=");
    for (size_t i = 0U; i < memory_map_count; ++i) {
        uint64_t entry_end;
        if (memory_map[i].length == 0U ||
            memory_map[i].base >
                UINT64_MAX - memory_map[i].length)
            continue;
        entry_end = memory_map[i].base + memory_map[i].length;
        if (memory_map[i].base < range_end &&
            physical_base < entry_end) {
            serial_write("[base=");
            serial_write_hex(memory_map[i].base);
            serial_write(",len=");
            serial_write_hex(memory_map[i].length);
            serial_write(",type=");
            serial_write_hex(memory_map[i].type);
            serial_write("]");
            ++overlaps;
        }
    }
    if (overlaps == 0U)
        serial_write("NONE");
    serial_write("\r\n");
}

static void kernel_log_madt_diagnostics(
    const VGK_MEMORY_MAP_ENTRY *memory_map,
    size_t memory_map_count,
    const VGK_ACPI_TABLE_REF *madt_ref)
{
    uint8_t fixed_fields[8];
    uint8_t entry_header[2];
    uint8_t entry[255];
    uint64_t local_apic_base;
    uint32_t offset = 44U;

    if (memory_map == 0 || madt_ref == 0 ||
        madt_ref->length < 44U ||
        madt_ref->physical_address >
            UINT64_MAX - 36U ||
        !kernel_acpi_read_physical(
            0, madt_ref->physical_address + 36U,
            fixed_fields, sizeof(fixed_fields))) {
        serial_write("VGK: diagnostyka MADT: nie mozna odczytac pol stalych.\r\n");
        return;
    }

    local_apic_base = kernel_read_le32(fixed_fields);
    serial_write("VGK: diagnostyka MADT: wpisy i zakresy MMIO.\r\n");
    while (offset < madt_ref->length) {
        uint64_t entry_address;
        uint8_t entry_type;
        uint8_t entry_length;

        if (madt_ref->length - offset < sizeof(entry_header) ||
            madt_ref->physical_address > UINT64_MAX - offset)
            break;
        entry_address = madt_ref->physical_address + offset;
        if (!kernel_acpi_read_physical(
                0, entry_address, entry_header, sizeof(entry_header)))
            break;

        entry_type = entry_header[0];
        entry_length = entry_header[1];
        serial_write("VGK: MADT entry type=");
        serial_write_hex(entry_type);
        serial_write(" len=");
        serial_write_hex(entry_length);
        serial_write("\r\n");

        if (entry_length < 2U ||
            entry_length > madt_ref->length - offset ||
            !kernel_acpi_read_physical(
                0, entry_address, entry, entry_length))
            break;

        if (entry_type == 1U && entry_length == 12U) {
            uint64_t ioapic_base = kernel_read_le32(entry + 4U);
            kernel_log_apic_memory_coverage(
                memory_map, memory_map_count, ioapic_base);
        } else if (entry_type == 5U && entry_length == 12U) {
            local_apic_base = kernel_read_le64(entry + 4U);
        }
        offset += entry_length;
    }

    kernel_log_apic_memory_coverage(
        memory_map, memory_map_count, local_apic_base);
}

static int prepare_apic_boot_context(
    const VGK_BOOT_INFO *boot_info,
    const VGK_CPU_FEATURES *cpu_features,
    VGK_APIC_BOOT_CONTEXT *context)
{
    const VGK_MEMORY_MAP_ENTRY *memory_map;
    const volatile uint8_t *rsdp;
    VGK_ACPI_TABLE_REF madt_ref;
    VGK_ACPI_STATUS acpi_status;
    VGK_APIC_MAPPING_RESULT apic_status;
    size_t memory_map_count;

    if (boot_info == 0 || cpu_features == 0 || context == 0)
        return 0;

    context->rsdp_length = 0U;
    context->range_count = 0U;
    context->plan_valid = 0U;

    if ((boot_info->flags & VGK_BOOT_FLAG_ACPI) == 0U)
        return 1;

    if (boot_info->memory_map_address == 0U ||
        boot_info->memory_map_size == 0U ||
        boot_info->acpi_rsdp_address == 0U ||
        boot_info->acpi_rsdp_address >=
            VGK_X86_64_LOW_CANONICAL_LIMIT - VGK_ACPI_RSDP_MAX_READ_SIZE ||
        boot_info->memory_map_size % sizeof(VGK_MEMORY_MAP_ENTRY) != 0U)
        return 0;

    memory_map_count = (size_t)(
        boot_info->memory_map_size / sizeof(VGK_MEMORY_MAP_ENTRY));

    memory_map = (const VGK_MEMORY_MAP_ENTRY *)(uintptr_t)
        boot_info->memory_map_address;
    rsdp = (const volatile uint8_t *)(uintptr_t)
        boot_info->acpi_rsdp_address;

    if (!vgk_acpi_rsdp_validate(
            memory_map, memory_map_count,
            boot_info->acpi_rsdp_address,
            cpu_features->physical_address_bits,
            rsdp, &context->rsdp_length))
        return 0;

    serial_write("VGK: RSDP ACPI zweryfikowany.\r\n");

    if (cpu_features->local_apic_supported == 0U ||
        cpu_features->apic_base_valid == 0U ||
        cpu_features->mmio_uc_supported == 0U ||
        cpu_features->nx_supported == 0U) {
        serial_write("VGK: APIC MMIO pominięte; brak wymaganych możliwości CPU/PAT.\r\n");
        return 1;
    }

    acpi_status = vgk_acpi_find_madt(
        memory_map, memory_map_count,
        boot_info->acpi_rsdp_address, rsdp,
        cpu_features->physical_address_bits,
        kernel_acpi_read_physical, 0, &madt_ref);
    if (acpi_status != VGK_ACPI_OK) {
        serial_write("VGK: MADT niedostępny lub niepoprawny; APIC MMIO pominięte, kod = ");
        serial_write_hex((uint64_t)acpi_status);
        serial_write("\r\n");
        return 1;
    }

    acpi_status = vgk_acpi_madt_parse(
        memory_map, memory_map_count,
        cpu_features->physical_address_bits,
        kernel_acpi_read_physical, 0, &madt_ref, &context->madt);
    if (acpi_status != VGK_ACPI_OK) {
        kernel_log_madt_diagnostics(
            memory_map, memory_map_count, &madt_ref);
        serial_write("VGK: MADT nie przeszedł walidacji; APIC MMIO pominięte, kod = ");
        serial_write_hex((uint64_t)acpi_status);
        serial_write("\r\n");
        return 1;
    }

    apic_status = vgk_apic_build_mmio_plan(
        cpu_features, &context->madt,
        memory_map, memory_map_count,
        context->ranges, VGK_ACPI_MADT_MAX_MMIO_RANGES,
        &context->range_count);
    if (apic_status != VGK_APIC_MAPPING_OK) {
        context->range_count = 0U;
        serial_write("VGK: plan APIC MMIO nie został zaakceptowany; mapowania pominięte, kod = ");
        serial_write_hex((uint64_t)apic_status);
        serial_write("\r\n");
        return 1;
    }

    context->plan_valid = 1U;
    serial_write("VGK: zweryfikowany plan APIC MMIO; zakresy = ");
    serial_write_hex((uint64_t)context->range_count);
    serial_write("\r\n");
    return 1;
}

static int page_table_pool_is_zeroed(const VGK_BOOT_INFO *boot_info)
{
    const volatile uint64_t *words;
    uint64_t word_count;

    if (boot_info == 0 ||
        boot_info->page_table_pool_base == 0 ||
        boot_info->page_table_pool_pages < VGK_BOOT_PAGE_TABLE_POOL_MIN_PAGES ||
        boot_info->page_table_pool_pages > VGK_BOOT_PAGE_TABLE_POOL_MAX_PAGES)
        return 0;

    words = (const volatile uint64_t *)(uintptr_t)
        boot_info->page_table_pool_base;
    word_count = boot_info->page_table_pool_pages *
                 (VGK_BOOT_PAGE_SIZE / sizeof(uint64_t));
    for (uint64_t i = 0; i < word_count; ++i) {
        if (words[i] != 0)
            return 0;
    }
    return 1;
}

static VGK_PAGING_RESULT map_identity_object(
    VGK_PAGE_TABLES *tables,
    uint64_t address,
    uint64_t length,
    uint32_t permissions)
{
    const uint64_t page_mask = VGK_PAGING_PAGE_SIZE - 1U;
    uint64_t page_base;
    uint64_t offset;

    if (address == 0U || length == 0U)
        return VGK_PAGING_INVALID_ARGUMENT;

    page_base = address & ~page_mask;
    offset = address - page_base;
    if (length > UINT64_MAX - offset)
        return VGK_PAGING_BAD_ADDRESS;

    return vgk_paging_map_range(
        tables, page_base, page_base, length + offset, permissions);
}

static VGK_PAGING_RESULT map_identity_mmio_uc(
    VGK_PAGE_TABLES *tables,
    uint64_t address,
    uint64_t length)
{
    const uint64_t page_mask = VGK_PAGING_PAGE_SIZE - 1U;
    uint64_t page_base;
    uint64_t offset;

    if (address == 0U || length == 0U)
        return VGK_PAGING_INVALID_ARGUMENT;

    page_base = address & ~page_mask;
    offset = address - page_base;
    if (length > UINT64_MAX - offset)
        return VGK_PAGING_BAD_ADDRESS;

    return vgk_paging_map_mmio_uc(
        tables, page_base, page_base, length + offset);
}

/*
 * PCD+PWT selects PAT entry 3 on PAT-capable CPUs. Verify that this
 * entry is UC before preparing a framebuffer mapping with those bits.
 * On CPUs without PAT, the legacy PCD=1/PWT=1 encoding is UC.
 */


/*
 * Count every standard object and validated APIC MMIO window before
 * allocating a single page-table page. The stack is already contained in
 * a writable, NX ELF segment. RSDP/MADT validation and APIC planning have
 * already completed without modifying page tables.
 */
static int page_table_pool_has_capacity(
    const VGK_BOOT_INFO *boot_info,
    const VGK_CPU_FEATURES *cpu_features,
    const VGK_APIC_BOOT_CONTEXT *apic_context,
    int framebuffer_is_uncacheable)
{
    VGK_PAGING_REQUIREMENTS requirements;
    VGK_PAGING_VIRTUAL_RANGE additional_ranges[
        VGK_ACPI_MADT_MAX_MMIO_RANGES];
    size_t additional_count = 0U;
    VGK_PAGING_PREFLIGHT_RESULT preflight_result;

    if (boot_info == 0 || cpu_features == 0 || apic_context == 0 ||
        apic_context->plan_valid > 1U ||
        apic_context->range_count > VGK_ACPI_MADT_MAX_MMIO_RANGES)
        return 0;

    if (apic_context->plan_valid != 0U) {
        additional_count = apic_context->range_count;
        for (size_t i = 0U; i < additional_count; ++i) {
            additional_ranges[i].virtual_address =
                apic_context->ranges[i].physical_base;
            additional_ranges[i].length = apic_context->ranges[i].length;
        }
    }

    preflight_result =
        vgk_paging_preflight_calculate_with_additional_ranges(
            boot_info,
            (uint64_t)(uintptr_t)boot_info,
            apic_context->rsdp_length,
            framebuffer_is_uncacheable,
            additional_count != 0U ? additional_ranges : 0,
            additional_count,
            &requirements);
    if (preflight_result != VGK_PAGING_PREFLIGHT_OK) {
        serial_write("VGK: wspolny preflight tablic stron odrzucil dane, kod = ");
        serial_write_hex((uint64_t)preflight_result);
        serial_write("\r\n");
        return 0;
    }

    serial_write("VGK: wymagane strony tablic = ");
    serial_write_hex(requirements.total_pages);
    serial_write("; dostepne = ");
    serial_write_hex(boot_info->page_table_pool_pages);
    serial_write("\r\n");

    return requirements.total_pages <= boot_info->page_table_pool_pages;
}

static int map_acpi_root_pointer(
    const VGK_BOOT_INFO *boot_info,
    const VGK_CPU_FEATURES *cpu_features,
    VGK_PAGE_TABLES *tables)
{
    const VGK_MEMORY_MAP_ENTRY *memory_map;
    const volatile uint8_t *rsdp;
    size_t memory_map_count;
    uint64_t length = 0;

    if (boot_info == 0 || cpu_features == 0 || tables == 0 ||
        boot_info->memory_map_address == 0 ||
        boot_info->memory_map_size == 0 ||
        boot_info->memory_map_size % sizeof(VGK_MEMORY_MAP_ENTRY) != 0 ||
        boot_info->acpi_rsdp_address == 0U ||
        boot_info->acpi_rsdp_address >=
            VGK_X86_64_LOW_CANONICAL_LIMIT - VGK_ACPI_RSDP_MAX_READ_SIZE)
        return 0;

    memory_map = (const VGK_MEMORY_MAP_ENTRY *)(uintptr_t)
        boot_info->memory_map_address;
    memory_map_count = (size_t)(
        boot_info->memory_map_size / sizeof(VGK_MEMORY_MAP_ENTRY));
    rsdp = (const volatile uint8_t *)(uintptr_t)
        boot_info->acpi_rsdp_address;

    if (!vgk_acpi_rsdp_validate(
            memory_map, memory_map_count,
            boot_info->acpi_rsdp_address,
            cpu_features->physical_address_bits, rsdp, &length))
        return 0;

    return map_identity_object(
        tables, boot_info->acpi_rsdp_address, length, 0U) ==
        VGK_PAGING_OK;
}

static int build_inactive_page_tables(
    const VGK_BOOT_INFO *boot_info,
    const VGK_CPU_FEATURES *cpu_features,
    const VGK_APIC_BOOT_CONTEXT *apic_context,
    VGK_PAGE_TABLES *tables)
{
    VGK_PAGING_RESULT result;
    uint64_t stack_start = (uint64_t)(uintptr_t)vgk_boot_stack;
    uint64_t stack_end = (uint64_t)(uintptr_t)vgk_boot_stack_top;
    int stack_is_writable = 0;
    int framebuffer_is_uncacheable = 0;

    if (boot_info == 0 || cpu_features == 0 ||
        apic_context == 0 || tables == 0 ||
        cpu_features->nx_supported == 0U ||
        cpu_features->physical_address_bits < 32U ||
        stack_start == 0U || stack_end <= stack_start)
        return 0;

    for (uint32_t i = 0; i < boot_info->kernel_segment_count; ++i) {
        const VGK_KERNEL_SEGMENT *segment = &boot_info->kernel_segments[i];
        uint64_t segment_end = segment->physical_base + segment->memory_size;
        if ((segment->flags & VGK_KERNEL_SEGMENT_WRITE) != 0U &&
            (segment->flags & VGK_KERNEL_SEGMENT_EXEC) == 0U &&
            stack_start >= segment->physical_base && stack_end <= segment_end) {
            stack_is_writable = 1;
            break;
        }
    }
    if (!stack_is_writable)
        return 0;
    serial_write("VGK: zakres stosu potwierdzony jako RW+NX.\r\n");

    if ((boot_info->flags & VGK_BOOT_FLAG_FRAMEBUFFER) != 0U)
        framebuffer_is_uncacheable = cpu_features->mmio_uc_supported != 0U;

    if (!page_table_pool_has_capacity(
            boot_info, cpu_features, apic_context,
            framebuffer_is_uncacheable)) {
        serial_write("VGK: pula tablic stron za mala lub nie mozna zweryfikowac mapowan.\r\n");
        return 0;
    }
    serial_write("VGK: wstepna kontrola pojemnosci tablic stron zakonczona.\r\n");

    result = vgk_paging_init(
        tables,
        (void *)(uintptr_t)boot_info->page_table_pool_base,
        (size_t)boot_info->page_table_pool_pages,
        cpu_features->physical_address_bits,
        cpu_features->nx_supported);
    if (result != VGK_PAGING_OK)
        return 0;
    serial_write("VGK: utworzono korzen nieaktywnych tablic stron.\r\n");

    for (uint32_t i = 0; i < boot_info->kernel_segment_count; ++i) {
        const VGK_KERNEL_SEGMENT *segment = &boot_info->kernel_segments[i];
        uint32_t permissions = 0;

        if ((segment->flags & VGK_KERNEL_SEGMENT_WRITE) != 0U)
            permissions |= VGK_PAGE_WRITE;
        if ((segment->flags & VGK_KERNEL_SEGMENT_EXEC) != 0U)
            permissions |= VGK_PAGE_EXEC;

        result = vgk_paging_map_range(
            tables, segment->physical_base, segment->physical_base,
            segment->memory_size, permissions);
        if (result != VGK_PAGING_OK)
            return 0;
    }
    serial_write("VGK: segmenty ELF zmapowane.\r\n");

    /* Boot protocol and normalized map are read-only and non-executable. */
    serial_write("VGK: adres VGK_BOOT_INFO = ");
    serial_write_hex((uint64_t)(uintptr_t)boot_info);
    serial_write("\r\n");
    result = map_identity_object(
        tables, (uint64_t)(uintptr_t)boot_info,
        sizeof(*boot_info), 0U);
    if (result != VGK_PAGING_OK) {
        serial_write("VGK: blad mapowania VGK_BOOT_INFO, kod = ");
        serial_write_hex((uint64_t)result);
        serial_write("\r\n");
        return 0;
    }
    serial_write("VGK: VGK_BOOT_INFO zmapowany.\r\n");

    serial_write("VGK: adres mapy pamieci = ");
    serial_write_hex(boot_info->memory_map_address);
    serial_write("; rozmiar = ");
    serial_write_hex(boot_info->memory_map_size);
    serial_write("\r\n");
    result = map_identity_object(
        tables, boot_info->memory_map_address,
        boot_info->memory_map_size, 0U);
    if (result != VGK_PAGING_OK) {
        serial_write("VGK: blad mapowania mapy pamieci, kod = ");
        serial_write_hex((uint64_t)result);
        serial_write("\r\n");
        return 0;
    }
    serial_write("VGK: mapa pamieci zmapowana.\r\n");

    if ((boot_info->flags & VGK_BOOT_FLAG_ACPI) != 0U) {
        if (!map_acpi_root_pointer(boot_info, cpu_features, tables)) {
            serial_write("VGK: blad mapowania wskaznika ACPI RSDP.\r\n");
            return 0;
        }
        serial_write("VGK: wskaznik ACPI RSDP zmapowany tylko do odczytu i NX.\r\n");
    }


    /* The builder must remain able to access its own reserved pool. */
    result = map_identity_object(
        tables, boot_info->page_table_pool_base,
        boot_info->page_table_pool_pages * VGK_BOOT_PAGE_SIZE,
        VGK_PAGE_WRITE);
    if (result != VGK_PAGING_OK) {
        serial_write("VGK: blad mapowania puli tablic, kod = ");
        serial_write_hex((uint64_t)result);
        serial_write("\r\n");
        return 0;
    }
    serial_write("VGK: pula tablic zmapowana RW+NX.\r\n");

    /*
     * GOP framebuffer is device memory, not ordinary cacheable RAM.
     * PCD+PWT is used only after confirming that its effective type is UC.
     */
    if ((boot_info->flags & VGK_BOOT_FLAG_FRAMEBUFFER) != 0U) {
        if (!framebuffer_is_uncacheable) {
            serial_write("VGK: pomijam mapowanie framebufferu; PAT entry 3 nie jest UC.\r\n");
        } else {
            uint64_t framebuffer_length;

            if (!vgk_framebuffer_required_size(
                    boot_info->framebuffer_height,
                    boot_info->framebuffer_stride,
                    &framebuffer_length) ||
                framebuffer_length > boot_info->framebuffer_size)
                return 0;

            result = map_identity_mmio_uc(
                tables, boot_info->framebuffer_base, framebuffer_length);
            if (result != VGK_PAGING_OK) {
                serial_write("VGK: blad mapowania framebufferu GOP, kod = ");
                serial_write_hex((uint64_t)result);
                serial_write("\r\n");
                return 0;
            }
            serial_write("VGK: framebuffer GOP zmapowany RW+NX; PCD+PWT zweryfikowane jako UC.\r\n");
        }
    }

    if (apic_context->plan_valid != 0U) {
        const VGK_MEMORY_MAP_ENTRY *memory_map =
            (const VGK_MEMORY_MAP_ENTRY *)(uintptr_t)
                boot_info->memory_map_address;
        size_t memory_map_count = (size_t)(
            boot_info->memory_map_size / sizeof(VGK_MEMORY_MAP_ENTRY));
        VGK_ACPI_MADT_MMIO_RANGE applied_ranges[
            VGK_ACPI_MADT_MAX_MMIO_RANGES];
        size_t applied_count = 0U;
        VGK_APIC_MAPPING_RESULT apic_result =
            vgk_apic_prepare_mmio_mappings(
                cpu_features, &apic_context->madt,
                memory_map, memory_map_count,
                tables, applied_ranges,
                VGK_ACPI_MADT_MAX_MMIO_RANGES, &applied_count);

        if (apic_result != VGK_APIC_MAPPING_OK ||
            applied_count != apic_context->range_count) {
            serial_write("VGK: nie udalo sie zastosowac kompletnego planu APIC MMIO; odrzucam nieaktywne tablice, kod = ");
            serial_write_hex((uint64_t)apic_result);
            serial_write("\r\n");
            return 0;
        }

        for (size_t i = 0U; i < applied_count; ++i) {
            if (applied_ranges[i].physical_base !=
                    apic_context->ranges[i].physical_base ||
                applied_ranges[i].length != apic_context->ranges[i].length ||
                applied_ranges[i].kind != apic_context->ranges[i].kind)
                return 0;
        }

        serial_write("VGK: APIC MMIO przygotowane w nieaktywnych tablicach; zakresy = ");
        serial_write_hex((uint64_t)applied_count);
        serial_write("\r\n");
    }

    return vgk_paging_root_physical(tables) ==
           boot_info->page_table_pool_base;
}

#ifdef VGK_QEMU_PAGE_FAULT_TEST
__attribute__((noreturn))
void vgk_qemu_page_fault_observe(const uint64_t raw_stack[23])
{
    VGK_EXCEPTION_CONTEXT context;
    uint64_t ist4_base = 0U;
    uint64_t ist4_end = 0U;
    const uintptr_t raw_start = (uintptr_t)raw_stack;
    const uint64_t raw_size = 23U * sizeof(uint64_t);
    const int frame_on_ist4 =
        vgk_ist_page_fault_stack_get_bounds(&ist4_base, &ist4_end) ==
            VGK_IST_STACKS_OK &&
        vgk_exception_stack_frame_is_within_bounds(
            (uint64_t)raw_start, raw_size, ist4_base, ist4_end) != 0U;

    /*
     * Never dereference an exception frame until its complete extent has
     * been proven to lie inside the dedicated IST4 stack.
     */
    if (!frame_on_ist4) {
        serial_write("VGK: QEMU PAGE FAULT IST4 RANGE FAIL\r\n");
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }

    if (vgk_exception_context_from_page_fault_stack(raw_stack, &context) == 0U) {
        serial_write("VGK: QEMU PAGE FAULT MAPPER FAIL\r\n");
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }

    serial_write("VGK: PF context vector="); serial_write_hex(context.vector);
    serial_write(" CR2="); serial_write_hex(context.cr2);
    serial_write(" error="); serial_write_hex(context.error_code);
    serial_write(" RIP="); serial_write_hex(context.rip);
    serial_write(" CS="); serial_write_hex(context.cs);
    serial_write(" RFLAGS="); serial_write_hex(context.rflags);
    serial_write(" RSP="); serial_write_hex(context.rsp);
    serial_write(" SS="); serial_write_hex(context.ss);
    serial_write(" IST4=");
    serial_write(frame_on_ist4 ? "PASS" : "FAIL");
    serial_write("\r\n");

    if (frame_on_ist4 &&
        context.vector == 14U &&
        context.cr2 == UINT64_C(0x0000400000000000) &&
        context.error_code == 0U &&
        context.rip != 0U &&
        context.cs != 0U && (context.cs & UINT64_C(3)) == 0U &&
        (context.rflags & UINT64_C(2)) != 0U &&
        context.rsp != 0U &&
        context.ss != 0U && (context.ss & UINT64_C(3)) == 0U) {
        serial_write("VGK: QEMU PAGE FAULT IST4 PASS\r\n");
        serial_write("VGK: QEMU PAGE FAULT CONTEXT PASS\r\n");
    } else {
        serial_write("VGK: QEMU PAGE FAULT CONTEXT FAIL\r\n");
    }

    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}
__attribute__((noreturn))
void vgk_qemu_double_fault_observe(const uint64_t raw_stack[22])
{
    VGK_DOUBLE_FAULT_CONTEXT context;
    uint64_t ist1_base = 0U;
    uint64_t ist1_end = 0U;
    const uintptr_t raw_start = (uintptr_t)raw_stack;
    const uint64_t raw_size = 22U * sizeof(uint64_t);
    const int frame_on_ist1 =
        vgk_ist_double_fault_stack_get_bounds(&ist1_base, &ist1_end) ==
            VGK_IST_STACKS_OK &&
        vgk_exception_stack_frame_is_within_bounds(
            (uint64_t)raw_start, raw_size, ist1_base, ist1_end) != 0U;

    /*
     * Never dereference an exception frame until its complete extent has
     * been proven to lie inside the dedicated IST1 stack.
     */
    if (!frame_on_ist1) {
        serial_write("VGK: QEMU DOUBLE FAULT IST1 RANGE FAIL\r\n");
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }

    if (vgk_double_fault_context_from_stack(raw_stack, &context) == 0U) {
        serial_write("VGK: QEMU DOUBLE FAULT MAPPER FAIL\r\n");
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }

    serial_write("VGK: DF context vector="); serial_write_hex(context.vector);
    serial_write(" error="); serial_write_hex(context.error_code);
    serial_write(" RIP="); serial_write_hex(context.rip);
    serial_write(" CS="); serial_write_hex(context.cs);
    serial_write(" RFLAGS="); serial_write_hex(context.rflags);
    serial_write(" RSP="); serial_write_hex(context.rsp);
    serial_write(" SS="); serial_write_hex(context.ss);
    serial_write(" IST1=");
    serial_write(frame_on_ist1 ? "PASS" : "FAIL");
    serial_write("\r\n");

    if (frame_on_ist1 &&
        context.vector == 8U &&
        context.error_code == 0U &&
        context.rip != 0U &&
        context.cs != 0U && (context.cs & UINT64_C(3)) == 0U &&
        (context.rflags & UINT64_C(2)) != 0U &&
        context.rsp != 0U &&
        context.ss != 0U && (context.ss & UINT64_C(3)) == 0U) {
        serial_write("VGK: QEMU DOUBLE FAULT IST1 PASS\r\n");
        serial_write("VGK: QEMU DOUBLE FAULT CAPTURE PASS\r\n");
    } else {
        serial_write("VGK: QEMU DOUBLE FAULT CAPTURE FAIL\r\n");
    }

    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint64_t base;
} VGK_QEMU_GDTR;

#ifndef VGK_QEMU_DOUBLE_FAULT_TEST
static __attribute__((noreturn)) void vgk_qemu_trigger_page_fault(void)
{
    const VGK_QEMU_GDTR gdtr = {
        (uint16_t)(sizeof(vgk_kernel_gdt) - 1U),
        (uint64_t)(uintptr_t)vgk_kernel_gdt
    };
    const uint16_t tss_selector = VGK_GDT_SELECTOR_TSS;

    if (vgk_kernel_idtr.limit != 4095U ||
        vgk_kernel_idtr.base != (uint64_t)(uintptr_t)vgk_kernel_idt) {
        serial_write("VGK: QEMU full IDT descriptor check FAIL\r\n");
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }

    /* This activation path is compiled only into the dedicated QEMU test kernel. */
    __asm__ volatile ("lgdt %0" : : "m"(gdtr) : "memory");
    __asm__ volatile ("ltr %w0" : : "r"(tss_selector) : "memory");
    __asm__ volatile ("lidt %0" : : "m"(vgk_kernel_idtr) : "memory");

    serial_write("VGK: QEMU full 256-entry IDT descriptor PASS\r\n");
    serial_write("VGK: QEMU test IDT loaded; triggering controlled #PF.\r\n");
    {
        volatile uint64_t value = *(volatile uint64_t *)(uintptr_t)
            UINT64_C(0x0000400000000000);
        (void)value;
    }

    serial_write("VGK: QEMU PAGE FAULT NOT RAISED\r\n");
    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}
#endif /* !VGK_QEMU_DOUBLE_FAULT_TEST */

#ifdef VGK_QEMU_DOUBLE_FAULT_TEST
static __attribute__((noreturn, noinline)) void vgk_qemu_trigger_double_fault(void)
{
    const VGK_QEMU_GDTR gdtr = {
        (uint16_t)(sizeof(vgk_kernel_gdt) - 1U),
        (uint64_t)(uintptr_t)vgk_kernel_gdt
    };
    const uint16_t tss_selector = VGK_GDT_SELECTOR_TSS;

    if (vgk_kernel_idtr.limit != 4095U ||
        vgk_kernel_idtr.base != (uint64_t)(uintptr_t)vgk_kernel_idt ||
        vgk_kernel_idt[8].attributes != 0x8EU ||
        vgk_kernel_idt[8].ist != VGK_IDT_IST_DOUBLE_FAULT ||
        vgk_kernel_idt[14].attributes != 0x0EU ||
        vgk_kernel_idt[14].ist != VGK_IDT_IST_PAGE_FAULT) {
        serial_write("VGK: QEMU DOUBLE FAULT PRECONDITION FAIL\r\n");
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }

    __asm__ volatile ("lgdt %0" : : "m"(gdtr) : "memory");
    __asm__ volatile ("ltr %w0" : : "r"(tss_selector) : "memory");
    __asm__ volatile ("lidt %0" : : "m"(vgk_kernel_idtr) : "memory");

    serial_write("VGK: QEMU full 256-entry IDT descriptor PASS\r\n");
    serial_write("VGK: QEMU test IDT loaded; #PF gate absent; triggering #DF.\r\n");
    {
        volatile uint64_t value = *(volatile uint64_t *)(uintptr_t)
            UINT64_C(0x0000400000000000);
        (void)value;
    }

    serial_write("VGK: QEMU DOUBLE FAULT NOT RAISED\r\n");
    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}
#endif
#endif

__attribute__((noreturn))
void vgk_kernel_main(const VGK_BOOT_INFO *boot_info)
{
    VGK_CPU_FEATURES cpu_features;
    VGK_APIC_BOOT_CONTEXT apic_context;
    int cpu_features_valid;
    int four_level_paging_compatible;

    apic_context.rsdp_length = 0U;
    apic_context.range_count = 0U;
    apic_context.plan_valid = 0U;

    serial_init();
    serial_write("\r\nVGK: uruchomiono wlasne jadro.\r\n");

    if (!vgk_boot_info_is_valid(boot_info)) {
        serial_write("VGK: BLAD protokolu startowego. Zatrzymanie.\r\n");
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }

    serial_write("VGK: protokol startowy poprawny.\r\n");
    four_level_paging_compatible = report_firmware_paging_state();

    {
        uint64_t ist_tops[7];
        if (vgk_ist_stacks_get_tops(ist_tops) != VGK_IST_STACKS_OK) {
            serial_write("VGK: BLAD ukladu statycznych stosow IST.\r\n");
            for (;;) {
                __asm__ volatile ("cli; hlt");
            }
        }
        serial_write("VGK: trzy odrebne stosy IST w BSS zweryfikowane; pozostaja nieaktywne.\r\n");
        if (vgk_tss64_init(&vgk_kernel_tss, 0U, ist_tops) != VGK_GDT_OK ||
            vgk_gdt_build(vgk_kernel_gdt, &vgk_kernel_tss) != VGK_GDT_OK) {
            serial_write("VGK: BLAD przygotowania TSS/GDT; pozostaja nieaktywne.\r\n");
            for (;;) {
                __asm__ volatile ("cli; hlt");
            }
        }
        serial_write("VGK: TSS wypelniony adresami IST, deskryptor GDT zbudowany; LGDT/LTR nie wykonano.\r\n");
        if (vgk_idt_build_table_with_ist(
                vgk_kernel_idt, vgk_vector_stub_table,
                VGK_GDT_SELECTOR_CODE) != VGK_INTERRUPT_OK) {
            serial_write("VGK: BLAD przygotowania IDT; LIDT nie wykonano.\r\n");
            for (;;) {
                __asm__ volatile ("cli; hlt");
            }
        }
        serial_write("VGK: przygotowano pelna IDT 256 wektorow; 32 wyjatki i 224 stuby awaryjne; LIDT nie wykonano.\r\n");
#ifdef VGK_QEMU_PAGE_FAULT_TEST
        /*
         * Only the isolated QEMU image routes #DF to its dedicated capture
         * stub. Production/native IDT construction remains unchanged.
         */
        if (vgk_idt_gate_build(
                &vgk_kernel_idt[8],
                (uint64_t)(uintptr_t)vgk_double_fault_test_stub,
                VGK_GDT_SELECTOR_CODE,
                VGK_IDT_IST_DOUBLE_FAULT,
                0U, VGK_IDT_GATE_INTERRUPT, 1U) != VGK_INTERRUPT_OK ||
            vgk_kernel_idt[8].ist != VGK_IDT_IST_DOUBLE_FAULT ||
            vgk_kernel_idt[8].attributes != 0x8EU ||
            vgk_kernel_idt[8].reserved != 0U) {
            serial_write("VGK: BLAD przygotowania testowej bramy #DF.\r\n");
            for (;;) {
                __asm__ volatile ("cli; hlt");
            }
        }
#ifdef VGK_QEMU_DOUBLE_FAULT_TEST
        /* A not-present #PF gate makes delivery of the first #PF fault. */
        if (vgk_kernel_idt[14].attributes != 0x8EU ||
            vgk_kernel_idt[14].ist != VGK_IDT_IST_PAGE_FAULT ||
            vgk_kernel_idt[14].reserved != 0U) {
            serial_write("VGK: QEMU DOUBLE FAULT #PF GATE CHECK FAIL\r\n");
            for (;;) {
                __asm__ volatile ("cli; hlt");
            }
        }
        vgk_kernel_idt[14].attributes &= 0x7FU;
        if (vgk_kernel_idt[14].attributes != 0x0EU) {
            serial_write("VGK: QEMU DOUBLE FAULT #PF GATE DISABLE FAIL\r\n");
            for (;;) {
                __asm__ volatile ("cli; hlt");
            }
        }
        serial_write("VGK: QEMU #PF gate intentionally not present; #DF gate remains present on IST1.\r\n");
#else
        serial_write("VGK: QEMU brama #DF wskazuje osobny stub na IST1; #DF nie wywolano.\r\n");
#endif
#endif
        if (vgk_idtr_build(&vgk_kernel_idtr, vgk_kernel_idt,
                           VGK_IDT_VECTOR_COUNT) != VGK_IDTR_OK) {
            serial_write("VGK: BLAD przygotowania IDTR; LIDT nie wykonano.\r\n");
            for (;;) {
                __asm__ volatile ("cli; hlt");
            }
        }
        serial_write("VGK: IDTR pelnej tablicy przygotowany (limit=4095); LIDT nie wykonano.\r\n");
        serial_write("VGK: IST1/#DF top = ");
        serial_write_hex(ist_tops[0]);
        serial_write("; IST2/NMI top = ");
        serial_write_hex(ist_tops[1]);
        serial_write("; IST3/#MC top = ");
        serial_write_hex(ist_tops[2]);
        serial_write("\r\n");
    }

    if ((boot_info->flags & VGK_BOOT_FLAG_PCI) != 0) {
        serial_write("VGK: otrzymano inwentarz urzadzen PCI z UEFI.\r\n");
        if ((boot_info->flags & VGK_BOOT_FLAG_PCI_TRUNCATED) != 0)
            serial_write("VGK: lista PCI zostala ograniczona do maksymalnej liczby wpisow.\r\n");
    } else {
        serial_write("VGK: firmware nie udostepnilo kompletnego inwentarza PCI.\r\n");
    }
    if ((boot_info->flags & VGK_BOOT_FLAG_PCI_INCOMPLETE) != 0)
        serial_write("VGK: UWAGA: enumeracja PCI byla niekompletna; czesciowa lista zostala celowo odrzucona.\r\n");

    if ((boot_info->flags & VGK_BOOT_FLAG_FRAMEBUFFER) != 0) {
        serial_write("VGK: przekazano zweryfikowany framebuffer GOP.\r\n");
    } else {
        serial_write("VGK: brak obslugiwanej ramki GOP; pozostaje tryb tekstowo-diagnostyczny.\r\n");
    }

    cpu_features_valid =
        vgk_cpu_detect_features(&cpu_features) == VGK_CPU_OK;
    if (cpu_features_valid &&
        !prepare_apic_boot_context(
            boot_info, &cpu_features, &apic_context)) {
        serial_write("VGK: nie mozna zweryfikowac ACPI RSDP; zatrzymanie przed budowa tablic stron.\r\n");
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }
    {
        if (cpu_features_valid) {
            serial_write("VGK: procesor obsluguje NX; wykryto szerokosc adresu fizycznego.\r\n");
            if (cpu_features.sse2_supported != 0U)
                serial_write("VGK: wykryto SSE2.\r\n");
            if (cpu_features.avx_hardware_supported != 0U &&
                cpu_features.avx_state_supported == 0U)
                serial_write("VGK: AVX jest w procesorze, ale stan systemowy go nie udostepnia.\r\n");
            if (cpu_features.avx2_usable != 0U)
                serial_write("VGK: AVX2 jest dostepne; jadro nadal uzywa bezpiecznego zestawu podstawowego.\r\n");
        } else {
            serial_write("VGK: brak potwierdzonej obslugi NX lub szerokosci adresu; ochrona stron nie zostanie wlaczona.\r\n");
        }
    }

    {
        VGK_MEMORY_STATS memory_stats;
        uint64_t test_page = 0;

        if (vgk_memory_init(boot_info) != VGK_MEMORY_OK ||
            vgk_memory_get_stats(&memory_stats) != VGK_MEMORY_OK ||
            memory_stats.total_pages == 0 ||
            vgk_memory_alloc_pages(1U, 1U, &test_page) != VGK_MEMORY_OK ||
            (test_page >= boot_info->page_table_pool_base &&
             test_page < boot_info->page_table_pool_base +
                         boot_info->page_table_pool_pages *
                             VGK_BOOT_PAGE_SIZE) ||
            vgk_memory_free_pages(test_page, 1U) != VGK_MEMORY_OK) {
            serial_write("VGK: BLAD inicjalizacji menedzera pamieci.\r\n");
            for (;;) {
                __asm__ volatile ("cli; hlt");
            }
        }
    }

    if (!page_table_pool_is_zeroed(boot_info)) {
        serial_write("VGK: BLAD dostepu do puli tablic stron lub pula nie jest wyzerowana.\r\n");
        for (;;) {
            __asm__ volatile ("cli; hlt");
        }
    }
    serial_write("VGK: pula tablic stron liczba stron = ");
    serial_write_hex(boot_info->page_table_pool_pages);
    serial_write("\r\n");
    serial_write("VGK: pula tablic stron jest dostepna, wyzerowana i zarezerwowana.\r\n");
    if (cpu_features_valid && four_level_paging_compatible) {
        VGK_PAGE_TABLES inactive_tables;
        if (!build_inactive_page_tables(
                boot_info, &cpu_features, &apic_context,
                &inactive_tables)) {
            serial_write("VGK: BLAD budowania nieaktywnych mapowan stron.\r\n");
            for (;;) {
                __asm__ volatile ("cli; hlt");
            }
        }
        serial_write("VGK: nieaktywne mapowania jadra, stosu, danych startowych i puli sa gotowe.\r\n");
        /* Deliberately do not load CR3 or change CPU protection registers. */
    } else if (!four_level_paging_compatible) {
        serial_write("VGK: pomijam budowanie mapowan stron; stan firmware jest niezgodny z czteropoziomowym budowniczym.\r\n");
    } else {
        serial_write("VGK: pomijam budowanie mapowan ochronnych; brak potwierdzonego NX.\r\n");
    }
    serial_write("VGK: menedzer pamieci uruchomiony.\r\n");
    serial_write("VGK: etap diagnostyczny; sterowniki i uslugi nie sa jeszcze gotowe.\r\n");

#ifdef VGK_QEMU_PAGING_STATE_TEST
    {
        VGK_PAGING_STATE first, second;
        int identical;
        if (vgk_paging_state_capture(&first) != VGK_PAGING_STATE_OK ||
            vgk_paging_state_capture(&second) != VGK_PAGING_STATE_OK) {
            serial_write("VGK: QEMU PAGING STATE CAPTURE FAIL\r\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }
        identical =
            first.cr0 == second.cr0 && first.cr3 == second.cr3 &&
            first.cr4 == second.cr4 && first.efer == second.efer &&
            first.physical_address_bits == second.physical_address_bits &&
            first.root_physical == second.root_physical &&
            first.paging_active == second.paging_active &&
            first.pcid_enabled == second.pcid_enabled &&
            first.current_pcid == second.current_pcid &&
            first.nx_enabled == second.nx_enabled &&
            first.smep_enabled == second.smep_enabled &&
            first.smap_enabled == second.smap_enabled &&
            first.five_level_paging_active == second.five_level_paging_active;
        serial_write("VGK: QEMU paging CR0="); serial_write_hex(first.cr0);
        serial_write(" CR3="); serial_write_hex(first.cr3);
        serial_write(" CR4="); serial_write_hex(first.cr4);
        serial_write(" EFER="); serial_write_hex(first.efer);
        serial_write(" root="); serial_write_hex(first.root_physical);
        serial_write(" levels=");
        serial_write(first.five_level_paging_active ? "5" : "4");
        serial_write(" PCID=");
        serial_write(first.pcid_enabled ? "ON" : "OFF");
        serial_write(" NXE=");
        serial_write(first.nx_enabled ? "ON" : "OFF");
        serial_write("\r\n");
        if (!identical || first.paging_active == 0U) {
            serial_write("VGK: QEMU PAGING STATE STABILITY FAIL\r\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }
        serial_write("VGK: QEMU PAGING STATE CAPTURE PASS\r\n");
        serial_write("VGK: QEMU PAGING STATE READ-ONLY STABILITY PASS\r\n");
        for (;;) __asm__ volatile ("cli; hlt");
    }
#endif

#ifdef VGK_QEMU_PCI_SCAN_TEST
    {
        VGK_PCI_CONFIG_IO pci_io;
        VGK_PCI_DEVICE devices[256];
        size_t device_count = 0U;
        VGK_PCI_SCAN_RESULT scan_result;

        serial_write("VGK: QEMU PCI Mechanism 1 scan started on bus 0.\r\n");
        if (vgk_pci_config_x86_initialize(&pci_io) != 0) {
            serial_write("VGK: QEMU PCI MECH1 INIT FAIL\r\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }

        scan_result = vgk_pci_scan_bus_mech1(
            &pci_io, 0U, 0U, devices,
            sizeof(devices) / sizeof(devices[0]), &device_count);
        if (scan_result != VGK_PCI_SCAN_OK || device_count == 0U) {
            serial_write("VGK: QEMU PCI MECH1 SCAN FAIL result=");
            serial_write_hex((uint64_t)(int64_t)scan_result);
            serial_write(" count=");
            serial_write_hex((uint64_t)device_count);
            serial_write("\r\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }

        serial_write("VGK: QEMU PCI bus 0 functions found=");
        serial_write_hex((uint64_t)device_count);
        serial_write("\r\n");
        for (size_t i = 0U; i < device_count && i < 16U; ++i) {
            serial_write("VGK: PCI BDF=");
            serial_write_hex(devices[i].bus);
            serial_write(":");
            serial_write_hex(devices[i].device);
            serial_write(".");
            serial_write_hex(devices[i].function);
            serial_write(" VID=");
            serial_write_hex(devices[i].vendor_id);
            serial_write(" DID=");
            serial_write_hex(devices[i].device_id);
            serial_write(" CLASS=");
            serial_write_hex(devices[i].class_code);
            serial_write(":");
            serial_write_hex(devices[i].subclass);
            serial_write("\r\n");
        }
        serial_write("VGK: QEMU PCI MECH1 SCAN PASS\r\n");
        for (;;) __asm__ volatile ("cli; hlt");
    }
#endif

#ifdef VGK_QEMU_PCI_BRIDGE_SCAN_TEST
    {
        VGK_PCI_CONFIG_IO pci_io;
        VGK_PCI_DEVICE devices[256];
        size_t device_count = 0U;
        size_t downstream_count = 0U;
        VGK_PCI_SCAN_RESULT scan_result;
        int bridge_found = 0;

        serial_write("VGK: QEMU PCI bridge topology scan started.\\r\\n");
        if (vgk_pci_config_x86_initialize(&pci_io) != 0) {
            serial_write("VGK: QEMU PCI BRIDGE INIT FAIL\\r\\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }

        scan_result = vgk_pci_scan_topology_mech1(
            &pci_io, 0U, 0U, 255U, devices,
            sizeof(devices) / sizeof(devices[0]), &device_count);
        if (scan_result != VGK_PCI_SCAN_OK || device_count == 0U) {
            serial_write("VGK: QEMU PCI BRIDGE SCAN FAIL result=");
            serial_write_hex((uint64_t)(int64_t)scan_result);
            serial_write(" count=");
            serial_write_hex((uint64_t)device_count);
            serial_write("\\r\\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }

        for (size_t i = 0U; i < device_count; ++i) {
            if (devices[i].class_code == 0x06U && devices[i].subclass == 0x04U)
                bridge_found = 1;
            if (devices[i].bus != 0U)
                ++downstream_count;
        }
        if (!bridge_found || downstream_count == 0U) {
            serial_write("VGK: QEMU PCI BRIDGE ASSERTION FAIL bridge=");
            serial_write_hex((uint64_t)bridge_found);
            serial_write(" downstream=");
            serial_write_hex((uint64_t)downstream_count);
            serial_write("\\r\\n");
            for (;;) __asm__ volatile ("cli; hlt");
        }

        serial_write("VGK: QEMU PCI BRIDGE FOUND; downstream functions=");
        serial_write_hex((uint64_t)downstream_count);
        serial_write("\\r\\n");
        serial_write("VGK: QEMU PCI BRIDGE TOPOLOGY PASS\\r\\n");
        for (;;) __asm__ volatile ("cli; hlt");
    }
#endif

#ifdef VGK_QEMU_DOUBLE_FAULT_TEST
    vgk_qemu_trigger_double_fault();
#elif defined(VGK_QEMU_PAGE_FAULT_TEST)
    vgk_qemu_trigger_page_fault();
#endif

    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}
