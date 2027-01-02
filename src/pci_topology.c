#include "vgk_pci_topology.h"

#define VGK_PCI_BRIDGE_CLASS UINT8_C(0x06)
#define VGK_PCI_BRIDGE_SUBCLASS UINT8_C(0x04)
#define VGK_PCI_BUS_NUMBERS_OFFSET UINT16_C(0x18)
#define VGK_PCI_BUS_COUNT 256U

typedef struct {
    uint8_t bus;
    uint8_t lower;
    uint8_t upper;
    uint8_t depth;
} BUS_TASK;

typedef struct {
    uint8_t lower;
    uint8_t upper;
} BUS_RANGE;

VGK_PCI_SCAN_RESULT vgk_pci_scan_topology_mech1(
    const VGK_PCI_CONFIG_IO *io,
    uint16_t segment,
    uint8_t root_bus,
    uint8_t root_subordinate,
    VGK_PCI_DEVICE *out,
    size_t capacity,
    size_t *count)
{
    BUS_TASK queue[VGK_PCI_BUS_COUNT];
    uint8_t visited[VGK_PCI_BUS_COUNT] = {0};
    size_t head = 0U, tail = 0U, found = 0U;
    int incomplete = 0;

    if (count == 0)
        return VGK_PCI_SCAN_INVALID_ARGUMENT;
    *count = 0U;
    if (io == 0 || io->write_port32 == 0 || io->read_port32 == 0 ||
        io->begin_transaction == 0 || io->end_transaction == 0 ||
        (capacity != 0U && out == 0) || root_subordinate < root_bus)
        return VGK_PCI_SCAN_INVALID_ARGUMENT;
    if (segment != 0U)
        return VGK_PCI_SCAN_UNSUPPORTED_SEGMENT;

    queue[tail++] = (BUS_TASK){root_bus, root_bus, root_subordinate, 0U};
    visited[root_bus] = 1U;

    while (head < tail) {
        BUS_TASK task = queue[head++];
        size_t first = found;
        size_t bus_count = 0U;
        VGK_PCI_SCAN_RESULT scan_result = vgk_pci_scan_bus_mech1(
            io, segment, task.bus,
            capacity == found ? 0 : out + found,
            capacity - found, &bus_count);

        if (scan_result == VGK_PCI_SCAN_CAPACITY) {
            found += bus_count;
            *count = found;
            return VGK_PCI_SCAN_CAPACITY;
        }
        if (scan_result == VGK_PCI_SCAN_INCOMPLETE)
            incomplete = 1;
        else if (scan_result != VGK_PCI_SCAN_OK) {
            *count = found;
            return scan_result;
        }
        found += bus_count;

        /* Validate every bridge on this bus before enqueuing child buses. */
        BUS_RANGE siblings[32U * 8U];
        size_t sibling_count = 0U;
        for (size_t i = first; i < found; ++i) {
            const VGK_PCI_DEVICE *device = &out[i];
            uint32_t numbers = 0U;
            uint8_t primary, secondary, subordinate;
            if (device->class_code != VGK_PCI_BRIDGE_CLASS ||
                device->subclass != VGK_PCI_BRIDGE_SUBCLASS)
                continue;

            /* PCI-to-PCI bridges use Type 1 configuration headers. */
            if ((device->header_type & UINT8_C(0x7F)) != UINT8_C(0x01)) {
                incomplete = 1;
                continue;
            }

            if (vgk_pci_config_mech1_read32(
                    io, segment, task.bus, device->device, device->function,
                    VGK_PCI_BUS_NUMBERS_OFFSET, &numbers) != VGK_PCI_CONFIG_OK) {
                incomplete = 1;
                continue;
            }

            primary = (uint8_t)numbers;
            secondary = (uint8_t)(numbers >> 8);
            subordinate = (uint8_t)(numbers >> 16);
            if (primary != task.bus || secondary == 0U ||
                secondary <= primary || subordinate < secondary ||
                secondary < task.lower || subordinate > task.upper) {
                incomplete = 1;
                continue;
            }

            {
                int overlap = 0;
                for (size_t j = 0U; j < sibling_count; ++j) {
                    if (!(subordinate < siblings[j].lower ||
                          secondary > siblings[j].upper)) {
                        overlap = 1;
                        break;
                    }
                }
                if (overlap) {
                    incomplete = 1;
                    continue;
                }
            }
            if (sibling_count >= sizeof(siblings) / sizeof(siblings[0])) {
                incomplete = 1;
                continue;
            }
            {
                int revisits = 0;
                for (uint16_t bus = secondary; bus <= subordinate; ++bus) {
                    if (visited[bus]) {
                        revisits = 1;
                        break;
                    }
                }
                if (revisits) {
                    incomplete = 1;
                    continue;
                }
            }
            siblings[sibling_count++] = (BUS_RANGE){secondary, subordinate};

            if (tail >= VGK_PCI_BUS_COUNT || task.depth >= 255U) {
                incomplete = 1;
                continue;
            }

            visited[secondary] = 1U;
            queue[tail++] = (BUS_TASK){
                secondary, secondary, subordinate, (uint8_t)(task.depth + 1U)
            };
        }
    }

    *count = found;
    return incomplete ? VGK_PCI_SCAN_INCOMPLETE : VGK_PCI_SCAN_OK;
}
