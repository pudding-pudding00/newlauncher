// Rückkehr-Stub (M20, Spec 4.3): lädt rivo nach exit() einer Homebrew-DOL von der SD neu.
// Frei stehend: keine libc, keine Interrupts, IPC von Hand. Liegt bei 0x80001800, der Parameterblock bei
// 0x80002800 (core/return_stub). Fortschrittscode bei 0x80002FF0; bei einem Fehler PI-Reset.

#include "stub_check.h"

typedef uint32_t u32;
typedef uint8_t u8;
typedef volatile u32 vu32;

#define UNCACHED(a) ((a) | 0x40000000u)  // 0x8/0x9… → 0xC/0xD…
#define PHYS(a) ((a) & 0x3FFFFFFFu)

// Hollywood-IPC (ungecacht), Bits in PPCCTRL: X1 = Anfrage, Y2 = Bestätigung, Y1 = Antwort, X2 = weiter.
#define IPC_PPCMSG (*(vu32*)0xCD000000u)
#define IPC_PPCCTRL (*(vu32*)0xCD000004u)
#define IPC_ARMMSG (*(vu32*)0xCD000008u)
#define HW_PPCIRQFLAG (*(vu32*)0xCD000030u)
#define CTRL_X1 0x01u
#define CTRL_Y2 0x02u
#define CTRL_Y1 0x04u
#define CTRL_X2 0x08u
#define CTRL_KEEP 0x30u  // IY1/IY2 unverändert lassen

#define IOS_OPEN 1u
#define IOS_CLOSE 2u
#define IOS_IOCTL 6u
#define IOS_IOCTLV 7u

// /dev/sdio (wie libogc wiisd.c)
#define SDIO_WRITEHCREG 0x01u
#define SDIO_READHCREG 0x02u
#define SDIO_RESETCARD 0x04u
#define SDIO_SETCLK 0x06u
#define SDIO_SENDCMD 0x07u
#define SDIO_GETSTATUS 0x0Bu
#define SDIO_HC_HOSTCONTROL 0x28u
#define SDIO_HC_4BIT 0x02u
#define SDIO_CMD_SELECT 0x07u
#define SDIO_CMD_SETBLOCKLEN 0x10u
#define SDIO_CMD_READMULTIBLOCK 0x12u
#define SDIO_TYPE_AC 3u
#define SDIO_RSP_R1 1u
#define SDIO_RSP_R1B 2u
#define SDIO_ST_INSERTED 0x00000001u
#define SDIO_ST_INITIALIZED 0x00010000u
#define SDIO_ST_SDHC 0x00100000u

#define CHUNK_SECTORS 64u  // 32 KiB je READ_MULTIPLE_BLOCK

// Arbeitsspeicher für IPC: ungecacht im Booter-Bereich (rivo hat ihn reserviert, der Puffer endet
// davor). Alles 32-Byte-ausgerichtet; IOS sieht nur physische Adressen.
#define SCRATCH 0x93300000u
#define REQ (SCRATCH + 0x000u)      // IPC-Anfrage, 0x20 Byte
#define VEC (SCRATCH + 0x040u)      // ioctlv-Vektoren, 3 × 8 Byte
#define SDREQ (SCRATCH + 0x080u)    // _sdiorequest, 9 Wörter
#define SDRSP (SCRATCH + 0x0C0u)    // _sdioresponse, 4 Wörter
#define BUFIN (SCRATCH + 0x100u)    // Eingabe für ioctl, 6 Wörter
#define BUFOUT (SCRATCH + 0x140u)   // Ausgabe für ioctl
#define PATH (SCRATCH + 0x180u)     // "/dev/sdio/slot0"
#define TIMEOUT_TICKS (60750000u * 3u)       // Zeitbasis = Busfrequenz / 4, 3 s je Aufruf
#define CLEANUP_TIMEOUT_TICKS (60750000u / 4u)  // 250 ms fuer Best-Effort-Cleanup

static vu32* uc(u32 addr) { return (vu32*)UNCACHED(addr); }

static void stage(u32 n);

static u32 timebase(void) {
    u32 t;
    __asm__ volatile("mftb %0" : "=r"(t));
    return t;
}

static void req(u32 cmd, u32 fd, u32 a0, u32 a1, u32 a2, u32 a3, u32 a4);
static int ipc_try_timeout(int* out, u32 timeoutTicks);
static int ipc_try(int* out) { return ipc_try_timeout(out, TIMEOUT_TICKS); }

static __attribute__((noreturn)) void fail(void) {
    // On real Wii hardware, 0xCC003024=0 does not reboot; ask STM for a hot reset instead.
    static const char stm[] = "/dev/stm/immediate";
    int fd = -1;
    req(IOS_OPEN, 0, PHYS((u32)stm), 0, 0, 0, 0);
    if (ipc_try(&fd) && fd >= 0) {
        int r = 0;
        uc(BUFIN)[0] = 0;
        req(IOS_IOCTL, (u32)fd, 0x2001u, PHYS(BUFIN), 4, PHYS(BUFOUT), 4);
        (void)ipc_try(&r);
    }
    *(vu32*)0xCC003024u = 0;  // Fallback (Dolphin / PI-Reset)
    for (;;) {
    }
}

static void ctrl(u32 bits) { IPC_PPCCTRL = (IPC_PPCCTRL & CTRL_KEEP) | bits; }

// Schickt REQ ab und wartet auf genau dessen Antwort; fremde Antworten (offene Anfragen des beendeten
// Programms) werden quittiert und verworfen. Liefert 1 bei Antwort, 0 bei Timeout.
static int ipc_try_timeout(int* out, u32 timeoutTicks) {
    const u32 me = PHYS(REQ);
    u32 start = timebase();
    while (IPC_PPCCTRL & CTRL_X1) {
        if (timebase() - start > timeoutTicks) return 0;
    }
    IPC_PPCMSG = me;
    ctrl(CTRL_X1);
    start = timebase();
    for (;;) {
        const u32 c = IPC_PPCCTRL;
        if (c & CTRL_Y2) {  // wie libogc: Bit und IRQ-Flag quittieren, sonst kommt keine Antwort
            ctrl(CTRL_Y2);
            HW_PPCIRQFLAG = 0x40000000u;
        }
        if (c & CTRL_Y1) {
            const u32 msg = IPC_ARMMSG;
            ctrl(CTRL_Y1);
            HW_PPCIRQFLAG = 0x40000000u;
            ctrl(CTRL_X2);
            if (msg == me) {
                *out = (int)uc(REQ)[1];
                return 1;
            }
        }
        if (timebase() - start > timeoutTicks) return 0;
    }
}

static int ipc(void) {
    int res = 0;
    if (!ipc_try(&res)) fail();
    return res;
}

static void req(u32 cmd, u32 fd, u32 a0, u32 a1, u32 a2, u32 a3, u32 a4) {
    vu32* r = uc(REQ);
    r[0] = cmd;
    r[1] = 0;
    r[2] = fd;
    r[3] = a0;
    r[4] = a1;
    r[5] = a2;
    r[6] = a3;
    r[7] = a4;
}

static int ios_close(u32 fd) {
    req(IOS_CLOSE, fd, 0, 0, 0, 0, 0);
    return ipc();
}

static int ios_ioctl_at(u32 fd, u32 cmd, u32 in, u32 inLen, u32 out, u32 outLen) {
    req(IOS_IOCTL, fd, cmd, inLen ? PHYS(in) : 0, inLen, outLen ? PHYS(out) : 0, outLen);
    return ipc();
}

static int ios_ioctl(u32 fd, u32 cmd, u32 inLen, u32 outLen) { return ios_ioctl_at(fd, cmd, BUFIN, inLen, BUFOUT, outLen); }

// SENDCMD wie libogc: mit Datenpuffer oder bei SDHC als ioctlv (in = {Anfrage, Puffer}, io = {Antwort}),
// sonst als einfaches ioctl.
static int sd_cmd(u32 fd, int sdhc, u32 cmd, u32 rsp, u32 arg, u32 blocks, u32 buf) {
    vu32* s = uc(SDREQ);
    s[0] = cmd;
    s[1] = SDIO_TYPE_AC;
    s[2] = rsp;
    s[3] = arg;
    s[4] = blocks;
    s[5] = blocks ? 512u : 0u;
    s[6] = buf ? PHYS(buf) : 0u;
    s[7] = buf ? 1u : 0u;
    s[8] = 0;
    if (!buf && !sdhc) return ios_ioctl_at(fd, SDIO_SENDCMD, SDREQ, 36, SDRSP, 16);
    vu32* v = uc(VEC);
    v[0] = PHYS(SDREQ);
    v[1] = 36;
    v[2] = buf ? PHYS(buf) : 0u;
    v[3] = blocks * 512u;
    v[4] = PHYS(SDRSP);
    v[5] = 16;
    req(IOS_IOCTLV, fd, SDIO_SENDCMD, 2, 1, PHYS(VEC), 0);
    return ipc();
}

static void copyBytes(volatile u8* dst, const volatile u8* src, u32 n) {
    for (u32 i = 0; i < n; ++i) dst[i] = src[i];
}

static void zeroBytes(volatile u8* dst, u32 n) {
    for (u32 i = 0; i < n; ++i) dst[i] = 0;
}

static void syncRange(u32 addr, u32 size) {
    const u32 end = addr + size;
    for (u32 a = addr & ~31u; a < end; a += 32) {
        __asm__ volatile("dcbst 0,%0\n\tsync\n\ticbi 0,%0" : : "r"(a) : "memory");
    }
    __asm__ volatile("sync\n\tisync" : : : "memory");
}

// Discard stale/dirty cache lines in the DMA receive buffer before SDIO writes to it;
// otherwise later L1/L2 evictions during copyBytes() overwrite the freshly read DOL in MEM2.
static void invalidateRange(u32 addr, u32 size) {
    const u32 end = addr + size;
    for (u32 a = addr & ~31u; a < end; a += 32) {
        __asm__ volatile("dcbi 0,%0" : : "r"(a) : "memory");
    }
    __asm__ volatile("sync" : : : "memory");
}

// Halt lingering game hardware DMA engines (DSP, Audio DMA, AI, GX CP, VI) before loading into MEM1/MEM2.
static void stopHardwareDma(void) {
    typedef volatile uint16_t vu16;
    *(vu16*)0xCC005036u &= (uint16_t)~0x8000u;                                    // DSP Audio DMA disable
    *(vu16*)0xCC00500Au = (uint16_t)((*(vu16*)0xCC00500Au & ~0x00A8u) | 0x0005u); // DSP reset + halt
    *(vu32*)0xCD006C00u &= ~0x00000001u;                                          // AI stream stop
    *(vu16*)0xCC000002u = 0u;                                                     // GX CP stop
    *(vu16*)0xCC002002u = 0u;                                                     // VI disable
    __asm__ volatile("sync" : : : "memory");
}

static void stage(u32 n) {
    *uc(NLRS_STAGE_ADDR) = n;
}

// USB-Host-Treiber der IOS freigeben wie libogc USB_Deinitialize (ioctl 2 = USBV5 SHUTDOWN, dann close).
// Best-effort via ipc_try: under d2x cIOS (returning from a Wii game) USBV5 may not reply or isn't needed
// because rivo --from-game reloads IOS 58. Never abort the stub on cleanup failure.
static void usbHostShutdown(const char* path) {
    int fd = -1;
    req(IOS_OPEN, 0, PHYS((u32)path), 0, 0, 0, 0);
    if (!ipc_try(&fd) || fd < 0) return;
    int r = 0;
    req(IOS_IOCTL, (u32)fd, 2u, 0, 0, 0, 0);
    (void)ipc_try(&r);
    req(IOS_CLOSE, (u32)fd, 0, 0, 0, 0, 0);
    (void)ipc_try(&r);
}

static void usbHostsShutdown(void) {
    static const char ven[] = "/dev/usb/ven";
    static const char hid[] = "/dev/usb/hid";
    usbHostShutdown(ven);
    usbHostShutdown(hid);
}

static void drainIpc(void) {
    for (int i = 0; i < 16; ++i) {
        const u32 c = IPC_PPCCTRL;
        if (!(c & (CTRL_Y1 | CTRL_Y2))) break;
        if (c & CTRL_Y2) {
            ctrl(CTRL_Y2);
            HW_PPCIRQFLAG = 0x40000000u;
        }
        if (c & CTRL_Y1) {
            (void)IPC_ARMMSG;
            ctrl(CTRL_Y1);
            HW_PPCIRQFLAG = 0x40000000u;
            ctrl(CTRL_X2);
        }
    }
}

void stub_main(void) {
    stopHardwareDma();
    const unsigned char* p = (const unsigned char*)UNCACHED(NLRS_PARAMS_ADDR);
    stage(1);
    if (!nlrs_params_ok(p)) fail();
    const u32 dolSize = nlrs_be32(p + 0x08);
    const u32 count = nlrs_be32(p + 0x0C);
    const u32 argvSize = nlrs_be32(p + 0x10);
    const unsigned char* ext = nlrs_extents(p);

    // Offene Deskriptoren des beendeten Programms schließen (Fehler bei unbenutzten sind normal).
    // USBV5-Host-Shutdown nur unter IOS 58 (Emulatoren); unter d2x cIOS (Wii-Spiele) blockiert /dev/usb/ven
    // oder wird ohnehin durch IOS_ReloadIOS(58) in rivo --from-game ersetzt.
    stage(2);
    drainIpc();
    const u32 activeIos = (*uc(0x80003140u)) >> 16;
    if (activeIos == 58u) usbHostsShutdown();
    for (u32 fd = 0; fd < 32; ++fd) {
        int r = 0;
        req(IOS_CLOSE, fd, 0, 0, 0, 0, 0);
        if (!ipc_try_timeout(&r, CLEANUP_TIMEOUT_TICKS)) break;
    }
    if (activeIos == 58u) usbHostsShutdown();

    stage(3);
    // Pfad direkt aus .rodata (MEM1): der Installer hat ihn mit DCFlushRange in den RAM geschrieben. Eine
    // byteweise Kopie in ungecachtes MEM2 kam in Dolphin leer bei IOS an.
    static const char path[] = "/dev/sdio/slot0";
    req(IOS_OPEN, 0, PHYS((u32)path), 0, 0, 0, 0);
    const int fdi = ipc();
    if (fdi < 0) fail();
    const u32 fd = (u32)fdi;

    stage(4);
    if (ios_ioctl(fd, SDIO_RESETCARD, 0, 4) < 0) fail();
    const u32 rca = uc(BUFOUT)[0] >> 16;
    if (ios_ioctl(fd, SDIO_GETSTATUS, 0, 4) < 0) fail();
    const u32 status = uc(BUFOUT)[0];
    if (!(status & SDIO_ST_INSERTED) || !(status & SDIO_ST_INITIALIZED)) fail();
    const int sdhc = (status & SDIO_ST_SDHC) != 0;

    // Host-Controller auf 1 Bit (die Karte steht nach RESETCARD ohnehin dort), Takt, Karte wählen.
    stage(5);
    vu32* in = uc(BUFIN);
    in[0] = SDIO_HC_HOSTCONTROL;
    in[1] = 0;
    in[2] = 0;
    in[3] = 1;
    in[4] = 0;
    in[5] = 0;
    if (ios_ioctl(fd, SDIO_READHCREG, 24, 4) < 0) fail();
    in[4] = (uc(BUFOUT)[0] & 0xFFu) & ~SDIO_HC_4BIT;
    if (ios_ioctl(fd, SDIO_WRITEHCREG, 24, 0) < 0) fail();
    in[0] = 1;
    if (ios_ioctl(fd, SDIO_SETCLK, 4, 0) < 0) fail();
    if (sd_cmd(fd, sdhc, SDIO_CMD_SELECT, SDIO_RSP_R1B, rca << 16, 0, 0) < 0) fail();
    if (sd_cmd(fd, sdhc, SDIO_CMD_SETBLOCKLEN, SDIO_RSP_R1, 512, 0, 0) < 0) fail();

    // DOL lesen: Extents in Dateireihenfolge, 32-KiB-Stücke direkt in den ungecachten Puffer.
    stage(6);
    invalidateRange(NLRS_BUFFER_ADDR, (dolSize + 511u) & ~511u);
    u32 dst = NLRS_BUFFER_ADDR;
    for (u32 i = 0; i < count; ++i) {
        u32 lba = nlrs_be32(ext + i * 8u);
        u32 left = nlrs_be32(ext + i * 8u + 4u);
        while (left != 0) {
            const u32 n = left < CHUNK_SECTORS ? left : CHUNK_SECTORS;
            if (sd_cmd(fd, sdhc, SDIO_CMD_READMULTIBLOCK, SDIO_RSP_R1, sdhc ? lba : lba * 512u, n, dst) < 0) fail();
            dst += n * 512u;
            lba += n;
            left -= n;
        }
    }
    (void)ios_close(fd);

    stage(7);
    const u8* dol = (const u8*)UNCACHED(NLRS_BUFFER_ADDR);
    if (!nlrs_dol_ok(dol, dolSize)) fail();

    // Wie der App-Booter: BSS zuerst nullen (elf2dol fasst BSS grob zusammen), dann Sektionen kopieren.
    stage(8);
    const u32 bss = nlrs_be32(dol + 0xD8u);
    const u32 bssSize = nlrs_be32(dol + 0xDCu);
    if (bssSize != 0) {
        zeroBytes((volatile u8*)bss, bssSize);
        syncRange(bss, bssSize);
    }
    for (u32 i = 0; i < 18u; ++i) {
        const u32 off = nlrs_be32(dol + i * 4u);
        const u32 addr = nlrs_be32(dol + 0x48u + i * 4u);
        const u32 len = nlrs_be32(dol + 0x90u + i * 4u);
        if (len == 0) continue;
        copyBytes((volatile u8*)addr, dol + off, len);
        syncRange(addr, len);
    }

    // argv: libogc-crt0 = „b start; .long _arg; __system_argv (24 Byte)“; die Kommandozeile bleibt im
    // Parameterblock liegen, commandLine zeigt dorthin (core/return_stub, kReturnArgvAddr).
    const u32 entry = nlrs_be32(dol + 0xE0u);
    if (argvSize >= 24u && *(vu32*)(entry + 4u) == 0x5f617267u) {
        copyBytes((volatile u8*)(entry + 8u), (const u8*)NLRS_PARAMS_ADDR + NLRS_HEAD_BYTES, 24u);
        syncRange(entry + 8u, 24u);
        syncRange(NLRS_PARAMS_ADDR, NLRS_PARAMS_MAX);
    }

    stage(0);
    __asm__ volatile("mtctr %0\n\tbctr" : : "r"(entry));
    for (;;) {
    }
}
