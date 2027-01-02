#ifndef VGK_PCI_TOPOLOGY_H
#define VGK_PCI_TOPOLOGY_H

#include <stddef.h>
#include <stdint.h>

#include "vgk_pci_scan.h"

/*
 * Read-only breadth-first traversal of conventional PCI-PCI bridges.
 * The root bus and its maximum permitted subordinate bus are explicit.
 * No configuration-space writes, BAR sizing, DMA, MMIO or device activation.
 */
VGK_PCI_SCAN_RESULT vgk_pci_scan_topology_mech1(
    const VGK_PCI_CONFIG_IO *io,
    uint16_t segment,
    uint8_t root_bus,
    uint8_t root_subordinate,
    VGK_PCI_DEVICE *out,
    size_t capacity,
    size_t *count);

#endif
