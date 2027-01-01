#ifndef VGK_PCI_CONFIG_H
#define VGK_PCI_CONFIG_H

#include <stdint.h>

/*
 * Read-only PCI Configuration Mechanism 1.
 *
 * The transport callbacks are deliberately injected: unit tests can verify
 * every port operation without executing privileged I/O instructions.
 * The mechanism supports only PCI segment 0 and the conventional 256-byte
 * configuration space. Extended configuration space requires ECAM and is
 * intentionally outside this interface.
 */
typedef enum {
    VGK_PCI_CONFIG_OK = 0,
    VGK_PCI_CONFIG_INVALID_ARGUMENT = -1,
    VGK_PCI_CONFIG_UNSUPPORTED_SEGMENT = -2,
    VGK_PCI_CONFIG_IO_ERROR = -3,
    VGK_PCI_CONFIG_NOT_QUIESCENT = -4
} VGK_PCI_CONFIG_RESULT;

typedef struct {
    void *context;
    int (*write_port32)(void *context, uint16_t port, uint32_t value);
    int (*read_port32)(void *context, uint16_t port, uint32_t *value);
    int (*begin_transaction)(void *context, uintptr_t *state);
    void (*end_transaction)(void *context, uintptr_t state);
} VGK_PCI_CONFIG_IO;

/*
 * Read one aligned 32-bit configuration register.
 *
 * This operation writes only the address selector at CF8 and reads data
 * from CFC. It never writes to PCI configuration data. The caller must
 * provide callbacks that serialize the CF8/CFC pair. The native backend
 * requires local interrupts to be disabled already and fails closed otherwise.
 * It is BSP-only until SMP locking exists.
 */
VGK_PCI_CONFIG_RESULT vgk_pci_config_mech1_read32(
    const VGK_PCI_CONFIG_IO *io,
    uint16_t segment,
    uint8_t bus,
    uint8_t device,
    uint8_t function,
    uint16_t offset,
    uint32_t *value);

/* Install the x86-64 ring-0 port-I/O backend. Does not perform any I/O. */
int vgk_pci_config_x86_initialize(VGK_PCI_CONFIG_IO *io);

#endif
