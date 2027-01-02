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

        /*
         * Collect all locally valid sibling ranges first. Pairwise conflict
         * detection must be order-independent: do not let the first bridge
         * silently win when later bridges claim overlapping bus numbers.
         */
        BUS_RANGE siblings[VGK_PCI_BUS_COUNT];
        uint8_t sibling_conflict[VGK_PCI_BUS_COUNT] = {0};
        size_t sibling_count = 0U;

        for (size_t i = first; i < found; ++i) {
            const VGK_PCI_DEVICE *device = &out[i];
            uint32_t numbers = 0U;
            uint8_t primary, secondary, subordinate;
            int revisits = 0;

            if (device->class_code != VGK_PCI_BRIDGE_CLASS ||
                device->subclass != VGK_PCI_BRIDGE_SUBCLASS)
                continue;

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

            if (sibling_count >= VGK_PCI_BUS_COUNT) {
                incomplete = 1;
                continue;
            }
            siblings[sibling_count++] = (BUS_RANGE){secondary, subordinate};
        }

        /* Mark both sides of every overlap, including transitive conflicts. */
        for (size_t i = 0U; i < sibling_count; ++i) {
            for (size_t j = i + 1U; j < sibling_count; ++j) {
                if (!(siblings[i].upper < siblings[j].lower ||
                      siblings[i].lower > siblings[j].upper)) {
                    sibling_conflict[i] = 1U;
                    sibling_conflict[j] = 1U;
                }
            }
        }

        for (size_t i = 0U; i < sibling_count; ++i) {
            if (sibling_conflict[i]) {
                incomplete = 1;
                continue;
            }
            if (tail >= VGK_PCI_BUS_COUNT || task.depth >= 255U) {
                incomplete = 1;
                continue;
            }

            visited[siblings[i].lower] = 1U;
            queue[tail++] = (BUS_TASK){
                siblings[i].lower, siblings[i].lower,
                siblings[i].upper, (uint8_t)(task.depth + 1U)
            };
        }
    }

    *count = found;
    return incomplete ? VGK_PCI_SCAN_INCOMPLETE : VGK_PCI_SCAN_OK;
}
