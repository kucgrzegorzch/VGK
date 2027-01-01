#include "vgk_pci_config.h"

enum {
    VGK_PCI_CONFIG_ADDRESS_PORT = 0x0CF8,
    VGK_PCI_CONFIG_DATA_PORT = 0x0CFC,
    VGK_PCI_CONFIG_ENABLE = 0x80000000U,
    VGK_PCI_CONFIG_MAX_OFFSET = 0x00FC
};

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
        io->enter_critical == 0 || io->leave_critical == 0 ||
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
     * one caller-provided critical section so another local execution path
     * cannot replace the selector between the two port operations.
     */
    critical_state = io->enter_critical(io->context);
    status = io->write_port32(
        io->context, VGK_PCI_CONFIG_ADDRESS_PORT, address);
    if (status == 0)
        status = io->read_port32(
            io->context, VGK_PCI_CONFIG_DATA_PORT, &data);
    io->leave_critical(io->context, critical_state);

    if (status != 0)
        return VGK_PCI_CONFIG_IO_ERROR;

    *value = data;
    return VGK_PCI_CONFIG_OK;
}
