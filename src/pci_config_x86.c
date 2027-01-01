#include "vgk_pci_config.h"

/*
 * Native PCI Mechanism 1 transport.
 *
 * These callbacks execute privileged x86 port-I/O instructions and are
 * valid only in the VGK kernel at an I/O-capable privilege level. They are
 * not called by initialization and are not used by host-side unit tests.
 */

static int x86_write_port32(void *context, uint16_t port, uint32_t value)
{
    (void)context;
    if (port != UINT16_C(0x0CF8))
        return -1;

    __asm__ volatile (
        "outl %0, %w1"
        :
        : "a"(value), "Nd"(port)
        : "memory");
    return 0;
}

static int x86_read_port32(void *context, uint16_t port, uint32_t *value)
{
    uint32_t result;
    (void)context;

    if (port != UINT16_C(0x0CFC) || value == 0)
        return -1;

    __asm__ volatile (
        "inl %w1, %0"
        : "=a"(result)
        : "Nd"(port)
        : "memory");
    *value = result;
    return 0;
}

static uintptr_t x86_enter_critical(void *context)
{
    uintptr_t flags;
    (void)context;

    __asm__ volatile (
        "pushfq\n\t"
        "popq %0\n\t"
        "cli"
        : "=r"(flags)
        :
        : "memory");
    return flags;
}

static void x86_leave_critical(void *context, uintptr_t flags)
{
    (void)context;

    /* Restore IF only when it was enabled on entry; otherwise keep CLI. */
    if ((flags & (uintptr_t)(1U << 9)) != 0U)
        __asm__ volatile ("sti" : : : "memory");
}

int vgk_pci_config_x86_initialize(VGK_PCI_CONFIG_IO *io)
{
    if (io == 0)
        return -1;

    io->context = 0;
    io->write_port32 = x86_write_port32;
    io->read_port32 = x86_read_port32;
    io->enter_critical = x86_enter_critical;
    io->leave_critical = x86_leave_critical;
    return 0;
}
