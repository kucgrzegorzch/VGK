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

static int x86_begin_transaction(void *context, uintptr_t *flags)
{
    (void)context;
    if (flags == 0)
        return -1;

    __asm__ volatile (
        "pushfq\\n\\t"
        "popq %0"
        : "=r"(*flags)
        :
        : "memory");

    /*
     * Do not enable or disable interrupts here. The ordinary VGK kernel
     * path currently keeps IF clear. Refuse access if a caller violates
     * that precondition; this also keeps STI absent from the kernel image.
     */
    if ((*flags & (uintptr_t)UINT64_C(0x200)) != 0U)
        return -1;
    return 0;
}

static void x86_end_transaction(void *context, uintptr_t flags)
{
    (void)context;
    (void)flags;
    /* IF was required to be clear and remains clear for the whole transaction. */
}

int vgk_pci_config_x86_initialize(VGK_PCI_CONFIG_IO *io)
{
    if (io == 0)
        return -1;

    io->context = 0;
    io->write_port32 = x86_write_port32;
    io->read_port32 = x86_read_port32;
    io->begin_transaction = x86_begin_transaction;
    io->end_transaction = x86_end_transaction;
    return 0;
}
