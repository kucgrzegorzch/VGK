#include <stdio.h>
#include <string.h>

#include "vgk_pci_config.h"

static unsigned failures;
#define CHECK(condition, message) do { \
    if (!(condition)) { puts("FAIL: " message); ++failures; } \
} while (0)

typedef struct {
    uint16_t write_port;
    uint16_t read_port;
    uint32_t written_value;
    uint32_t returned_value;
    unsigned writes;
    unsigned reads;
    unsigned enters;
    unsigned leaves;
    uintptr_t token;
    int fail_write;
    int fail_read;
    int critical;
} FAKE_IO;

static int fake_write(void *context, uint16_t port, uint32_t value)
{
    FAKE_IO *fake = (FAKE_IO *)context;
    if (!fake->critical)
        return -1;
    fake->write_port = port;
    fake->written_value = value;
    ++fake->writes;
    return fake->fail_write ? -1 : 0;
}

static int fake_read(void *context, uint16_t port, uint32_t *value)
{
    FAKE_IO *fake = (FAKE_IO *)context;
    if (!fake->critical || value == 0)
        return -1;
    fake->read_port = port;
    ++fake->reads;
    if (fake->fail_read)
        return -1;
    *value = fake->returned_value;
    return 0;
}

static int fake_begin(void *context, uintptr_t *state)
{
    FAKE_IO *fake = (FAKE_IO *)context;
    if (state == 0)
        return -1;
    ++fake->enters;
    fake->critical = 1;
    *state = fake->token;
    return 0;
}

static int fake_begin_reject(void *context, uintptr_t *state)
{
    FAKE_IO *fake = (FAKE_IO *)context;
    (void)state;
    ++fake->enters;
    return -1;
}

static void fake_leave(void *context, uintptr_t state)
{
    FAKE_IO *fake = (FAKE_IO *)context;
    CHECK(state == fake->token, "critical-section state was not preserved");
    ++fake->leaves;
    fake->critical = 0;
}

static void setup(VGK_PCI_CONFIG_IO *io, FAKE_IO *fake)
{
    memset(fake, 0, sizeof(*fake));
    fake->token = (uintptr_t)0x202U;
    fake->returned_value = UINT32_C(0xA1B2C3D4);
    io->context = fake;
    io->write_port32 = fake_write;
    io->read_port32 = fake_read;
    io->begin_transaction = fake_begin;
    io->end_transaction = fake_leave;
}

int main(void)
{
    VGK_PCI_CONFIG_IO io;
    FAKE_IO fake;
    uint32_t value = UINT32_C(0xFFFFFFFF);
    VGK_PCI_CONFIG_RESULT result;

    setup(&io, &fake);
    result = vgk_pci_config_mech1_read32(
        &io, 0U, 0x5AU, 31U, 7U, 0xFCU, &value);
    CHECK(result == VGK_PCI_CONFIG_OK, "valid mechanism-1 read failed");
    CHECK(value == UINT32_C(0xA1B2C3D4), "read value was not returned");
    CHECK(fake.write_port == UINT16_C(0x0CF8), "wrong configuration address port");
    CHECK(fake.read_port == UINT16_C(0x0CFC), "wrong configuration data port");
    CHECK(fake.written_value == UINT32_C(0x805AFFFC), "BDF/register address encoding failed");
    CHECK(fake.writes == 1U && fake.reads == 1U, "read did not use exactly one selector and one data access");
    CHECK(fake.enters == 1U && fake.leaves == 1U && !fake.critical,
          "critical section was not balanced");

    setup(&io, &fake);
    value = UINT32_C(0xFFFFFFFF);
    result = vgk_pci_config_mech1_read32(&io, 1U, 0U, 0U, 0U, 0U, &value);
    CHECK(result == VGK_PCI_CONFIG_UNSUPPORTED_SEGMENT,
          "nonzero segment was not rejected");
    CHECK(value == 0U && fake.writes == 0U && fake.reads == 0U,
          "unsupported segment caused I/O");

    setup(&io, &fake);
    result = vgk_pci_config_mech1_read32(&io, 0U, 0U, 32U, 0U, 0U, &value);
    CHECK(result == VGK_PCI_CONFIG_INVALID_ARGUMENT, "device 32 was accepted");
    CHECK(fake.enters == 0U, "invalid BDF entered critical section");

    setup(&io, &fake);
    result = vgk_pci_config_mech1_read32(&io, 0U, 0U, 0U, 8U, 0U, &value);
    CHECK(result == VGK_PCI_CONFIG_INVALID_ARGUMENT, "function 8 was accepted");

    setup(&io, &fake);
    result = vgk_pci_config_mech1_read32(&io, 0U, 0U, 0U, 0U, 2U, &value);
    CHECK(result == VGK_PCI_CONFIG_INVALID_ARGUMENT, "unaligned offset was accepted");

    setup(&io, &fake);
    result = vgk_pci_config_mech1_read32(&io, 0U, 0U, 0U, 0U, 0x100U, &value);
    CHECK(result == VGK_PCI_CONFIG_INVALID_ARGUMENT, "extended offset was accepted by mechanism 1");

    setup(&io, &fake);
    fake.fail_write = 1;
    value = UINT32_C(0xFFFFFFFF);
    result = vgk_pci_config_mech1_read32(&io, 0U, 0U, 1U, 0U, 0x10U, &value);
    CHECK(result == VGK_PCI_CONFIG_IO_ERROR, "selector write failure was not reported");
    CHECK(fake.reads == 0U && fake.leaves == 1U && value == 0U,
          "selector failure did not stop safely");

    setup(&io, &fake);
    fake.fail_read = 1;
    value = UINT32_C(0xFFFFFFFF);
    result = vgk_pci_config_mech1_read32(&io, 0U, 0U, 1U, 0U, 0x10U, &value);
    CHECK(result == VGK_PCI_CONFIG_IO_ERROR, "data read failure was not reported");
    CHECK(fake.leaves == 1U && value == 0U, "read failure did not restore critical state");

    setup(&io, &fake);
    io.begin_transaction = fake_begin_reject;
    result = vgk_pci_config_mech1_read32(&io, 0U, 0U, 0U, 0U, 0U, &value);
    CHECK(result == VGK_PCI_CONFIG_NOT_QUIESCENT,
          "non-quiescent CPU state was not rejected");
    CHECK(fake.writes == 0U && fake.reads == 0U && fake.leaves == 0U,
          "rejected transaction performed I/O or called end callback");

    setup(&io, &fake);
    io.begin_transaction = 0;
    result = vgk_pci_config_mech1_read32(&io, 0U, 0U, 0U, 0U, 0U, &value);
    CHECK(result == VGK_PCI_CONFIG_INVALID_ARGUMENT,
          "missing serialization callback was accepted");
    CHECK(fake.writes == 0U, "missing callback still performed I/O");

    result = vgk_pci_config_mech1_read32(0, 0U, 0U, 0U, 0U, 0U, &value);
    CHECK(result == VGK_PCI_CONFIG_INVALID_ARGUMENT, "null transport was accepted");
    result = vgk_pci_config_mech1_read32(&io, 0U, 0U, 0U, 0U, 0U, 0);
    CHECK(result == VGK_PCI_CONFIG_INVALID_ARGUMENT, "null output was accepted");

    if (failures != 0U)
        return 1;
    puts("OK: PCI mechanism-1 read-only addressing, validation and serialization");
    return 0;
}
