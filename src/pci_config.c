#include "vgk_pci_config.h"

#define VGK_PCI_CONFIG_ADDRESS_PORT UINT16_C(0x0CF8)
#define VGK_PCI_CONFIG_DATA_PORT UINT16_C(0x0CFC)
#define VGK_PCI_CONFIG_ENABLE UINT32_C(0x80000000)
#define VGK_PCI_CONFIG_MAX_OFFSET UINT16_C(0x00FC)

VGK_PCI_CONFIG_RESULT vgk_pci_config_mech1_read32(
    const VGK_PCI_CONFIG_IO *io,
    uint16_t segment,
    uint8_t bus,
    uint8_t device,
    uint8_t function,
    uint16_t offset,
    uint32_t *value)
{
    uint32_t address;
    uint32_t data = 0;
    uintptr_t critical_state;
    int status;

    if (value == 0)
        return VGK_PCI_CONFIG_INVALID_ARGUMENT;
    *value = 0;

    if (io == 0 || io->write_port32 == 0 || io->read_port32 == 0 ||
        io->begin_transaction == 0 || io->end_transaction == 0 ||
        device > 31U || function > 7U ||
        offset > VGK_PCI_CONFIG_MAX_OFFSET || (offset & 3U) != 0U)
        return VGK_PCI_CONFIG_INVALID_ARGUMENT;

    if (segment != 0U)
        return VGK_PCI_CONFIG_UNSUPPORTED_SEGMENT;

    address = VGK_PCI_CONFIG_ENABLE |
        ((uint32_t)bus << 16) |
        ((uint32_t)device << 11) |
        ((uint32_t)function << 8) |
        (uint32_t)offset;

    /*
     * CF8 selects the target and CFC reads its data. Keep the pair inside
     * one caller-provided transaction guard so another local execution path
     * cannot replace the selector between the two port operations.
     */
    if (io->begin_transaction(io->context, &critical_state) != 0)
        return VGK_PCI_CONFIG_NOT_QUIESCENT;
    status = io->write_port32(
        io->context, VGK_PCI_CONFIG_ADDRESS_PORT, address);
    if (status == 0)
        status = io->read_port32(
            io->context, VGK_PCI_CONFIG_DATA_PORT, &data);
    io->end_transaction(io->context, critical_state);

    if (status != 0)
        return VGK_PCI_CONFIG_IO_ERROR;

    *value = data;
    return VGK_PCI_CONFIG_OK;
}
