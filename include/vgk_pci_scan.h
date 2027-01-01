#ifndef VGK_PCI_SCAN_H
#define VGK_PCI_SCAN_H

#include <stddef.h>
#include <stdint.h>

#include "vgk_pci.h"
#include "vgk_pci_config.h"

typedef enum {
    VGK_PCI_SCAN_OK = 0,
    VGK_PCI_SCAN_INVALID_ARGUMENT = -1,
    VGK_PCI_SCAN_UNSUPPORTED_SEGMENT = -2,
    VGK_PCI_SCAN_CAPACITY = -3,
    VGK_PCI_SCAN_INCOMPLETE = -4
} VGK_PCI_SCAN_RESULT;

/*
 * Inspect one conventional PCI bus using read-only Configuration Mechanism 1.
 * Function 0 is checked first; functions 1..7 are inspected only when its
 * multifunction bit is set. PCI bridges are recorded but not traversed.
 *
 * INCOMPLETE means at least one configuration read failed; valid records
 * already written to out are retained and count reports their number.
 * CAPACITY means the output array filled before the bus scan completed.
 *
 * This routine performs no device activation, BAR sizing, MMIO, DMA, or
 * configuration writes. The caller must provide a serialized transport.
 */
VGK_PCI_SCAN_RESULT vgk_pci_scan_bus_mech1(
    const VGK_PCI_CONFIG_IO *io,
    uint16_t segment,
    uint8_t bus,
    VGK_PCI_DEVICE *out,
    size_t capacity,
    size_t *count);

#endif
