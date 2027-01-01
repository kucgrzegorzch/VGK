#include "vgk_pci_scan.h"

#define VGK_PCI_VENDOR_DEVICE_OFFSET UINT16_C(0x00)
#define VGK_PCI_CLASS_REVISION_OFFSET UINT16_C(0x08)
#define VGK_PCI_HEADER_TYPE_OFFSET UINT16_C(0x0C)
#define VGK_PCI_VENDOR_ABSENT UINT16_C(0xFFFF)
#define VGK_PCI_MULTIFUNCTION UINT8_C(0x80)

static int read_function(
    const VGK_PCI_CONFIG_IO *io,
    uint16_t segment,
    uint8_t bus,
    uint8_t device,
    uint8_t function,
    uint32_t *identity,
    VGK_PCI_DEVICE *record)
{
    uint32_t class_revision;
    uint32_t header;
    VGK_PCI_DEVICE d;

    if (vgk_pci_config_mech1_read32(
            io, segment, bus, device, function,
            VGK_PCI_VENDOR_DEVICE_OFFSET, identity) != VGK_PCI_CONFIG_OK)
        return -1;

    if ((uint16_t)*identity == VGK_PCI_VENDOR_ABSENT)
        return 1;

    if (vgk_pci_config_mech1_read32(
            io, segment, bus, device, function,
            VGK_PCI_CLASS_REVISION_OFFSET, &class_revision) != VGK_PCI_CONFIG_OK ||
        vgk_pci_config_mech1_read32(
            io, segment, bus, device, function,
            VGK_PCI_HEADER_TYPE_OFFSET, &header) != VGK_PCI_CONFIG_OK)
        return -1;

    d.segment = segment;
    d.bus = bus;
    d.device = device;
    d.function = function;
    d.vendor_id = (uint16_t)*identity;
    d.device_id = (uint16_t)(*identity >> 16);
    d.revision = (uint8_t)class_revision;
    d.programming_interface = (uint8_t)(class_revision >> 8);
    d.subclass = (uint8_t)(class_revision >> 16);
    d.class_code = (uint8_t)(class_revision >> 24);
    d.header_type = (uint8_t)(header >> 16);

    if (!vgk_pci_device_is_valid(&d))
        return -1;

    *record = d;
    return 0;
}

VGK_PCI_SCAN_RESULT vgk_pci_scan_bus_mech1(
    const VGK_PCI_CONFIG_IO *io,
    uint16_t segment,
    uint8_t bus,
    VGK_PCI_DEVICE *out,
    size_t capacity,
    size_t *count)
{
    size_t found = 0U;
    int incomplete = 0;

    if (count == 0)
        return VGK_PCI_SCAN_INVALID_ARGUMENT;
    *count = 0U;

    if (io == 0 || io->write_port32 == 0 ||
        io->read_port32 == 0 || io->begin_transaction == 0 ||
        io->end_transaction == 0 || (capacity != 0U && out == 0))
        return VGK_PCI_SCAN_INVALID_ARGUMENT;
    if (segment != 0U)
        return VGK_PCI_SCAN_UNSUPPORTED_SEGMENT;

    for (uint8_t device = 0U; device < 32U; ++device) {
        uint32_t identity = 0U;
        VGK_PCI_DEVICE record;
        int status = read_function(
            io, segment, bus, device, 0U, &identity, &record);

        if (status < 0) {
            incomplete = 1;
            continue;
        }
        if (status > 0)
            continue;

        if (found == capacity) {
            *count = found;
            return VGK_PCI_SCAN_CAPACITY;
        }
        out[found++] = record;

        if ((record.header_type & VGK_PCI_MULTIFUNCTION) == 0U)
            continue;

        for (uint8_t function = 1U; function < 8U; ++function) {
            status = read_function(
                io, segment, bus, device, function, &identity, &record);
            if (status < 0) {
                incomplete = 1;
                continue;
            }
            if (status > 0)
                continue;
            if (found == capacity) {
                *count = found;
                return VGK_PCI_SCAN_CAPACITY;
            }
            out[found++] = record;
        }
    }

    *count = found;
    return incomplete ? VGK_PCI_SCAN_INCOMPLETE : VGK_PCI_SCAN_OK;
}
