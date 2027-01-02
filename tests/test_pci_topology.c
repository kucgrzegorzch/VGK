#include <stdio.h>
#include <string.h>
#include "vgk_pci_topology.h"

static unsigned failures;
#define CHECK(x, m) do { if (!(x)) { puts("FAIL: " m); ++failures; } } while (0)

typedef struct {
    uint8_t bus, device, function;
    uint16_t vendor, product;
    uint8_t class_code, subclass, header_type;
    uint32_t bus_numbers;
} MOCK_DEVICE;

typedef struct {
    uint32_t selector;
    int critical;
    unsigned config_writes;
    MOCK_DEVICE devices[300];
    size_t device_count;
    int fail_bus_read;
    uint8_t fail_bus, fail_device;
    int fail_config_read;
    uint8_t fail_read_bus, fail_read_device;
    uint16_t fail_read_offset;
    unsigned begin_calls;
    unsigned fail_begin_call;
    int fail_address_write;
    uint8_t fail_write_bus, fail_write_device;
    uint16_t fail_write_offset;
} MOCK;

static MOCK_DEVICE *find_device(MOCK *m, uint8_t bus, uint8_t device, uint8_t function) {
    for (size_t i = 0; i < m->device_count; ++i)
        if (m->devices[i].bus == bus && m->devices[i].device == device &&
            m->devices[i].function == function) return &m->devices[i];
    return 0;
}
static void add_device(MOCK *m, uint8_t bus, uint8_t dev, uint8_t fn,
                       uint8_t cls, uint8_t sub, uint8_t header, uint32_t buses) {
    MOCK_DEVICE *d = &m->devices[m->device_count++];
    *d = (MOCK_DEVICE){bus, dev, fn, 0x8086U, (uint16_t)(0x1000U + dev),
                       cls, sub, header, buses};
}
static int begin(void *p, uintptr_t *s) {
    MOCK *m = p;
    ++m->begin_calls;
    if (m->critical || !s || m->begin_calls == m->fail_begin_call) return -1;
    m->critical = 1; *s = 0x71U; return 0;
}
static void end(void *p, uintptr_t s) {
    MOCK *m = p; if (s != 0x71U) ++failures; m->critical = 0;
}
static int write_port(void *p, uint16_t port, uint32_t v) {
    MOCK *m = p;
    if (!m->critical) return -1;
    if (port == 0xCFCU) { ++m->config_writes; return 0; }
    if (port != 0xCF8U) return -1;
    if (m->fail_address_write &&
        (uint8_t)(v >> 16) == m->fail_write_bus &&
        (uint8_t)((v >> 11) & 31U) == m->fail_write_device &&
        (uint16_t)(v & 0xFCU) == m->fail_write_offset) return -1;
    m->selector = v; return 0;
}
static int read_port(void *p, uint16_t port, uint32_t *v) {
    MOCK *m = p; uint8_t b, d, f; uint16_t o; MOCK_DEVICE *dev;
    if (!m->critical || port != 0xCFCU || !v) return -1;
    b = (uint8_t)(m->selector >> 16);
    d = (uint8_t)((m->selector >> 11) & 31U);
    f = (uint8_t)((m->selector >> 8) & 7U);
    o = (uint16_t)(m->selector & 0xFCU);
    dev = find_device(m, b, d, f);
    *v = UINT32_MAX;
    if (m->fail_config_read && b == m->fail_read_bus &&
        d == m->fail_read_device && o == m->fail_read_offset) return -1;
    if (!dev) return 0;
    if (o == 0U) *v = ((uint32_t)dev->product << 16) | dev->vendor;
    else if (o == 8U) *v = ((uint32_t)dev->class_code << 24) |
                             ((uint32_t)dev->subclass << 16);
    else if (o == 12U) *v = (uint32_t)dev->header_type << 16;
    else if (o == 0x18U) {
        if (m->fail_bus_read && b == m->fail_bus && d == m->fail_device) return -1;
        *v = dev->bus_numbers;
    } else return -1;
    return 0;
}
static void setup(VGK_PCI_CONFIG_IO *io, MOCK *m) {
    memset(m, 0, sizeof(*m));
    io->context = m; io->write_port32 = write_port; io->read_port32 = read_port;
    io->begin_transaction = begin; io->end_transaction = end;
}
static void add_bridge(MOCK *m, uint8_t bus, uint8_t dev, uint8_t primary,
                       uint8_t secondary, uint8_t subordinate) {
    uint32_t numbers = (uint32_t)primary | ((uint32_t)secondary << 8) |
                       ((uint32_t)subordinate << 16);
    add_device(m, bus, dev, 0U, 0x06U, 0x04U, 0x01U, numbers);
}
static void add_bridge_function(MOCK *m, uint8_t bus, uint8_t dev,
                                  uint8_t fn, uint8_t primary,
                                  uint8_t secondary, uint8_t subordinate,
                                  uint8_t header) {
    uint32_t numbers = (uint32_t)primary | ((uint32_t)secondary << 8) |
                       ((uint32_t)subordinate << 16);
    add_device(m, bus, dev, fn, 0x06U, 0x04U,
               (uint8_t)(UINT8_C(0x01) | (header & UINT8_C(0x80))), numbers);
}
static void check_clean(const MOCK *m) {
    CHECK(m->config_writes == 0U, "configuration data writes must never occur");
    CHECK(!m->critical, "configuration transaction must always be closed");
}
int main(void) {
    VGK_PCI_CONFIG_IO io; MOCK m; VGK_PCI_DEVICE out[16]; size_t count; VGK_PCI_SCAN_RESULT r;

    /* Nested bridge: 0 -> 2, then 2 -> 3. */
    setup(&io, &m); add_bridge(&m, 0, 1, 0, 2, 4);
    add_bridge(&m, 2, 1, 2, 3, 4); add_device(&m, 3, 4, 0, 0x02, 0, 0, 0);
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 4, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_OK, "nested bridge topology should complete");
    CHECK(count == 3U, "nested bridge and endpoint inventory count");
    CHECK(out[2].bus == 3U && out[2].device == 4U, "nested endpoint missing");
    check_clean(&m);

    /* Sibling bridges with disjoint ranges. */
    setup(&io, &m); add_bridge(&m, 0, 1, 0, 2, 2);
    add_bridge(&m, 0, 2, 0, 4, 4);
    add_device(&m, 2, 3, 0, 0x02, 0, 0, 0);
    add_device(&m, 4, 3, 0, 0x02, 0, 0, 0);
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 4, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_OK, "disjoint sibling bridges should complete");
    CHECK(count == 4U, "both sibling buses should be scanned");
    check_clean(&m);

    /* The caller may explicitly choose a nonzero root bus and bounded root range. */
    setup(&io, &m);
    add_bridge(&m, 10U, 1U, 10U, 11U, 12U);
    add_device(&m, 11U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 10U, 12U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_OK && count == 2U,
          "nonzero root bus with bounded subordinate range must scan");
    CHECK(out[0].bus == 10U && out[1].bus == 11U,
          "nonzero root bus topology inventory must retain exact bus numbers");
    check_clean(&m);

    /* A bridge range beyond the explicit root subordinate limit is rejected. */
    setup(&io, &m);
    add_bridge(&m, 10U, 1U, 10U, 11U, 13U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 10U, 12U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE && count == 1U,
          "bridge range beyond root subordinate limit must be rejected");
    check_clean(&m);

    /* A child bridge must not claim buses outside its parent's range. */
    setup(&io, &m); add_bridge(&m, 0, 1, 0, 2, 3);
    add_bridge(&m, 2, 1, 2, 3, 4);
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 5, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE, "child range outside parent must be rejected");
    CHECK(count == 2U, "out-of-parent child bus must not be scanned");
    check_clean(&m);

    /* Sibling overlap must be rejected before the overlapping child is queued. */
    setup(&io, &m); add_bridge(&m, 0, 1, 0, 2, 4);
    add_bridge(&m, 0, 2, 0, 3, 5);
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 5, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE, "overlapping sibling ranges must be incomplete");
    CHECK(count == 2U, "overlapping child must not be scanned");
    check_clean(&m);

    /* An overlapping sibling is rejected without suppressing a later disjoint sibling. */
    setup(&io, &m);
    add_bridge(&m, 0U, 1U, 0U, 2U, 4U);
    add_bridge(&m, 0U, 2U, 0U, 4U, 6U); /* overlaps first range at bus 4 */
    add_bridge(&m, 0U, 3U, 0U, 7U, 7U); /* independent disjoint sibling */
    add_device(&m, 2U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    add_device(&m, 7U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 7U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE,
          "overlapping sibling must make the overall result incomplete");
    CHECK(count == 4U,
          "both overlapping siblings must be rejected while the disjoint sibling is inventoried");
    CHECK(out[3].bus == 7U,
          "disjoint sibling must be traversed while both conflicting ranges are skipped");
    check_clean(&m);

    /* Every member of a mutually overlapping sibling set is rejected, not first-wins. */
    setup(&io, &m);
    add_bridge(&m, 0U, 1U, 0U, 2U, 4U);
    add_bridge(&m, 0U, 2U, 0U, 4U, 6U);
    add_bridge(&m, 0U, 3U, 0U, 5U, 7U);
    add_bridge(&m, 0U, 4U, 0U, 8U, 8U); /* independent range */
    add_device(&m, 2U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    add_device(&m, 4U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    add_device(&m, 5U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    add_device(&m, 8U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 8U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE,
          "all overlapping siblings must make the topology incomplete");
    if (count != 5U) {
        printf("DEBUG overlapping-set count=%zu\\n", count);
        for (size_t debug_i = 0U; debug_i < count; ++debug_i)
            printf("DEBUG entry[%zu]=%u:%u\\n", debug_i,
                   (unsigned)out[debug_i].bus, (unsigned)out[debug_i].device);
    }
    CHECK(count == 5U,
          "all members of an overlapping sibling set must be rejected together");
    CHECK(count > 4U && out[4].bus == 8U,
          "independent disjoint sibling must remain traversable after conflict set");
    check_clean(&m);

    /* A nested bridge that points back to an already visited bus is rejected. */
    setup(&io, &m); add_bridge(&m, 0, 1, 0, 2, 4);
    add_bridge(&m, 2, 1, 2, 3, 4);
    add_bridge(&m, 3, 1, 3, 2, 4);
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 4, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE, "bridge cycle must be rejected");
    CHECK(count == 3U, "cyclic child bus must not be scanned again");
    check_clean(&m);

    /* Incorrect primary bus number. */
    setup(&io, &m); add_bridge(&m, 0, 1, 1, 2, 2);
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 2, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE, "incorrect primary bus must be rejected");
    CHECK(count == 1U, "invalid bridge child must not be scanned");

    /* Secondary zero and subordinate below secondary. */
    setup(&io, &m); add_bridge(&m, 0, 1, 0, 0, 2);
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 2, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE, "secondary bus zero must be rejected");
    setup(&io, &m); add_bridge(&m, 0, 1, 0, 2, 1);
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 2, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE, "subordinate below secondary must be rejected");

    /* A malformed sibling must not block traversal through a valid sibling. */
    setup(&io, &m);
    add_bridge(&m, 0U, 1U, 7U, 5U, 6U); /* invalid primary */
    add_bridge(&m, 0U, 2U, 0U, 2U, 2U);
    add_device(&m, 2U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 6U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE,
          "malformed sibling must keep the overall result incomplete");
    CHECK(count == 3U && out[2].bus == 2U,
          "valid sibling topology must still be scanned after malformed bridge");
    check_clean(&m);

    /* Several independent malformed bridges must not suppress a valid branch. */
    setup(&io, &m);
    add_bridge(&m, 0U, 1U, 7U, 5U, 6U); /* invalid primary */
    add_device(&m, 0U, 2U, 0U, 0x06U, 0x04U, 0x00U, 0U); /* wrong header */
    add_bridge(&m, 0U, 3U, 0U, 2U, 2U); /* branch with malformed child bridge */
    add_bridge(&m, 0U, 4U, 0U, 3U, 3U); /* independent valid sibling branch */
    add_bridge(&m, 2U, 1U, 9U, 5U, 5U); /* invalid child primary */
    add_device(&m, 2U, 2U, 0U, 0x02U, 0U, 0U, 0U);
    add_device(&m, 3U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 6U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE,
          "multiple independent malformed bridges must report incomplete");
    CHECK(count == 7U,
          "valid branch and readable devices must remain in partial inventory");
    CHECK(out[5].bus == 2U && out[5].device == 2U,
          "readable endpoint on partially malformed child bus must be retained");
    CHECK(out[6].bus == 3U && out[6].device == 1U,
          "independent valid sibling branch must still be traversed");
    check_clean(&m);

    /* A lower-level bridge read failure preserves the partial inventory. */
    setup(&io, &m); add_bridge(&m, 0, 1, 0, 2, 2);
    add_bridge(&m, 2, 1, 2, 3, 3);
    m.fail_bus_read = 1; m.fail_bus = 2; m.fail_device = 1;
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 3, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE, "lower-level bridge read failure must be incomplete");
    CHECK(count == 2U, "partial inventory must be retained after lower-level failure");
    check_clean(&m);

    /* Root-bus identity read failure preserves valid devices and traversal. */
    setup(&io, &m);
    add_bridge(&m, 0U, 1U, 0U, 2U, 2U);
    add_device(&m, 0U, 2U, 0U, 0x02U, 0U, 0U, 0U);
    add_device(&m, 2U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    m.fail_config_read = 1;
    m.fail_read_bus = 0U; m.fail_read_device = 2U; m.fail_read_offset = 0U;
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 2U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE,
          "root-bus configuration read failure must be reported");
    CHECK(count == 2U && out[1].bus == 2U,
          "valid bridge and child inventory must survive root-bus read failure");
    check_clean(&m);

    /* A failed child-bus scan retains other readable devices on that bus. */
    setup(&io, &m);
    add_bridge(&m, 0U, 1U, 0U, 2U, 2U);
    add_device(&m, 2U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    add_device(&m, 2U, 2U, 0U, 0x02U, 0U, 0U, 0U);
    m.fail_config_read = 1;
    m.fail_read_bus = 2U; m.fail_read_device = 2U; m.fail_read_offset = 0U;
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 2U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE,
          "child-bus configuration read failure must be reported");
    CHECK(count == 2U && out[1].bus == 2U && out[1].device == 1U,
          "child-bus partial inventory must be preserved");
    check_clean(&m);

    /* A failed begin_transaction is not paired with end_transaction. */
    setup(&io, &m);
    add_device(&m, 0U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    m.fail_begin_call = 1U;
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 0U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE && count == 1U,
          "transaction begin failure must report incomplete and retain later devices");
    check_clean(&m);

    /* A failed CF8 selector write must close the opened transaction. */
    setup(&io, &m);
    add_device(&m, 0U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    m.fail_address_write = 1;
    m.fail_write_bus = 0U; m.fail_write_device = 1U; m.fail_write_offset = 0U;
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 0U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE && count == 0U,
          "CF8 selector write failure must make scan incomplete");
    check_clean(&m);

    /* A bridge on a nonzero function is traversed only when function 0 is multifunction. */
    setup(&io, &m);
    add_device(&m, 0U, 1U, 0U, 0x02U, 0U, 0x80U, 0U);
    add_bridge_function(&m, 0U, 1U, 1U, 0U, 2U, 2U, 0U);
    add_device(&m, 2U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 2U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_OK && count == 3U,
          "bridge on multifunction device function 1 must be traversed");
    CHECK(out[1].function == 1U && out[2].bus == 2U,
          "multifunction bridge function and child endpoint must be inventoried");
    check_clean(&m);

    /* A function-1 bridge must be ignored when function 0 is not multifunction. */
    setup(&io, &m);
    add_device(&m, 0U, 1U, 0U, 0x02U, 0U, 0x00U, 0U);
    add_bridge_function(&m, 0U, 1U, 1U, 0U, 2U, 2U, 0U);
    add_device(&m, 2U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 2U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_OK && count == 1U && out[0].function == 0U,
          "function 1 must not be inspected when function 0 is not multifunction");
    check_clean(&m);

    /* Non-PCI-to-PCI bridge class is not traversed. */
    setup(&io, &m); add_device(&m, 0, 1, 0, 0x06, 0x07, 0, 0x00020200U);
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 2, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_OK && count == 1U, "other bridge class must not be traversed");

    /* PCI-to-PCI bridge class with a non-Type-1 header is malformed. */
    setup(&io, &m);
    add_device(&m, 0U, 1U, 0U, 0x06U, 0x04U, 0x00U, 0x00020200U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 2U, out, 16U, &count);
    CHECK(r == VGK_PCI_SCAN_INCOMPLETE,
          "PCI-to-PCI bridge class with non-Type-1 header must be rejected");
    CHECK(count == 1U, "malformed bridge header must not enqueue a child bus");
    check_clean(&m);

    setup(&io, &m); add_bridge(&m, 0, 1, 0, 2, 2);
    add_device(&m, 0, 3, 0, 0x02, 0, 0, 0);
    r = vgk_pci_scan_topology_mech1(&io, 0, 0, 2, out, 1, &count);
    CHECK(r == VGK_PCI_SCAN_CAPACITY, "output capacity must be enforced");

    /* Capacity exactly holds the root bridge; child endpoint must report CAPACITY. */
    setup(&io, &m);
    add_bridge(&m, 0U, 1U, 0U, 2U, 2U);
    add_device(&m, 2U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 2U, out, 1U, &count);
    CHECK(r == VGK_PCI_SCAN_CAPACITY && count == 1U,
          "child-bus overflow must preserve the root bridge inventory");
    CHECK(out[0].bus == 0U && out[0].device == 1U,
          "capacity overflow must preserve the exact available record");
    check_clean(&m);

    /* Root inventory exactly fills capacity before child traversal. */
    setup(&io, &m);
    add_bridge(&m, 0U, 1U, 0U, 2U, 2U);
    add_device(&m, 0U, 2U, 0U, 0x02U, 0U, 0U, 0U);
    add_device(&m, 2U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 2U, out, 2U, &count);
    CHECK(r == VGK_PCI_SCAN_CAPACITY && count == 2U,
          "child traversal after exact root capacity must report overflow");
    CHECK(out[0].bus == 0U && out[1].bus == 0U,
          "exact root-capacity records must remain available");
    check_clean(&m);

    /* Zero capacity is safe for both an empty bus and a populated bus. */
    setup(&io, &m);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 0U, 0, 0U, &count);
    CHECK(r == VGK_PCI_SCAN_OK && count == 0U,
          "zero-capacity scan of an empty bus must complete");
    check_clean(&m);
    setup(&io, &m);
    add_device(&m, 0U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    r = vgk_pci_scan_topology_mech1(&io, 0U, 0U, 0U, 0, 0U, &count);
    CHECK(r == VGK_PCI_SCAN_CAPACITY && count == 0U,
          "zero-capacity scan of a populated bus must report capacity");
    check_clean(&m);

    setup(&io, &m); add_bridge(&m, 0, 1, 0, 2, 2);
    r = vgk_pci_scan_topology_mech1(&io, 1, 0, 2, out, 16, &count);
    CHECK(r == VGK_PCI_SCAN_UNSUPPORTED_SEGMENT, "nonzero segment must be rejected");

    /* Maximum legal traversal depth: root 0 -> ... -> bus 255. */
    setup(&io, &m);
    for (uint16_t bus = 0U; bus < 255U; ++bus)
        add_bridge(&m, (uint8_t)bus, 0U, (uint8_t)bus,
                   (uint8_t)(bus + 1U), 255U);
    add_device(&m, 255U, 1U, 0U, 0x02U, 0U, 0U, 0U);
    {
        VGK_PCI_DEVICE deep_out[300];
        r = vgk_pci_scan_topology_mech1(
            &io, 0U, 0U, 255U, deep_out, 300U, &count);
        CHECK(r == VGK_PCI_SCAN_OK,
              "maximum legal bridge traversal depth must complete");
        CHECK(count == 256U,
              "maximum-depth traversal must inventory all bridges and endpoint");
        CHECK(deep_out[count - 1U].bus == 255U,
              "maximum-depth endpoint on bus 255 must be found");
    }
    check_clean(&m);

    /* Fill the traversal queue: root bus plus 255 distinct child buses. */
    setup(&io, &m);
    for (uint16_t child = 1U; child <= 255U; ++child) {
        uint8_t dev = (uint8_t)((child - 1U) / 8U);
        uint8_t fn = (uint8_t)((child - 1U) % 8U);
        uint8_t header = fn == 0U ? 0x80U : 0U;
        add_bridge_function(&m, 0U, dev, fn, 0U,
                            (uint8_t)child, (uint8_t)child, header);
    }
    {
        VGK_PCI_DEVICE queue_out[300];
        r = vgk_pci_scan_topology_mech1(
            &io, 0U, 0U, 255U, queue_out, 300U, &count);
        CHECK(r == VGK_PCI_SCAN_OK,
              "queue must accept all 255 child buses plus the root task");
        CHECK(count == 255U,
              "full-width topology must inventory all 255 root bridges");
    }
    check_clean(&m);

    if (failures) return 1;
    puts("OK: nested, sibling, malformed, read-failure, transaction-failure, maximum-depth and full-queue PCI bridge topologies");
    return 0;
}
