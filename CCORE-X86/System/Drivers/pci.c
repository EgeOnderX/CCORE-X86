/* CCORE v1.1 - Drivers/pci.c : PCI bus enumeration (configuration mechanism #1, buses 0-3) */
#include "../DWM.h"

#define MAXPCI 40
static PciDev dev[MAXPCI];
static int ndev;
static u32 cfg_read(int bus, int d, int f, int off) { outl(0xCF8, 0x80000000u | ((u32)bus << 16) | ((u32)d << 11) | ((u32)f << 8) | (u32)(off & 0xFC)); return inl(0xCFC); }
int pci_cfg_read(int bus, int d, int f, int off) { return (int)cfg_read(bus, d, f, off); }
void pci_cfg_write(int bus, int d, int f, int off, u32 v) { outl(0xCF8, 0x80000000u | ((u32)bus << 16) | ((u32)d << 11) | ((u32)f << 8) | (u32)(off & 0xFC)); outl(0xCFC, v); }
void pci_scan(void) {
    ndev = 0;
    for (int bus = 0; bus < 4; bus++)
        for (int d = 0; d < 32; d++) {
            if ((cfg_read(bus, d, 0, 0) & 0xFFFF) == 0xFFFF) continue;
            int nf = ((cfg_read(bus, d, 0, 0x0C) >> 16) & 0x80) ? 8 : 1;
            for (int f = 0; f < nf && ndev < MAXPCI; f++) {
                u32 id = cfg_read(bus, d, f, 0);
                if ((id & 0xFFFF) == 0xFFFF) continue;
                u32 cl = cfg_read(bus, d, f, 8);
                PciDev *p = &dev[ndev++];
                p->bus = bus; p->dev = d; p->fn = f; p->cls = cl >> 24; p->sub = (cl >> 16) & 255; p->vendor = id & 0xFFFF; p->device = id >> 16;
            }
        }
}
int pci_count(void) { return ndev; }
const PciDev *pci_get(int i) { return (i >= 0 && i < ndev) ? &dev[i] : 0; }
const char *pci_class_name(int cls, int sub) {
    switch ((cls << 8) | sub) {
    case 0x0600: return "Host bridge";   case 0x0601: return "ISA bridge";    case 0x0604: return "PCI bridge";
    case 0x0680: return "Other bridge";  case 0x0100: return "SCSI controller"; case 0x0101: return "IDE controller";
    case 0x0106: return "SATA controller"; case 0x0180: return "Storage";      case 0x0200: return "Ethernet";
    case 0x0280: return "Network";       case 0x0300: return "VGA controller"; case 0x0380: return "Display";
    case 0x0401: return "Audio";         case 0x0403: return "HD audio";      case 0x0C03: return "USB controller";
    case 0x0C05: return "SMBus";         case 0x0C00: return "FireWire";
    }
    switch (cls) {
    case 1: return "Storage"; case 2: return "Network"; case 3: return "Display"; case 4: return "Multimedia"; case 5: return "Memory";
    case 6: return "Bridge"; case 7: return "Communication"; case 8: return "System device"; case 9: return "Input device"; case 12: return "Serial bus";
    }
    return "Device";
}
const char *pci_vendor_name(int v) {
    switch (v) {
    case 0x8086: return "Intel";   case 0x1234: return "QEMU/Bochs"; case 0x1B36: return "Red Hat/QEMU"; case 0x1AF4: return "Red Hat virtio";
    case 0x10EC: return "Realtek"; case 0x1022: return "AMD";        case 0x10DE: return "NVIDIA";       case 0x1002: return "ATI/AMD";
    case 0x15AD: return "VMware";  case 0x80EE: return "VirtualBox"; case 0x1106: return "VIA";          case 0x14E4: return "Broadcom";
    case 0x1B21: return "ASMedia"; case 0x10B7: return "3Com";       case 0x1013: return "Cirrus Logic";
    }
    return "Unknown vendor";
}
static int pci_drv_start(void) { pci_scan(); return ndev ? 0 : -1; }
static void pci_drv_stop(void) {}
static const char *pci_drv_info(void) { static char b[40]; char *p = fmt_u(b, ndev); fmt_str(p, " PCI device(s) on buses 0-3"); return b; }
DRIVER(drv_pci, "PCI Bus", "PCI.DRV", "PCI bus enumeration (buses 0-3)", "Drivers/pci.c", 0, pci_drv_start, pci_drv_stop, pci_drv_info);
