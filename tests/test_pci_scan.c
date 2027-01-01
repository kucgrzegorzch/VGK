#include <stdio.h>
#include <string.h>

#include "vgk_pci_scan.h"

#define CHECK(x, m) do { if (!(x)) { puts("FAIL: " m); ++failures; } } while (0)

static unsigned failures;

typedef struct {
    uint32_t selector;
    unsigned selector_writes;
    unsigned data_reads;
    unsigned config_data_writes;
    int critical;
    int fail_bus;
    int fail_device;
    int fail_function;
    int fail_offset;
} MOCK;

static int mock_write(void *context, uint16_t port, uint32_t value)
{
    MOCK *m = (MOCK *)context;
    if (port == UINT16_C(0x0CFC)) {
        ++m->config_data_writes;
        return -1;
    }
    if (port != UINT16_C(0x0CF8) || !m->critical)
        return -1;
    m->selector = value;
    ++m->selector_writes;
    return 0;
}

static int mock_read(void *context, uint16_t port, uint32_t *value)
{
    MOCK *m = (MOCK *)context;
    uint8_t bus, device, function;
    uint16_t offset;
    if (port != UINT16_C(0x0CFC) || !m->critical || value == 0)
        return -1;

    bus = (uint8_t)(m->selector >> 16);
    device = (uint8_t)((m->selector >> 11) & 31U);
    function = (uint8_t)((m->selector >> 8) & 7U);
    offset = (uint16_t)(m->selector & 0xFCU);
    ++m->data_reads;

    if (m->fail_bus >= 0 && bus == (uint8_t)m->fail_bus &&
        m->fail_device >= 0 && device == (uint8_t)m->fail_device &&
        m->fail_function >= 0 && function == (uint8_t)m->fail_function &&
        m->fail_offset >= 0 && offset == (uint16_t)m->fail_offset)
        return -1;

    if (device == 2U && function == 0U) {
        if (offset == 0U) *value = UINT32_C(0x100E8086);
        else if (offset == 8U) *value = UINT32_C(0x06040001);
        else if (offset == 12U) *value = UINT32_C(0x00810000);
        else return -1;
        return 0;
    }
    if (device == 2U && function == 1U) {
        if (offset == 0U) *value = UINT32_C(0x200E8086);
        else if (offset == 8U) *value = UINT32_C(0x02000002);
        else if (offset == 12U) *value = UINT32_C(0x00000000);
        else return -1;
        return 0;
    }
    if (device == 2U && function == 3U) {
        if (offset == 0U) *value = UINT32_C(0x300E8086);
        else if (offset == 8U) *value = UINT32_C(0x03000003);
        else if (offset == 12U) *value = UINT32_C(0x00000000);
        else return -1;
        return 0;
    }
    if (device == 7U && function == 0U) {
        if (offset == 0U) *value = UINT32_C(0x56781234);
        else if (offset == 8U) *value = UINT32_C(0x01080004);
        else if (offset == 12U) *value = UINT32_C(0x00000000);
        else return -1;
        return 0;
    }

    if (offset == 0U) {
        *value = UINT32_C(0xFFFFFFFF);
        return 0;
    }
    return -1;
}

static int mock_begin(void *context, uintptr_t *state)
{
    MOCK *m = (MOCK *)context;
    if (state == 0 || m->critical)
        return -1;
    *state = (uintptr_t)0x55U;
    m->critical = 1;
    return 0;
}

static void mock_end(void *context, uintptr_t state)
{
    MOCK *m = (MOCK *)context;
    if (state != (uintptr_t)0x55U)
        ++failures;
    m->critical = 0;
}

static void setup(VGK_PCI_CONFIG_IO *io, MOCK *mock)
{
    memset(mock, 0, sizeof(*mock));
    mock->fail_bus = -1;
    mock->fail_device = -1;
    mock->fail_function = -1;
    mock->fail_offset = -1;
    io->context = mock;
    io->write_port32 = mock_write;
    io->read_port32 = mock_read;
    io->begin_transaction = mock_begin;
    io->end_transaction = mock_end;
}

int main(void)
{
    VGK_PCI_CONFIG_IO io;
    MOCK mock;
    VGK_PCI_DEVICE records[8];
    size_t count = 0U;
    VGK_PCI_SCAN_RESULT result;

    setup(&io, &mock);
    result = vgk_pci_scan_bus_mech1(&io, 0U, 5U, records, 8U, &count);
    CHECK(result == VGK_PCI_SCAN_OK, "complete bus scan failed");
    CHECK(count == 4U, "multifunction/single-function inventory count incorrect");
    CHECK(records[0].device == 2U && records[0].function == 0U,
          "function zero location incorrect");
    CHECK(records[0].header_type == 0x81U,
          "multifunction header flag not preserved");
    CHECK(records[1].device == 2U && records[1].function == 1U,
          "function one was not discovered");
    CHECK(records[2].device == 2U && records[2].function == 3U,
          "function three was not discovered");
    CHECK(records[3].device == 7U && records[3].function == 0U,
          "single-function device was not discovered");
    CHECK(!mock.critical, "transaction remained open after scan");
    CHECK(mock.selector_writes == mock.data_reads,
          "selector/data operation counts differ");
    CHECK(mock.config_data_writes == 0U,
          "scanner attempted configuration data writes");

    setup(&io, &mock);
    result = vgk_pci_scan_bus_mech1(&io, 1U, 5U, records, 8U, &count);
    CHECK(result == VGK_PCI_SCAN_UNSUPPORTED_SEGMENT && count == 0U,
          "unsupported segment was not rejected");

    setup(&io, &mock);
    result = vgk_pci_scan_bus_mech1(&io, 0U, 5U, records, 2U, &count);
    CHECK(result == VGK_PCI_SCAN_CAPACITY && count == 2U,
          "small inventory capacity was not reported");

    setup(&io, &mock);
    mock.fail_bus = 5;
    mock.fail_device = 2;
    mock.fail_function = 1;
    mock.fail_offset = 8;
    result = vgk_pci_scan_bus_mech1(&io, 0U, 5U, records, 8U, &count);
    CHECK(result == VGK_PCI_SCAN_INCOMPLETE,
          "configuration read failure was not reported as incomplete");
    CHECK(count == 3U, "valid records were not retained around read failure");

    setup(&io, &mock);
    result = vgk_pci_scan_bus_mech1(&io, 0U, 5U, 0, 1U, &count);
    CHECK(result == VGK_PCI_SCAN_INVALID_ARGUMENT,
          "null output with nonzero capacity was accepted");

    count = 99U;
    result = vgk_pci_scan_bus_mech1(0, 0U, 5U, records, 8U, &count);
    CHECK(result == VGK_PCI_SCAN_INVALID_ARGUMENT && count == 0U,
          "invalid transport did not reset the output count");

    if (failures != 0U)
        return 1;
    puts("OK: bounded PCI bus scan, multifunction discovery and read-only inventory");
    return 0;
}
