/**
 * NBA Street Vol. 2 (NBASV2NX) - hand-written replacements for generated
 * functions.
 *
 * Every sub_XXXXXXXX defined here replaces the generated body: scripts/regen.sh
 * runs the lift with --exclude-manual src/nbasv2_overrides.c, which skips
 * generating any function this file defines, so direct calls link to these.
 * A wrapper that still wants the original calls sub_XXXXXXXX_gen (the lift
 * keeps the body under that name when this file declares it extern).
 *
 * Re-run `scripts/regen.sh lift` after adding or removing an override.
 *
 * This file includes recomp_types.h rather than declaring the registers itself:
 * the registers are thread-local (or CPU registers with XBOX_GUEST_REGS), and a
 * plain `extern uint32_t g_eax` names the TLS template, not the running
 * thread's copy.
 *
 * The XDK-library hooks below are SSX 3's (src/ssx3_overrides.c in
 * SSX3-recomp), found in this XBE with tools/xdk_match.py and checked in the
 * disassembly: NBA Street Vol. 2 links XDK 5233, so the same library code sits
 * at other addresses (PORTING_PLAN.md section 3).
 */
#ifdef _WIN32
#include <windows.h>
#else
#include "platform/win32_compat.h"
#endif
#include "log.h"
#include "recomp_types.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * sub_001CE11C - XAPI startup media check (XDK 5233; SSX 3: sub_00183EBB, a
 * 48-instruction signature match).
 *
 * When the certificate asks for it (cert+0x1D8 bit 0 -- NBA Street Vol. 2's
 * certificate is 0x1DC bytes and sets it) this reads the disc's security
 * sector with READ DVD STRUCTURE and verifies Microsoft's RSA signature over
 * it (XcVerifyPKCS1Signature, XePublicKeyData). Five failures and the caller
 * reboots through HalReturnToFirmware. The sector is pressed onto the disc and
 * is not in a file-level rip, so the check cannot pass: return what the
 * function returns when the certificate does not ask for it, STATUS_SUCCESS.
 *
 * cdecl, no parameters: pop the return address the caller pushed, nothing else.
 */
void sub_001CE11C(void)
{
    g_eax = 0;
    g_esp += 4;
}

/*
 * sub_001D0F38 - CRT fmod(double, double), replaced natively.
 *
 * Like every CRT transcendental it reaches the hand-written dispatcher
 * (ctrandisp2 -> a computed `jmp [ebx]` into shared tails, table 0x002C0EB0).
 * On SSX 3 the lifted path came back with the caller's ebx replaced by stale
 * stack data, which broke a state machine that keeps 0 in ebx across a loop.
 * cdecl, arguments on the stack, result on the x87 stack. (NBA Street Vol. 2
 * has no exp stub; fmod is the only one that reaches the dispatcher.)
 */
static double arg_double(uint32_t va)
{
    union { uint32_t u[2]; double d; } v;
    v.u[0] = MEM32(va);
    v.u[1] = MEM32(va + 4);
    return v.d;
}

void sub_001D0F38(void)
{
    double r = fmod(arg_double(g_esp + 4), arg_double(g_esp + 12));
    g_fp_top = (g_fp_top + 7) & 7;
    g_fp_stack[g_fp_top] = r;
    g_esp += 4;
}

/*
 * sub_0021DB9A - DirectSound effects-image download (XDK DSOUND; SSX 3:
 * sub_0025BD81, same object layout). After copying the image it posts command
 * 3 to the GP DSP at *(*(*(this+8)+0x10)) + 0x810 and spins until the DSP
 * clears it. The DSP is a stub, so the toolkit's DSP ack clears it -- this
 * registers the word from the object itself rather than a fixed address.
 */
extern void sub_0021DB9A_gen(void);
extern int xbox_DspAckAdd(uint32_t va);

void sub_0021DB9A(void)
{
    uint32_t p = g_ecx;
    if (p) p = MEM32(p + 8);
    if (p) p = MEM32(p + 0x10);
    if (p) p = MEM32(p);
    if (p)
        xbox_DspAckAdd(p + 0x810);
    sub_0021DB9A_gen();
}

/*
 * sub_00207D42 - D3D gamma-ramp upload (SetGammaRamp's hardware half; SSX 3:
 * sub_00239B76, byte-identical). 256 R, then G, then B bytes at [esp+4],
 * written through the NV2A's VGA palette port, which the MMIO model does not
 * keep. Hand the ramp to the presenter (toolkit fb_gamma.c), then run the
 * original. thiscall.
 */
extern void sub_00207D42_gen(void);
extern void xbox_FramebufferSetGammaRamp(const uint8_t *r, const uint8_t *g, const uint8_t *b);

void sub_00207D42(void)
{
    uint32_t ramp = MEM32(g_esp + 4);
    if (ramp) {
        const uint8_t *p = (const uint8_t *)XBOX_PTR(ramp);
        xbox_FramebufferSetGammaRamp(p, p + 256, p + 512);
    }
    sub_00207D42_gen();
}

/*
 * sub_0020A1C0 - D3D's PGRAPH interrupt handler (SSX 3: sub_0023BA20), wrapped
 * so a software-method trap is seen exactly once. The handler acknowledges by
 * writing PGRAPH_INTR back with the value it read -- write-1-to-clear on
 * hardware, a no-op on RAM-backed registers -- and the DPC re-runs it for as
 * long as PMC_INTR_0 bit 12 stays set. On SSX 3 one flip trap became thousands
 * of flips. The toolkit takes the trap down the moment the handler returns.
 */
extern void sub_0020A1C0_gen(void);
extern void xbox_Nv2aSwmHandled(void);

void sub_0020A1C0(void)
{
    sub_0020A1C0_gen();
    xbox_Nv2aSwmHandled();
}

/*
 * sub_001D9CD0 - EA stream ("STRM", 0x4D525453) reader: take the next chunk.
 * cdecl, one argument, the reader: [r] = STRM, [r+4] = its chunk id, [r+8] =
 * bytes still queued for it, [r+0xC] = its current chunk. Returns the current
 * chunk (eax), clears its id ([chunk+4] &= 0xFFFFFF; the low 24 bits are the
 * size), takes the size off [r+8] under the stream lock and, when bytes are
 * still queued, walks the ring to the next chunk with its id (0x001D9D46:
 * [chunk] == -1 wraps to [STRM+0x40], else chunk += size) with no bound, no
 * lock and no yield. The ring buffer is [STRM+0x3C] .. [STRM+0x44].
 *
 * Twenty-fourth boot: leaving the attract-mode demo with START hung the GAME
 * thread in that walk for good ([STALL]: 302,602 loop passes at
 * sub_001D9CD0+0x490, called from 0x001C5A81, the movie / demo stream
 * consumer). The sampled registers had walked off the chunk chain (id 0,
 * unaligned ecx 0x82D3DFA5): [r+8] said data was queued that the ring no
 * longer holds -- the demo's stream torn down under its reader. The game
 * assumes the chunk is always there; a real console would spin the same way
 * on that state.
 *
 * Wrapped: before the original runs, the same walk is done read-only, bounded
 * by the ring. A chunk that is not reachable is first given ~50 ms (a writer
 * part-way through appending it); then [r+8] is set to the current chunk's
 * size, so the original consumes that chunk, finds nothing queued, skips the
 * walk and the stream reads as finished. Logged with the ring's state.
 */
extern void sub_001D9CD0_gen(void);

#define STRM_MAGIC 0x4D525453u

/* 1: a chunk with id `want` is reachable from `p` the way 0x001D9D46 walks
 * (match first, then -1 = wrap, else += size); `skip` (the chunk being
 * consumed) never matches -- the original has cleared its id by then.
 * 0: the walk leaves the ring, meets a zero size or runs too long. */
static int strm_reachable(uint32_t s, uint32_t p, uint32_t want, uint32_t skip, uint32_t *where)
{
    uint32_t lo = MEM32(s + 0x3C), hi = MEM32(s + 0x44), wrap = MEM32(s + 0x40);
    int steps;
    *where = p;
    if (!lo || hi <= lo || hi - lo > 0x04000000u || wrap < lo || wrap >= hi)
        return 0;
    for (steps = 0; steps < 200000; steps++) {
        uint32_t h, sz;
        *where = p;
        if (p < lo || p > hi - 8)
            return 0;
        h = MEM32(p + 4);
        if (p != skip && (h & 0xFF000000u) == want)
            return 1;
        if (MEM32(p) == 0xFFFFFFFFu) {
            p = wrap;
            continue;
        }
        sz = h & 0x00FFFFFFu;
        if (!sz)
            return 0;
        p += sz;
    }
    return 0;
}

/* Thirty-sixth boot: leaving a pick-up game hung the GAME thread in the same
 * walk (pc in sub_001D9CD0_gen, reader 8138B46C). Two "stream ended" reports
 * on that reader came first, the second with 2146470244 (0x7FF0xxxx) bytes
 * queued: [r+8] had gone negative, which this wrapper used to let through
 * unchecked ((int32_t)[r+8] > 0) -- but the original's guards are [r+8] != 0
 * on entry and ([r+8] - size) > 0 signed for the walk, and a value near
 * 0x80000000 minus the chunk size wraps back to positive. So the check now
 * follows the original's own tests, and a count the ring cannot hold
 * (negative, or more than the ring's size) is a torn-down stream straight
 * away, without the 50 ms wait. */
void sub_001D9CD0(void)
{
    uint32_t r = MEM32(g_esp + 4), s;
    if (r && (s = MEM32(r)) != 0 && MEM32(s) == STRM_MAGIC && MEM32(r + 8) != 0) {
        uint32_t cur = MEM32(r + 0xC);
        uint32_t lo = MEM32(s + 0x3C), hi = MEM32(s + 0x44);
        if (cur) {                      /* the original reads [cur+4] either way */
            uint32_t size = MEM32(cur + 4) & 0x00FFFFFFu;
            uint32_t want = MEM32(r + 4) << 24, where = 0;
            uint32_t queued = MEM32(r + 8);
            int tries = 0;
            if ((int32_t)queued < 0 || (hi > lo && queued > hi - lo))
                tries = 50;             /* not a count this ring can hold */
            for (; (int32_t)(MEM32(r + 8) - size) > 0 && tries < 50; tries++) {
                if (strm_reachable(s, cur + size, want, cur, &where))
                    break;
                Sleep(1);
            }
            if (tries == 50) {
                static int said;
                if (said < 8) {
                    said++;
                    log_msg(LOG_WARN, "STREAM",
                            "reader %08X (STRM %08X, id %u): %u bytes queued but no chunk of its id in the ring "
                            "(current %08X size %X, walk left at %08X; ring %08X..%08X wrap %08X) -- stream ended "
                            "instead of spinning (from %08X)",
                            r, s, MEM32(r + 4) & 0xFF, MEM32(r + 8), cur, size, where, lo, hi,
                            MEM32(s + 0x40), MEM32(g_esp));
                }
                ST32(r + 8, size);
            }
        }
    }
    sub_001D9CD0_gen();
}

/*
 * XAPI controller API (XDK 5233, inputapi), wrapped for a log. Found by the
 * ERROR_DEVICE_NOT_CONNECTED (0x48F) they return, and checked in the lift:
 *   sub_0022594C XInputOpen(type, port, slot, polling)   stdcall, ret 16:
 *                device-type lookup (sub_00225D18), SetLastError(0x57) and 0
 *                on failure, else opens through sub_00226765
 *   sub_002259A2 XInputClose(handle)                     stdcall, ret 4
 *   sub_00225B8C XInputGetState(handle, state)           stdcall, ret 8:
 *                0x57 if the device has bit 0x10, 0x48F with no device or a
 *                removed one, else dwPacketNumber + the gamepad bytes
 *   sub_00225C74 XGetDeviceChanges(type, &ins, &rem)     stdcall, ret 12
 *   sub_002258DF XGetDevices(type)                       stdcall, ret 4
 * Sixteenth boot: after "Ready" on the pick-up screen, A and START stop
 * doing anything, B backs out to Home/Away once, and then no input does
 * anything -- while every press still reaches the USB pad report ([PAD]).
 * This says whether the game is still asking XInput, with which handle, and
 * what it gets back. [XINPUT] lines: every open/close/device change, a
 * GetState line when its result or the buttons change, and every 5 s the
 * GetState calls per handle and their caller. RECOMP_XINPUT_LOG=1: on (off
 * by default since the twenty-first boot played a whole match).
 * The originals run unchanged (sub_X_gen).
 */
/* Also (the order of FIFA Street 2's XDK 5849 symbols, github.com/xsaja/street2-nx
 * game/config/game.toml: Open, Close, GetCapabilities ~470 bytes, GetState,
 * SetState -- the same order and sizes here):
 *   sub_002259AE XInputGetCapabilities(handle, caps)     stdcall, ret 8 (478
 *                bytes: a synchronous control request to the pad)
 *   sub_00225BF8 XInputSetState(handle, feedback)        stdcall, ret 8: async;
 *                feedback dwStatus (+0) stays ERROR_IO_PENDING (997) until the
 *                USB transfer completes, hEvent (+4) is signalled then. A title
 *                that waits for a rumble to finish waits on that. */
extern void sub_002259AE_gen(void);
extern void sub_00225BF8_gen(void);
extern void sub_0022594C_gen(void);
extern void sub_002259A2_gen(void);
extern void sub_00225B8C_gen(void);
extern void sub_00225C74_gen(void);
extern void sub_002258DF_gen(void);

static int xin_on(void)
{
    static int on = -1;
    if (on < 0) {
        const char *e = getenv("RECOMP_XINPUT_LOG");
        on = e && *e && *e != '0';
    }
    return on;
}

static int xin_lines;
#define XIN_LOG(...) do { if (xin_lines < 4000) { xin_lines++; fprintf(stderr, __VA_ARGS__); } } while (0)

/*
 * Pad state straight from the Switch pad (NBASV2NX_XINPUT_HLE, default 1).
 * XInputGetState returns the last report the guest's USB driver received on
 * the pad's interrupt pipe. The controls-dropping bug is that pipe dying
 * mid-match: the 2026-11-29 stock-clock log has "[OHCI0] pad 0 report not
 * requested" with no interrupt pending, IRQL down and the done list
 * acknowledged -- the driver never re-armed the transfer -- and from then on
 * XInputGetState kept succeeding with the frozen report. So when the
 * original succeeds, its XINPUT_GAMEPAD (18 bytes at state+4) is replaced by
 * a report built now from the host pad (usb_gamepad_report: the same
 * mapping the USB path sends, report bytes 2..19 = XINPUT_GAMEPAD), with a
 * packet number of our own that moves when the state changes. Device
 * presence, opening and rumble still go through the guest's USB stack.
 * XAPI port N = host pad N: the toolkit plugs pads on root ports 3, 4, 1, 2,
 * which XAPI numbers controller ports 0..3 (ohci.c). 0 = the USB report.
 */
extern int usb_gamepad_report(int pad, uint8_t *out, int max);

static struct {
    uint32_t h, port, pkt;              /* handle, XAPI port, our packet number */
    uint32_t guest_pkt, guest_pkt_ms;   /* the original's packet number, when it last moved */
    uint32_t host_ms;                   /* when the Switch pad's state last changed */
    uint8_t last[18];
    int stale_said;                     /* 1 stalled said, 2 recovered said */
} s_xin_hle[8];

static int xin_hle_on(void)
{
    static int on = -1;
    if (on < 0) {
        const char *e = getenv("NBASV2NX_XINPUT_HLE");
        on = !(e && e[0] == '0');
    }
    return on;
}

static void xin_hle_open(uint32_t h, uint32_t port)
{
    int i, free_i = -1;
    if (!h)
        return;
    for (i = 0; i < 8; i++) {
        if (s_xin_hle[i].h == h) { free_i = i; break; }
        if (!s_xin_hle[i].h && free_i < 0) free_i = i;
    }
    if (free_i < 0)
        return;
    memset(&s_xin_hle[free_i], 0, sizeof s_xin_hle[free_i]);
    s_xin_hle[free_i].h = h;
    s_xin_hle[free_i].port = port & 3u;
}

static void xin_hle_close(uint32_t h)
{
    int i;
    for (i = 0; i < 8; i++)
        if (s_xin_hle[i].h == h)
            s_xin_hle[i].h = 0;
}

/* After a successful original XInputGetState(h, st). */
static void xin_hle_state(uint32_t h, uint32_t st)
{
    uint8_t rep[20];
    uint32_t now, gp;
    int i, k;
    if (!st || !xin_hle_on())
        return;
    for (i = 0; i < 8 && s_xin_hle[i].h != h; i++)
        ;
    if (i == 8 || usb_gamepad_report((int)s_xin_hle[i].port, rep, (int)sizeof rep) < 20)
        return;
    /* the guest's own packet number: still moving = its USB pipe is alive.
     * Said once per handle when it has stood still for 2 s (at warn). */
    now = GetTickCount();
    gp = MEM32(st);
    if (gp != s_xin_hle[i].guest_pkt || !s_xin_hle[i].guest_pkt_ms) {
        if (s_xin_hle[i].stale_said == 1) {
            log_msg(LOG_WARN, "XINPUT", "port %u: the game's USB pad reports move again",
                    s_xin_hle[i].port);
            s_xin_hle[i].stale_said = 2;
        }
        s_xin_hle[i].guest_pkt = gp;
        s_xin_hle[i].guest_pkt_ms = now;
    } else if (!s_xin_hle[i].stale_said && s_xin_hle[i].host_ms
               && (int32_t)(s_xin_hle[i].host_ms - s_xin_hle[i].guest_pkt_ms) > 0
               && now - s_xin_hle[i].host_ms > 500u) {
        /* the Switch pad changed over 500 ms ago and the guest's packet
         * number has not moved since (a live pipe delivers within ~10 ms) */
        s_xin_hle[i].stale_said = 1;
        log_msg(LOG_WARN, "XINPUT", "port %u: the game's USB pad reports stopped %u ms ago "
                "(packet %u); serving the Switch pad directly", s_xin_hle[i].port,
                now - s_xin_hle[i].guest_pkt_ms, gp);
    }
    if (memcmp(s_xin_hle[i].last, rep + 2, 18) || !s_xin_hle[i].pkt) {
        memcpy(s_xin_hle[i].last, rep + 2, 18);
        s_xin_hle[i].pkt++;
        s_xin_hle[i].host_ms = now ? now : 1;
    }
    ST32(st, s_xin_hle[i].pkt);
    for (k = 0; k < 18; k++)
        ST8(st + 4 + k, rep[2 + k]);
}

void sub_0022594C(void)                 /* XInputOpen */
{
    uint32_t ra = MEM32(g_esp), type = MEM32(g_esp + 4), port = MEM32(g_esp + 8),
             slot = MEM32(g_esp + 12), poll = MEM32(g_esp + 16);
    sub_0022594C_gen();
    xin_hle_open(g_eax, port);
    if (xin_on())
        XIN_LOG("[XINPUT] XInputOpen(type %08X, port %u, slot %u, polling %08X) -> handle %08X (from %08X, %lu ms)\n",
                type, port, slot, poll, g_eax, ra, (unsigned long)GetTickCount());
}

void sub_002259A2(void)                 /* XInputClose */
{
    uint32_t ra = MEM32(g_esp), h = MEM32(g_esp + 4);
    sub_002259A2_gen();
    xin_hle_close(h);
    if (xin_on())
        XIN_LOG("[XINPUT] XInputClose(%08X) (from %08X, %lu ms)\n", h, ra,
                (unsigned long)GetTickCount());
}

void sub_002259AE(void)                 /* XInputGetCapabilities */
{
    uint32_t ra = MEM32(g_esp), h = MEM32(g_esp + 4), caps = MEM32(g_esp + 8);
    sub_002259AE_gen();
    if (xin_on())
        XIN_LOG("[XINPUT] XInputGetCapabilities(%08X) -> %u subtype %02X (from %08X, %lu ms)\n", h,
                g_eax, caps && g_eax == 0 ? MEM8(caps) : 0, ra, (unsigned long)GetTickCount());
}

/* Every call while a previous feedback is still pending, and the first 40:
 * a rumble that never completes leaves dwStatus at 997 and its event unset. */
void sub_00225BF8(void)                 /* XInputSetState */
{
    static unsigned calls;
    uint32_t ra = MEM32(g_esp), h = MEM32(g_esp + 4), fb = MEM32(g_esp + 8);
    uint32_t before = fb ? MEM32(fb) : 0;
    sub_00225BF8_gen();
    calls++;
    if (xin_on() && (calls <= 40 || before == 997))
        XIN_LOG("[XINPUT] XInputSetState(%08X, fb %08X: status %u -> %u, event %08X, motors %04X %04X) -> %u "
                "(call %u, from %08X, %lu ms)\n", h, fb, before, fb ? MEM32(fb) : 0,
                fb ? MEM32(fb + 4) : 0, fb ? MEM16(fb + 66) : 0, fb ? MEM16(fb + 68) : 0, g_eax,
                calls, ra, (unsigned long)GetTickCount());
}

void sub_00225C74(void)                 /* XGetDeviceChanges */
{
    uint32_t ra = MEM32(g_esp), type = MEM32(g_esp + 4), pins = MEM32(g_esp + 8),
             prem = MEM32(g_esp + 12);
    sub_00225C74_gen();
    if (xin_on()) {
        uint32_t ins = pins ? MEM32(pins) : 0, rem = prem ? MEM32(prem) : 0;
        if (g_eax || ins || rem)
            XIN_LOG("[XINPUT] XGetDeviceChanges(type %08X) -> %u, insertions %08X removals %08X (from %08X, %lu ms)\n",
                    type, g_eax, ins, rem, ra, (unsigned long)GetTickCount());
    }
}

void sub_002258DF(void)                 /* XGetDevices */
{
    static uint32_t last_type, last_ret = 0xFFFFFFFFu;
    uint32_t ra = MEM32(g_esp), type = MEM32(g_esp + 4);
    sub_002258DF_gen();
    if (xin_on() && (type != last_type || g_eax != last_ret)) {
        last_type = type;
        last_ret = g_eax;
        XIN_LOG("[XINPUT] XGetDevices(type %08X) -> %08X (from %08X, %lu ms)\n", type, g_eax, ra,
                (unsigned long)GetTickCount());
    }
}

void sub_00225B8C(void)                 /* XInputGetState */
{
    static struct { uint32_t h, ra, n, ret; uint8_t pad[10]; } s[8];
    static unsigned long last_sum;
    uint32_t ra = MEM32(g_esp), h = MEM32(g_esp + 4), st = MEM32(g_esp + 8);
    unsigned long now;
    int i;
    sub_00225B8C_gen();
    if (g_eax == 0)
        xin_hle_state(h, st);
    {
        /* Always on, at warn: the controls stopping mid-match (twenty-second
         * boot) shows here as the game getting errors back from its pad
         * (0x48F = no device) for over a second. Silence from this while the
         * controls are dead means the game still reads the pad fine, i.e.
         * the reports carry no presses (host side: [PAD] with
         * RECOMP_PAD_LOG=1). */
        static uint32_t bad_since, bad_ret, said;
        uint32_t t = GetTickCount();
        if (g_eax != 0) {
            if (!bad_since) { bad_since = t ? t : 1; bad_ret = g_eax; }
            else if (!said && t - bad_since > 1000u) {
                said = 1;
                log_msg(LOG_WARN, "XINPUT", "XInputGetState(%08X) has failed for %u ms (-> %u, from %08X)",
                        h, t - bad_since, bad_ret, ra);
            }
        } else if (bad_since) {
            if (said)
                log_msg(LOG_WARN, "XINPUT", "XInputGetState works again after %u ms", t - bad_since);
            bad_since = said = 0;
        }
    }
    if (!xin_on())
        return;
    for (i = 0; i < 8 && s[i].h && s[i].h != h; i++)
        ;
    if (i < 8) {
        /* XINPUT_STATE: dwPacketNumber, then wButtons, bAnalogButtons[8]
         * (A B X Y Black White LT RT) and the four thumb SHORTs. A line per
         * change of the buttons (the sticks are printed, not compared). */
        uint8_t pad[10] = { 0 };
        int16_t th[4] = { 0 };
        if (g_eax == 0 && st) {
            for (int k = 0; k < 10; k++)
                pad[k] = MEM8(st + 4 + k);
            for (int k = 0; k < 4; k++)
                th[k] = (int16_t)(MEM8(st + 14 + 2 * k) | MEM8(st + 15 + 2 * k) << 8);
        }
        if (!s[i].h || s[i].ret != g_eax || memcmp(s[i].pad, pad, 10) || s[i].ra != ra)
            XIN_LOG("[XINPUT] XInputGetState(%08X) -> %u packet %u buttons %02X%02X analog %02X %02X %02X %02X"
                    " black %02X white %02X LT %02X RT %02X sticks %d,%d %d,%d (from %08X)\n",
                    h, g_eax, g_eax == 0 && st ? MEM32(st) : 0, pad[1], pad[0], pad[2], pad[3],
                    pad[4], pad[5], pad[6], pad[7], pad[8], pad[9], th[0], th[1], th[2], th[3], ra);
        s[i].h = h;
        s[i].ra = ra;
        s[i].ret = g_eax;
        memcpy(s[i].pad, pad, 10);
        s[i].n++;
    }
    now = (unsigned long)GetTickCount();
    if (now - last_sum >= 5000) {
        char line[300], *p = line;
        p += snprintf(p, sizeof line, "[XINPUT] GetState in the last 5 s:");
        for (i = 0; i < 8 && s[i].h; i++) {
            p += snprintf(p, sizeof line - (size_t)(p - line), " handle %08X x%u (from %08X, last %u)",
                          s[i].h, s[i].n, s[i].ra, s[i].ret);
            s[i].n = 0;
        }
        if (last_sum)
            XIN_LOG("%s\n", line);
        last_sum = now;
    }
}

/* The calling guest thread's call chain, best effort: words on its stack that
 * point just past a call instruction in the title's code. Used by the
 * indirect-call failure report (recomp_manual.c). */
void nbasv2_LogGuestChain(const char *tag)
{
    char buf[512];
    size_t len = 0;
    uint32_t sp = g_esp, a;
    int found = 0;
    buf[0] = 0;
    for (a = sp; a < sp + 0x800 && found < 16; a += 4) {
        uint32_t v = MEM32(a);
        if (v < 0x00011006u || !RECOMP_ICALL_IS_CODE(v))
            continue;
        if (MEM8(v - 5) == 0xE8 || MEM8(v - 2) == 0xFF || MEM8(v - 3) == 0xFF || MEM8(v - 6) == 0xFF) {
            int w = snprintf(buf + len, sizeof buf - len, " %08X", v);
            if (w < 0 || (size_t)w >= sizeof buf - len)
                break;
            len += (size_t)w;
            found++;
        }
    }
    log_msg(LOG_WARN, tag, "  guest call chain (esp %08X):%s", sp, buf);
}

/*
 * sub_0019FB90 - the game camera's projection setup (thiscall, ecx = camera,
 * four stack args, ret 0x10): the only caller of D3DXMatrixPerspectiveFovLH
 * (sub_001CF043, a 16-instruction match of SSX 3's 0x0024EA13). It asks
 * for aspect 1.0 and shapes the matrix itself:
 *   m00 (cam+0x40) *= cam+0x140, m11 (cam+0x54) *= cam+0x144 * arg2,
 * then builds its culling planes from the same field of view: the half-angles
 * atan(-t * cam+0x178) and atan(t * cam+0x17C) (left / right) and
 * atan(t * cam+0x180 / arg2), atan(-t * cam+0x184 / arg2) (top / bottom),
 * stored as (tan, cos) pairs at cam+0x158..0x174.
 *
 * Widescreen (RECOMP_WIDESCREEN, main.c -> RECOMP_ASPECT): for this one call
 * the horizontal factors are made 4:3 / aspect narrower -- m00 smaller (a
 * wider view: players and court keep their shape) and the left / right
 * culling planes wider by the same amount (nothing culled at the new edges)
 * -- and put back afterwards. Everything else that reads cam+0x140 keeps the
 * 4:3 value: the renderer narrows 2D into the 4:3 middle by exactly that
 * factor (vkr.c squeeze2d), so anything the game projects to the screen
 * itself (markers over players) still lines up with the 3D.
 * [PROJ]: the factors of the first 8 cameras seen.
 */
extern void sub_0019FB90_gen(void);
extern float nbasv2_Aspect(void);

static float cam_f(uint32_t a)
{
    uint32_t b = MEM32(a);
    float f;
    memcpy(&f, &b, 4);
    return f;
}

static void cam_set(uint32_t a, float f)
{
    uint32_t b;
    memcpy(&b, &f, 4);
    ST32(a, b);
}

void sub_0019FB90(void)
{
    uint32_t cam = g_ecx;
    float k = (4.0f / 3.0f) / nbasv2_Aspect();
    float k140, k178, k17c;
    /* A camera set up from uninitialised memory (twenty-fifth boot: 818BB800
     * with fov / arg2 -1.7e38, zn / zf NaN, from 0x001A03EC re-calling with
     * its stored arguments) is neither logged nor widened: the original runs
     * on it as it is. */
    float fov = cam_f(g_esp + 4), a2f = cam_f(g_esp + 8), znf = cam_f(g_esp + 12), zff = cam_f(g_esp + 16);
    if (!isfinite(fov) || !isfinite(a2f) || !isfinite(znf) || !isfinite(zff)
        || fov <= 0.0f || fov >= 180.0f || a2f <= 0.0f) {
        sub_0019FB90_gen();
        return;
    }
    {
        /* Logged when a camera's arguments change, not at its first call:
         * that is the constructor's, with every value still 0 (twenty-second
         * boot: "fov arg 0.000 ... x 1.0000" for every camera). Up to 4 lines
         * per camera, 16 cameras. */
        static struct { uint32_t cam, a1, a2, n; } seen[16];
        uint32_t a1 = MEM32(g_esp + 4), a2 = MEM32(g_esp + 8);
        int i;
        for (i = 0; i < 16 && seen[i].cam && seen[i].cam != cam; i++)
            ;
        if (i < 16 && cam >= 0x10000u && (a1 || a2) && seen[i].n < 4
            && (!seen[i].cam || seen[i].a1 != a1 || seen[i].a2 != a2)) {
            seen[i].cam = cam;
            seen[i].a1 = a1;
            seen[i].a2 = a2;
            seen[i].n++;
            log_msg(LOG_WARN, "PROJ", "camera %08X: fov arg %.3f, arg2 %.3f, zn %.2f zf %.1f | x %.4f y %.4f |"
                    " cull %.4f %.4f %.4f %.4f | widened x%.3f (from %08X)",
                    cam, cam_f(g_esp + 4), cam_f(g_esp + 8), cam_f(g_esp + 12), cam_f(g_esp + 16),
                    cam_f(cam + 0x140), cam_f(cam + 0x144), cam_f(cam + 0x178), cam_f(cam + 0x17C),
                    cam_f(cam + 0x180), cam_f(cam + 0x184), 1.0f / k, MEM32(g_esp));
        }
    }
    if (k > 0.99f || cam < 0x10000u) {
        sub_0019FB90_gen();
        return;
    }
    k140 = cam_f(cam + 0x140);
    k178 = cam_f(cam + 0x178);
    k17c = cam_f(cam + 0x17C);
    cam_set(cam + 0x140, k140 * k);
    cam_set(cam + 0x178, k178 / k);
    cam_set(cam + 0x17C, k17c / k);
    sub_0019FB90_gen();
    cam_set(cam + 0x140, k140);
    cam_set(cam + 0x178, k178);
    cam_set(cam + 0x17C, k17c);
}

/* sub_00164710: the display-settings constructor (thiscall, ecx = the
 * singleton 0x002DDC74, no arguments, returns it in eax; run once from
 * sub_00164810, the accessor the game calls ~3000 times). Besides the region
 * check (main.c, RECOMP_AV_REGION) it fills in 640.0 / 576.0 (screen), 0.5,
 * 4000.0, and the frame rate twice: +0x24 = 50 (int) and +0x28 = 50.0f.
 * Those two are the game's only notion of time: ~285 reads of +0x24 turn
 * seconds into frame counts (fild [cfg+0x24]; fmul secs; cvttss2si) and ~640
 * of +0x28 turn per-second rates into per-frame steps, some as
 * +0x28 * (1/60) -- a PAL correction against the NTSC original's 60.
 *
 * NBASV2NX_60HZ=1 (main.c also defaults RECOMP_VBLANK_HZ to 60 then): after
 * the constructor, both fields read 60, so the game counts 60 frames a second
 * at the vblank the presenter paces at 60 Hz. Opt-in: hard-coded 50s
 * elsewhere were not all audited (0.02f at 0x0022BD78 is a unit scale, not a
 * timestep; the 50.0f immediates are not checked).
 *
 * NBASV2NX_60HZ=auto: 60 where the Switch keeps up, 30 where it does not.
 * Below 60 FPS a frame-counted game runs slow (twenty-seventh boot: matches at
 * 35-40 FPS = 60-65% speed). The pacer (nv2a_flip_hook, executor thread)
 * measures each frame; frames that average over 18.5 ms for ~1 s switch to
 * 30: flips capped at 30 (nv2a_set_flip_hz) and the setting made 30, so every
 * frame is a 30th of a second of game. At 30, frames whose work (interval
 * minus the pacer's sleep) averages under 13 ms for ~3 s switch back to 60.
 * Not within 2 s of the last switch; a load (a flip over 250 ms apart) starts
 * the measurement again. The setting is written on the game thread, in the
 * accessor (sub_00164810), which every one of its reads goes through. A
 * duration the game converted to frames before a switch keeps its frame
 * count once (e.g. an animation started at 60 runs at half speed to its end).
 * Twenty-eighth boot: matches at the 30 cap with the setting at 30 played at
 * half speed -- the setting does not scale the game's per-frame step, so
 * neither mode is real speed; both are off by default (env.txt). */
extern void sub_00164710_gen(void);
extern void sub_00164810_gen(void);
extern void (*nv2a_flip_hook)(double interval_s, double slept_s);
extern void nv2a_set_flip_hz(double hz);

static volatile int s_fps_want;        /* 0 = the setting is left alone */
static int s_fps_have;                  /* what the setting holds (game thread) */

static void fps_governor(double interval, double slept)
{
    static double ema_iv, ema_work, last_switch;
    static int over, under, n;
    static LARGE_INTEGER freq;
    LARGE_INTEGER t;
    double now, work = interval - slept;
    if (!freq.QuadPart)
        QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t);
    now = (double)t.QuadPart / (double)freq.QuadPart;
    if (interval > 0.25 || interval <= 0.0) {     /* a load: measure again */
        ema_iv = ema_work = 0.0;
        over = under = 0;
        return;
    }
    ema_iv = ema_iv > 0.0 ? ema_iv * 0.9 + interval * 0.1 : interval;
    ema_work = ema_work > 0.0 ? ema_work * 0.9 + work * 0.1 : work;
    if (now - last_switch < 2.0)
        return;
    if (s_fps_want == 60) {
        over = ema_iv > 0.0185 ? over + 1 : 0;
        if (over >= 45) {                          /* ~1 s at 40 FPS */
            nv2a_set_flip_hz(30.0);
            s_fps_want = 30;
            if (n++ < 40)
                log_msg(LOG_INFO, "60HZ", "30 FPS (frames took %.1f ms)", ema_iv * 1000.0);
            last_switch = now;
            over = under = 0;
        }
    } else if (s_fps_want == 30) {
        under = ema_work < 0.013 ? under + 1 : 0;
        if (under >= 90) {                         /* 3 s at 30 FPS */
            nv2a_set_flip_hz(60.0);
            s_fps_want = 60;
            if (n++ < 40)
                log_msg(LOG_INFO, "60HZ", "60 FPS (frames' work %.1f ms)", ema_work * 1000.0);
            last_switch = now;
            over = under = 0;
            ema_iv = 0.0;
        }
    }
}

void sub_00164710(void)
{
    uint32_t cfg = g_ecx;
    const char *e = getenv("NBASV2NX_60HZ");
    sub_00164710_gen();
    if (e && (e[0] == '1' || e[0] == 'a') && cfg >= 0x10000u && MEM32(cfg + 0x24) == 50) {
        ST32(cfg + 0x24, 60);
        cam_set(cfg + 0x28, 60.0f);
        s_fps_have = 60;
        log_msg(LOG_INFO, "60HZ", "display settings %08X: frame rate 50 -> 60 (NBASV2NX_60HZ=%s)", cfg, e);
        if (e[0] == 'a') {
            s_fps_want = 60;
            nv2a_flip_hook = fps_governor;
        }
    }
}

/* sub_00164810: the display-settings accessor (no arguments; returns the
 * singleton 0x002DDC74 in eax, constructing it the first time). Wrapped for
 * NBASV2NX_60HZ=auto only: puts the governor's frame rate (above) into the
 * setting, on the game thread, before the caller reads it. */
void sub_00164810(void)
{
    int want;
    sub_00164810_gen();
    want = s_fps_want;
    if (want && want != s_fps_have) {
        uint32_t cfg = g_eax;
        if (cfg >= 0x10000u) {
            ST32(cfg + 0x24, (uint32_t)want);
            cam_set(cfg + 0x28, (float)want);
        }
        s_fps_have = want;
    }
}

/*
 * sub_000C7590 - frontend sprite object: set its image from a shape's sprite
 * table. thiscall (ecx = the sprite object), four stack arguments, ret 0x10:
 * [esp+4] a pack handle, [esp+8] the shape set (sub_0014E800(a0, a1) finds
 * the SHPX), [esp+0xC] the shape index in it, [esp+0x10] the sprite index in
 * the shape's 0x7C table. The button sheet is shape 0 of fe\xacommon.bin's
 * SHPX; its sprites: 0 A, 1 B, 2 X, 3 Y, 4 White, 5 Black, 6 Start, 7 Back,
 * 8 D-pad, 9 / 10 sticks, 11 / 12 triggers, 13-16 arrows, 17 / 18 PRESS L/R.
 * The button widget (sub_000C8BD0) calls it with set 1, shape 0 and the
 * sprite from its layout tag 9 (0 A, 1 B, 2 White, 3 Y, 4 Start, 5 X).
 * sub_000C73E0 - the same with a shape pointer, taking that shape's first
 * sprite. thiscall, [esp+4] the shape set, [esp+8] the shape index.
 *
 * NBASV2NX_ICON_TRACE=1 (off by default): each distinct call (return
 * address, arguments, the first code addresses on the guest stack) is logged
 * once as [ICONSPR], 400 lines at most, numbered in call order. The thirty-
 * fourth boot's trace named the Controls screen's button icons (#1951-#1978:
 * sub_000C8860 from 0x000CA320..0x000CBB32); see sub_000C8860 below. Both
 * run the original. ("set" in the lines is the SHPX index in the pack: the
 * button sheet is set 1; set 2 shape 0 in fe\xacommon.bin is a slider bar.)
 */
extern void sub_000C7590_gen(void);
extern void sub_000C73E0_gen(void);

static int icon_trace_on(void)
{
    static int v = -1;
    if (v < 0) {
        const char *e = getenv("NBASV2NX_ICON_TRACE");
        v = e && e[0] == '1';
    }
    return v;
}

static void icon_trace(const char *fn, uint32_t a1, uint32_t a2, uint32_t a3, int nargs)
{
    enum { MAXKEY = 512, MAXLINES = 400 };
    static uint32_t keys[MAXKEY][6];
    static int nkeys, lines;
    static unsigned long calls;
    uint32_t ret = MEM32(g_esp), code[6] = {0};
    int nc = 0, i, k;
    calls++;
    if (lines >= MAXLINES)
        return;
    /* code addresses further up the guest stack: the callers' callers */
    for (i = 4 + 4 * nargs; i < 0x600 && nc < 6; i += 4) {
        uint32_t w = MEM32(g_esp + (uint32_t)i);
        if (w >= 0x00011000u && w < 0x001FF210u && w != ret)
            code[nc++] = w;
    }
    for (k = 0; k < nkeys; k++)
        if (keys[k][0] == ret && keys[k][1] == a1 && keys[k][2] == a2 && keys[k][3] == a3
            && keys[k][4] == code[0] && keys[k][5] == code[1])
            return;
    if (nkeys < MAXKEY) {
        keys[nkeys][0] = ret; keys[nkeys][1] = a1; keys[nkeys][2] = a2;
        keys[nkeys][3] = a3; keys[nkeys][4] = code[0]; keys[nkeys][5] = code[1];
        nkeys++;
    }
    lines++;
    fprintf(stderr, "[ICONSPR] #%lu %s from %08X set %X shape %X sprite %d obj %08X | stack %08X %08X %08X %08X %08X %08X\n",
            calls, fn, ret, a1, a2, (int)a3, g_ecx, code[0], code[1], code[2], code[3], code[4], code[5]);
}

/*
 * In-game prompts that hard-code Xbox B (shoot) as their icon: sub_000C8D70
 * (one caller, sub_0012B0C0: icon, then text 0x592F -- the Training /
 * in-game "press 2 turbos + B" Gamebreaker prompt) and sub_000C9090 (icon,
 * then text built at run time; callers sub_000C94D0, 0x0012ADF1, 0x00132281,
 * all in-game). Both ask for set 0 shape 5 sprite 1. In play the pad is by
 * position, so shoot is Switch A, but the sheet reads B there (the menus'
 * A / B, button_icons.c): for calls returning into those two functions only,
 * sprites 0 and 1 are exchanged and the prompt reads A. Trace 2026-11-30
 * ([ICONSPR] #598, #3001-#3003, NBASV2NX_ICON_TRACE=1); the menu bar
 * (0x000CEC8F / 0x000CECFF) and sub_000C8860's other callers are not
 * touched. Same switch as the Controls screen's swap below.
 */
extern int nbasv2_icons_controls_ab_swap;

void sub_000C7590(void)
{
    uint32_t ret = MEM32(g_esp), sprite = MEM32(g_esp + 16);
    if (icon_trace_on())
        icon_trace("C7590", MEM32(g_esp + 8), MEM32(g_esp + 12), sprite, 4);
    if (nbasv2_icons_controls_ab_swap && (ret == 0x000C8DACu || ret == 0x000C90CCu) && sprite <= 1)
        ST32(g_esp + 16, sprite ^ 1u);
    sub_000C7590_gen();
}

void sub_000C73E0(void)
{
    if (icon_trace_on())
        icon_trace("C73E0", MEM32(g_esp + 4), MEM32(g_esp + 8), 0, 2);
    sub_000C73E0_gen();
}

/*
 * sub_000C8860 - button icon: set a sprite object's image to button-sheet
 * sprite N (sub_000C7590 with pack 0, set 1, shape 0, N). thiscall, ecx =
 * the sprite object, [esp+4] = N, ret 4.
 *
 * The button sheet carries the menus' A / B reading (A icon = A: Select),
 * one sheet for every screen. The Controls screen (Options / pause "Controller
 * Layout": class built by sub_000CBB50; its methods sub_000CA320 (per-config /
 * per-page row icons and text), sub_000CA690, sub_000CA820, sub_000CADF0,
 * sub_000CB110 span 0x000CA320..0x000CBB32) shows each row's Xbox button, and
 * in a match the pad is by position (Xbox B = Switch A = shoot / block, Xbox
 * A = Switch B = pass / change players) -- so for calls from that range only,
 * sprite 0 (A) and 1 (B) are exchanged: Offense reads A = Shoot, B = Pass. The
 * Pro Controller picture's callouts already land by position (button_icons.c).
 * Thirty-fourth boot [ICONSPR] #1951-#1978; the other callers (sub_000CDBA0,
 * sub_000CDF60, sub_000E7570) are other screens and stay as they are. Only
 * with the menus' sheet (nbasv2_icons_controls_ab_swap: icons on, menu A/B,
 * not PS2_CONTROLS / ICONS_MENU_AB=0; NBASV2NX_CONTROLS_AB=0 off).
 */
extern void sub_000C8860_gen(void);
extern int nbasv2_icons_controls_ab_swap;

/* Street School's command prompts ("press 2 turbos +" and the button, "tap",
 * "press any turbo +", ...): sub_0012C460 and sub_0012DDC0 turn the lesson's
 * action into a sprite with sub_001289C0 (by the player's Config A / B / C)
 * and pass it here from these three calls -- its only callers. In play the
 * pad is by position, so Xbox B (shoot) is Switch A and Xbox A (pass) is
 * Switch B: A and B are exchanged as on the Controls screen, and the
 * Gamebreaker lesson reads "press 2 turbos + A" (2026-11-30: it read B). */
static int street_school_prompt(uint32_t ret)
{
    return ret == 0x0012C618u || ret == 0x0012DFBCu || ret == 0x0012E168u;
}

void sub_000C8860(void)
{
    uint32_t ret = MEM32(g_esp), n = MEM32(g_esp + 4);
    if (nbasv2_icons_controls_ab_swap && n <= 1
        && ((ret >= 0x000CA320u && ret < 0x000CBB32u) || street_school_prompt(ret)))
        ST32(g_esp + 4, n ^ 1u);
    sub_000C8860_gen();
}

/*
 * D3D's pushbuffer kick (XDK 5233 D3D section): sub_002055F0 (the bare flush,
 * from sub_00205820 MakeSpace and sub_00209F30), sub_00205620 (KickOff: flush,
 * then DMA_PUT = [dev] or [dev+0x358] & 0x0FFFFFFF at [[dev+0x17C0]+0x40]) and
 * sub_00205700 (the same, then wait until idle: sub_00200800 until 0). The
 * flush is `sfence; [regs+0x100410] |= 0x10000; spin until bit 16 clears`
 * (regs = [[0x20FCE8]+0x17C8], the NV2A's PFB): the write-combine flush of
 * the pushbuffer before PUT moves.
 *
 * Nothing clears that bit but the toolkit's ACK thread (xbox_memory_layout.c
 * nv2a_reg_ack_thread), which polls every 20 us -- and sleeps 1 ms at a time
 * once kicks are more than 2 ms apart. Release-prep match log: 2 of 4 [HOTPC]
 * GAME stack samples were in the KickOff spin (lr ~sub_00205620), its loop
 * head passed 20419 yields to the next site's 113, GAME at 95% guest code,
 * 41-48 FPS. The handshake carries no data, so it is answered here: a full
 * barrier (what sfence + the round trip gave: the pushbuffer words are
 * visible to the executor thread before the PUT store) and no spin. The bit
 * is never set, so the ACK thread has nothing to race with.
 * NBASV2NX_KICK_SPIN=1 runs the originals. All three: no stack arguments,
 * plain ret; sub_00205620 / sub_00205700 are thiscall (ecx = the device).
 */
extern void sub_002055F0_gen(void);
extern void sub_00205620_gen(void);
extern void sub_00205700_gen(void);
extern void sub_00200800(void);

static int kick_spin(void)
{
    static int v = -1;
    if (v < 0) {
        const char *e = getenv("NBASV2NX_KICK_SPIN");
        v = e && e[0] == '1';
    }
    return v;
}

static void kick_flush(void)
{
#if defined(_MSC_VER)
    MemoryBarrier();
#else
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
    g_eax = MEM32(MEM32(0x20FCE8) + 0x17C8);              /* as the original leaves them */
    g_ecx = MEM32(g_eax + 0x100410) | 0x10000u;
}

void sub_002055F0(void)
{
    if (kick_spin()) { sub_002055F0_gen(); return; }
    kick_flush();
    g_esp += 4;
}

/* The path taken when [dev+8] & 0x2000 (no flush there) and the wait-for-idle
 * one ([0x20F840] != 0; nothing in the XBE writes it) run the original. */
void sub_00205620(void)
{
    uint32_t dev = g_ecx, fl, put;
    if (kick_spin() || dev < 0x10000u || MEM32(0x20F840) != 0) { sub_00205620_gen(); return; }
    fl = MEM32(dev + 8);
    if (fl & 0x2000u) { sub_00205620_gen(); return; }
    put = ((fl & 4u) ? MEM32(dev + 0x358) : MEM32(dev)) & 0x0FFFFFFFu;
    kick_flush();
    ST32(MEM32(dev + 0x17C0) + 0x40, put);
    g_eax = 0;                                              /* [0x20F840] */
    g_ecx = dev;
    g_edx = put;
    g_esp += 4;
}

void sub_00205700(void)
{
    uint32_t dev = g_ecx, fl, put;
    if (kick_spin() || dev < 0x10000u) { sub_00205700_gen(); return; }
    fl = MEM32(dev + 8);
    if (!(fl & 0x2000u)) {
        put = ((fl & 4u) ? MEM32(dev + 0x358) : MEM32(dev)) & 0x0FFFFFFFu;
        kick_flush();
        ST32(MEM32(dev + 0x17C0) + 0x40, put);
        g_edx = put;
        do {                                                /* until idle, as the original */
            RECOMP_LOOP_YIELD();
            PUSH32(g_esp, 0x00205765u);
            sub_00200800();
        } while (g_eax != 0);
    } else
        g_edx = fl & 4u ? MEM32(dev + 0x358) : MEM32(dev);
    g_ecx = dev;
    g_esp += 4;
}

/*
 * Main-loop split ([SPLIT], NBASV2NX_SPLIT_STATS=1, or with NBASV2NX_CPU_STATS=1)
 * and the phase the guest profiler (guest_prof.c, NBASV2NX_GUEST_PROF) tags
 * its samples with.
 *
 * The app's loop sub_00181EB0 (thiscall on the app at 0x2EA25C, from main
 * sub_001589C0 via sub_001589E0 / sub_001826E0; it never returns) walks the
 * task list at app+0x0C..+0x10 and calls each task's vtable +0x14 (its tick;
 * +0x10 once first), then makes seven fixed calls every pass:
 *   sub_00166ED0, sub_001708B0, sub_001A6F90(0), sub_00156720 (the pad read,
 *   sub_001AA5F0), sub_00155E20, sub_0009CF70, sub_000802C0
 * and jumps back. Unlike SSX 3 there is no fixed-step update / render pair, so
 * the split is "tasks" (the end of sub_000802C0 to the start of
 * sub_00166ED0: every task tick, rendering and any vblank / GPU wait in them)
 * against each of the seven. sub_001A6F90 and sub_0009CF70 have other callers;
 * only the calls returning into the loop (0x00181F47, 0x00181F68) count.
 *
 * Counted only in a game: [0x2C4104] is the game-session object (set by its
 * constructor at 0x0003ABA5, cleared by its teardown at 0x0003B423). Once a
 * second, a [SPLIT] line (plain fprintf: kept at any RECOMP_LOG_LEVEL).
 * All seven hooks are wrappers (cdecl / thiscall as the original; the _gen
 * body does the call and the return, the wrapper only reads the clock).
 */
volatile int g_nbasv2_prof_phase;               /* 0 other, 1 tasks, 2 the seven calls */
extern void nbasv2_GuestProfGameThread(void);

int nbasv2_InMatch(void)
{
    return MEM32(0x002C4104u) != 0;
}

#define SPLIT_N 7
static const uint32_t s_split_va[SPLIT_N] = {
    0x00166ED0u, 0x001708B0u, 0x001A6F90u, 0x00156720u, 0x00155E20u, 0x0009CF70u, 0x000802C0u
};
static struct {
    int on;                               /* -1 unread */
    LONGLONG freq, t0;                    /* QPC ticks; t0 = start of this second, 0 = not counting */
    LONGLONG task_start;                  /* end of the last sub_000802C0, 0 = none */
    LONGLONG task, task_max, pass_max, post[SPLIT_N];
    unsigned npass;
} s_split = { -1 };

static LONGLONG split_now(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

static int split_on(void)
{
    if (s_split.on < 0) {
        const char *e = getenv("NBASV2NX_SPLIT_STATS");
        const char *c = getenv("NBASV2NX_CPU_STATS");
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        s_split.freq = f.QuadPart > 0 ? f.QuadPart : 1;
        s_split.on = e ? (*e && *e != '0') : (c && *c && *c != '0');
    }
    return s_split.on;
}

static void split_clear(LONGLONG now)
{
    memset(s_split.post, 0, sizeof s_split.post);
    s_split.task = s_split.task_max = s_split.pass_max = 0;
    s_split.npass = 0;
    s_split.t0 = now;
}

/* One of the seven, timed when it returns into the loop. */
static void split_call(int i, void (*gen)(void), uint32_t want_ret)
{
    LONGLONG t;
    if (split_on() <= 0 || !s_split.t0 || (want_ret && MEM32(g_esp) != want_ret)) {
        gen();
        return;
    }
    t = split_now();
    gen();
    s_split.post[i] += split_now() - t;
}

static void split_report(LONGLONG now)
{
    double ms = 1000.0 / (double)s_split.freq, wall = (double)(now - s_split.t0) * ms, post = 0.0;
    unsigned n = s_split.npass ? s_split.npass : 1;
    int i;
    char buf[400];
    int len = 0;
    for (i = 0; i < SPLIT_N; i++) {
        post += (double)s_split.post[i] * ms;
        len += snprintf(buf + len, sizeof buf - (size_t)len, " %X %.2f", (unsigned)s_split_va[i],
                        (double)s_split.post[i] * ms / n);
    }
    fprintf(stderr, "[SPLIT] %.2f s in a game: %u passes, per pass %.1f ms (max %.1f): tasks %.1f (max %.1f), "
            "the seven %.2f ms; ms/s tasks %.0f, seven %.0f; per pass:%s\n",
            wall / 1000.0, s_split.npass, wall / n, (double)s_split.pass_max * ms,
            (double)s_split.task * ms / n, (double)s_split.task_max * ms, post / n,
            (double)s_split.task * ms * 1000.0 / wall, post * 1000.0 / wall, buf);
    fflush(stderr);
    split_clear(now);
}

extern void sub_00166ED0_gen(void);
extern void sub_001708B0_gen(void);
extern void sub_001A6F90_gen(void);
extern void sub_00156720_gen(void);
extern void sub_00155E20_gen(void);
extern void sub_0009CF70_gen(void);
extern void sub_000802C0_gen(void);

/* First of the seven: the tasks phase of this pass ends here. */
void sub_00166ED0(void)
{
    if (split_on() > 0 && s_split.t0 && s_split.task_start) {
        LONGLONG d = split_now() - s_split.task_start;
        s_split.task += d;
        if (d > s_split.task_max)
            s_split.task_max = d;
    }
    g_nbasv2_prof_phase = 2;
    split_call(0, sub_00166ED0_gen, 0);
}

void sub_001708B0(void) { split_call(1, sub_001708B0_gen, 0); }
void sub_001A6F90(void) { split_call(2, sub_001A6F90_gen, 0x00181F47u); }
void sub_00156720(void) { split_call(3, sub_00156720_gen, 0); }
void sub_00155E20(void) { split_call(4, sub_00155E20_gen, 0); }
void sub_0009CF70(void) { split_call(5, sub_0009CF70_gen, 0x00181F68u); }

/* Last of the seven: a pass ends, the next pass's tasks start. */
void sub_000802C0(void)
{
    LONGLONG now;
    nbasv2_GuestProfGameThread();
    split_call(6, sub_000802C0_gen, 0);
    g_nbasv2_prof_phase = 1;
    if (split_on() <= 0)
        return;
    now = split_now();
    if (!nbasv2_InMatch()) {
        s_split.t0 = s_split.task_start = 0;
        return;
    }
    if (!s_split.t0 || now - s_split.task_start > s_split.freq) {
        /* first pass in a game, or after a load stall: start afresh */
        split_clear(now);
        s_split.task_start = now;
        return;
    }
    if (now - s_split.task_start > s_split.pass_max)
        s_split.pass_max = now - s_split.task_start;
    s_split.npass++;
    s_split.task_start = now;
    if (now - s_split.t0 >= s_split.freq)
        split_report(now);
}
