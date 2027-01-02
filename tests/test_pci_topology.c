#include <stdio.h>
#include <string.h>
#include "vgk_pci_topology.h"

static unsigned failures;
#define CHECK(x, m) do { if (!(x)) { puts("FAIL: " m); ++failures; } } while (0)

typedef struct {
    uint32_t selector;
    int critical;
    int bad_bridge_read;
    unsigned config_writes;
} MOCK;

static int begin(void *p, uintptr_t *s) {
    MOCK *m=p; if (m->critical || !s) return -1;
    m->critical=1; *s=0x71U; return 0;
}
static void end(void *p, uintptr_t s) {
    MOCK *m=p; if (s!=0x71U) ++failures; m->critical=0;
}
static int write_port(void *p, uint16_t port, uint32_t v) {
    MOCK *m=p; if (!m->critical || port!=0xCF8U) return -1;
    m->selector=v; return 0;
}
static int read_port(void *p, uint16_t port, uint32_t *v) {
    MOCK *m=p; uint8_t b,d,f; uint16_t o;
    if (!m->critical || port!=0xCFCU || !v) return -1;
    b=(uint8_t)(m->selector>>16); d=(uint8_t)((m->selector>>11)&31U);
    f=(uint8_t)((m->selector>>8)&7U); o=(uint16_t)(m->selector&0xFCU);
    *v=UINT32_MAX;
    if (b==0U && d==1U && f==0U) {
        if (o==0U) *v=0x11118086U;
        else if (o==8U) *v=0x06040001U;
        else if (o==12U) *v=0x00010000U;
        else if (o==0x18U) {
            if (m->bad_bridge_read) return -1;
            *v=0x00020200U; /* primary 0, secondary 2, subordinate 2 */
        } else return -1;
    } else if (b==2U && d==3U && f==0U) {
        if (o==0U) *v=0x22228086U;
        else if (o==8U) *v=0x02000001U;
        else if (o==12U) *v=0U;
        else return -1;
    } else if (o!=0U) return -1;
    return 0;
}
static void setup(VGK_PCI_CONFIG_IO *io, MOCK *m) {
    memset(m,0,sizeof(*m)); io->context=m; io->write_port32=write_port;
    io->read_port32=read_port; io->begin_transaction=begin; io->end_transaction=end;
}

int main(void) {
    VGK_PCI_CONFIG_IO io; MOCK mock; VGK_PCI_DEVICE devices[8]; size_t count=0;
    VGK_PCI_SCAN_RESULT r;
    setup(&io,&mock);
    r=vgk_pci_scan_topology_mech1(&io,0U,0U,2U,devices,8U,&count);
    CHECK(r==VGK_PCI_SCAN_OK,"valid bridge topology should complete");
    CHECK(count==2U,"root and secondary bus devices should be retained");
    CHECK(devices[0].bus==0U && devices[0].class_code==0x06U,
          "root bridge identity missing");
    CHECK(devices[1].bus==2U && devices[1].device==3U,
          "secondary bus device missing");
    CHECK(mock.config_writes==0U && !mock.critical,
          "configuration data write or unbalanced transaction detected");

    setup(&io,&mock); mock.bad_bridge_read=1;
    r=vgk_pci_scan_topology_mech1(&io,0U,0U,2U,devices,8U,&count);
    CHECK(r==VGK_PCI_SCAN_INCOMPLETE,"bridge register read error must be incomplete");
    CHECK(count==1U,"partial root inventory should be preserved");

    setup(&io,&mock);
    r=vgk_pci_scan_topology_mech1(&io,0U,0U,1U,devices,8U,&count);
    CHECK(r==VGK_PCI_SCAN_INCOMPLETE,"child range outside parent must be rejected");
    CHECK(count==1U,"invalid child must not be scanned");

    setup(&io,&mock);
    r=vgk_pci_scan_topology_mech1(&io,1U,0U,2U,devices,8U,&count);
    CHECK(r==VGK_PCI_SCAN_UNSUPPORTED_SEGMENT,"nonzero segment must be rejected");

    setup(&io,&mock);
    r=vgk_pci_scan_topology_mech1(&io,0U,0U,2U,devices,1U,&count);
    CHECK(r==VGK_PCI_SCAN_CAPACITY,"output capacity must be enforced");

    if (failures) return 1;
    puts("OK: read-only PCI bridge traversal basic topology and failure bounds");
    return 0;
}
