/**
 * Manual function overrides and ICALL diagnostics
 *
 * This file provides:
 *   - recomp_lookup_manual()  : intercept specific Xbox VAs with hand-written code
 *   - recomp_icall_fail_log() : log when an indirect call target can't be resolved
 *   - ICALL trace ring buffer  : globals used by the RECOMP_ICALL macro
 *
 * The recomp pipeline generates an auto-dispatch table (recomp_lookup) that
 * resolves most function addresses. recomp_lookup_manual() is called FIRST,
 * giving you a chance to override any function with a custom implementation.
 *
 * Common reasons to add manual overrides:
 *   - Trace a function to understand call flow (wrap the generated version)
 *   - Fix a function the lifter translated incorrectly
 *   - Stub out a function that crashes (return early, set eax to a safe value)
 *   - Redirect a function to a native implementation (e.g., skip CRT init)
 *   - Intercept D3D/audio calls for custom rendering or sound
 */

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "gen/recomp_types.h"
#include "native_input_model.h"
#include "input/xinput_xbox.h"

/* ── ICALL trace ring buffer ───────────────────────────────── */

/*
 * These globals are written by the RECOMP_ICALL macro (defined in
 * recomp_types.h) every time an indirect call is dispatched. When a
 * crash occurs, the VEH handler or recomp_icall_fail_log() can dump
 * the last 16 call targets to help you trace what happened.
 *
 * The runtime owns them: xbox_kernel defines all three in
 * src/kernel/xbox_memory_layout.c, and recomp_types.h declares them extern.
 * Declare, do not define -- a definition here as well is a duplicate symbol,
 * and a project copied from this template failed to link on all three:
 *
 *   xbox_memory_layout.obj : error LNK2005: g_icall_count already defined
 *                            in recomp_manual.obj
 */
extern volatile uint32_t g_icall_trace[16];
extern volatile uint32_t g_icall_trace_idx;
extern volatile uint64_t g_icall_count;

typedef void (*recomp_func_t)(void);

/* ThirdAge-specific XPP API replacement. _gen bodies are retained by the
 * standard wrapper-aware generator for explicit original-USB research mode. */
static ThirdAgeInputModel native_input;
static int native_input_ready;
static int native_input_enabled(void) { return getenv("RECOMP_USB") == NULL; }
static void native_input_init(void) {
    if (!native_input_ready) {
        ta_input_reset(&native_input); xbox_InputInit(); native_input_ready=1;
        fprintf(stderr,"[NATIVE-INPUT] Windows XInput adapter active; original USB disabled\n");
    }
}
static uint32_t native_input_connected(void) {
    uint32_t mask=0; native_input_init();
    for (unsigned i=0;i<4;i++) {
        XBOX_INPUT_STATE sample;
        if (xbox_InputGetState(i,&sample)==0) mask |= 1u<<i;
    }
    return mask;
}
static uint8_t *native_input_buffer(uint32_t va, uint32_t size) {
    /* These API callers use low image/stack/heap outputs. Other apertures are
     * not silently interpreted as valid output buffers. */
    if (va < 0x10000u || (uint64_t)va+size > 0x04000000u) return NULL;
    return (uint8_t *)(uintptr_t)(g_xbox_mem_offset + va);
}
static uint32_t native_input_arg(unsigned i) { return MEM32(g_esp+4+4*i); }
static void native_input_return(unsigned n, uint32_t result) { g_eax=result; g_esp+=4+4*n; }

extern void sub_00239E2C_gen(void);
extern void sub_0023AAFD_gen(void);
extern void sub_0023AB1F_gen(void);
extern void sub_0023AFDF_gen(void);
extern void sub_0023B035_gen(void);
extern void sub_0023B041_gen(void);
extern void sub_0023B219_gen(void);
extern void sub_0023B28C_gen(void);

void sub_00239E2C(void) { /* XInitDevices, ret 8 */
    if (!native_input_enabled()) { sub_00239E2C_gen(); return; }
    native_input_init(); native_input_return(2,0);
}
void sub_0023AAFD(void) { /* XGetDevices, ret 4 */
    if (!native_input_enabled()) { sub_0023AAFD_gen(); return; }
    uint32_t mask=native_input_arg(0)==0x239C14u ? native_input_connected():0;
    uint32_t added,removed;
    if (native_input_arg(0)==0x239C14u)
        ta_input_changes(&native_input,mask,&added,&removed);
    native_input_return(1,mask);
}
void sub_0023AB1F(void) { /* XGetDeviceChanges, ret 12 */
    if (!native_input_enabled()) { sub_0023AB1F_gen(); return; }
    uint8_t *a=native_input_buffer(native_input_arg(1),4);
    uint8_t *r=native_input_buffer(native_input_arg(2),4);
    uint32_t added=0,removed=0;
    if (a && r && native_input_arg(0)==0x239C14u)
        ta_input_changes(&native_input,native_input_connected(),&added,&removed);
    if (a) ta_input_u32(a,added);
    if (r) ta_input_u32(r,removed);
    native_input_return(3,(added|removed)!=0);
}
void sub_0023AFDF(void) { /* XInputOpen, ret 16 */
    if (!native_input_enabled()) { sub_0023AFDF_gen(); return; }
    uint32_t token=0;
    if (native_input_arg(0)==0x239C14u && native_input_arg(2)==0)
        token=ta_input_open(&native_input,native_input_arg(1),native_input_connected());
    if (token) fprintf(stderr,"[NATIVE-INPUT] opened port=%u token=%08X\n",native_input_arg(1),token);
    native_input_return(4,token);
}
void sub_0023B035(void) { /* XInputClose, ret 4 */
    if (!native_input_enabled()) { sub_0023B035_gen(); return; }
    int port=ta_input_port(&native_input,native_input_arg(0));
    if (port>=0) { XBOX_VIBRATION zero={0}; xbox_InputSetState((DWORD)port,&zero); }
    ta_input_close(&native_input,native_input_arg(0)); native_input_return(1,0);
}
void sub_0023B041(void) { /* XInputGetCapabilities, packed 25 bytes; ret 8 */
    if (!native_input_enabled()) { sub_0023B041_gen(); return; }
    int port=ta_input_port(&native_input,native_input_arg(0));
    uint8_t *out=native_input_buffer(native_input_arg(1),25);
    XBOX_INPUT_STATE sample;
    uint32_t result=0x48f;
    if (!out) result=0x57;
    else if (port>=0 && xbox_InputGetState((DWORD)port,&sample)==0) {
        memset(out,0,25); out[0]=1; ta_input_u16(out+1,0x00ff);
        memset(out+3,255,8);
        for (unsigned i=0;i<4;i++) ta_input_u16(out+11+2*i,0x7fff);
        memset(out+21,255,4); result=0;
    }
    native_input_return(2,result);
}
void sub_0023B219(void) { /* XInputGetState, packed 22 bytes; ret 8 */
    if (!native_input_enabled()) { sub_0023B219_gen(); return; }
    int port=ta_input_port(&native_input,native_input_arg(0));
    uint8_t *out=native_input_buffer(native_input_arg(1),22);
    XBOX_INPUT_STATE sample; uint32_t result=0x48f;
    if (!out) result=0x57;
    else if (port>=0 && (result=xbox_InputGetState((DWORD)port,&sample))==0) {
        int16_t axes[4]={sample.Gamepad.sThumbLX,sample.Gamepad.sThumbLY,
                         sample.Gamepad.sThumbRX,sample.Gamepad.sThumbRY};
        ta_input_pack(out,sample.dwPacketNumber,sample.Gamepad.wButtons,
                      sample.Gamepad.bAnalogButtons,axes);
        /* Observe actual API polls without injecting input or altering guest
         * state. Bounded and opt-in; private test logs retain the caller. */
        if (getenv("THIRDAGE_INPUT_TRACE")) {
            static unsigned logged;
            static uint8_t last[4][18];
            static unsigned seen;
            if (logged < 64 && (!(seen & (1u << port)) ||
                memcmp(last[port], out+4, 18) != 0)) {
                fprintf(stderr,"[NATIVE-INPUT-POLL] tick_ms=%llu caller=%08X port=%d token=%08X "
                        "out=%08X packet=%u buttons=%04X analog=",
                        (unsigned long long)GetTickCount64(),MEM32(g_esp),port,native_input_arg(0),native_input_arg(1),
                        sample.dwPacketNumber,sample.Gamepad.wButtons);
                for (unsigned i=0;i<8;i++) fprintf(stderr,"%02X",sample.Gamepad.bAnalogButtons[i]);
                fprintf(stderr," axes=%d,%d,%d,%d\n",axes[0],axes[1],axes[2],axes[3]);
                memcpy(last[port],out+4,18); seen |= 1u << port; logged++;
                fflush(stderr);
            }
        }
    }
    native_input_return(2,result);
}
void sub_0023B28C(void) { /* XInputSetState, feedback motors +42/+44; ret 8 */
    if (!native_input_enabled()) { sub_0023B28C_gen(); return; }
    int port=ta_input_port(&native_input,native_input_arg(0));
    uint8_t *feedback=native_input_buffer(native_input_arg(1),0x46);
    uint32_t result=0x48f;
    if (!feedback) result=0x57;
    else {
        uint32_t event=(uint32_t)feedback[4]|((uint32_t)feedback[5]<<8)|
                       ((uint32_t)feedback[6]<<16)|((uint32_t)feedback[7]<<24);
        if (event) {
            static int reported;
            if (!reported++) fprintf(stderr,"[NATIVE-INPUT] event-backed feedback unsupported\n");
            result=0x57;
        } else if (port>=0) {
            XBOX_VIBRATION v;
            v.wLeftMotorSpeed=(WORD)(feedback[0x42]|(feedback[0x43]<<8));
            v.wRightMotorSpeed=(WORD)(feedback[0x44]|(feedback[0x45]<<8));
            result=xbox_InputSetState((DWORD)port,&v);
        }
        ta_input_u32(feedback,result);
    }
    native_input_return(2,result);
}

/* Explicit bounded observer: call the existing bridge unchanged. Private
 * register/frame output is diagnostic evidence, not an alternate USB path. */
static int usb_dma_observer_enabled(void)
{
    static int enabled = -1;
    if (enabled < 0) {
        const char *value = getenv("THIRDAGE_USB_DMA_OBSERVE");
        enabled = value && value[0] == '1' && value[1] == '\0';
    }
    return enabled;
}

static void observed_usb_physical_address(void)
{
    static unsigned observations;
    uint32_t target = MEM32(0x00241B68u);
    uint32_t caller = MEM32(g_esp), argument = MEM32(g_esp + 4);
    recomp_func_t original = recomp_lookup_kernel(target);
    unsigned index = caller >= 0x00239B40u && caller < 0x00241A00u
                   ? observations++ : 32;
    if (index < 32) {
        fprintf(stderr, "[USB-DMA-OBSERVE] #%u caller=%08X arg=%08X "
                "eax=%08X ecx=%08X edx=%08X esi=%08X edi=%08X ebp=%08X esp=%08X\n",
                index, caller, argument, g_eax, g_ecx, g_edx, g_esi,
                g_edi, g_ebp, g_esp);
        if (g_ebp >= 0x10040u && g_ebp < 0x04000000u - 16) {
            fprintf(stderr, "[USB-DMA-OBSERVE] frame-minus28:");
            for (unsigned offset = 0; offset < 14; offset++)
                fprintf(stderr, " %08X", MEM32(g_ebp - 40 + offset * 4));
            fprintf(stderr, "\n");
        }
    }
    /* Lookup only returns this wrapper when the kernel implementation exists. */
    original();
    if (index < 32) {
        fprintf(stderr, "[USB-DMA-OBSERVE] #%u result=%08X esp=%08X\n",
                index, g_eax, g_esp);
        fflush(stderr);
    }
}

/* The title's async completion list assumes the Xbox's single guest CPU.
 * Host worker threads can append the same node while the consumer is between
 * unlinking and clearing it, producing head->head and trapping the original
 * unbounded list walk forever.  Preserve the original append behavior while
 * rejecting duplicate nodes and repairing that observed one-node cycle. */
void sub_000E4540(void)
{
    uint32_t node = g_ecx;
    uint32_t head = MEM32(0x002FEBB8u);
    uint32_t current;
    uint32_t walks;

    if (!node) {
        g_esp += 4;
        return;
    }

    MEM32(node + 0x0Cu) = 0;
    if (!head) {
        MEM32(0x002FEBB8u) = node;
        g_esp += 4;
        return;
    }

    current = head;
    for (walks = 0; walks < 65536; walks++) {
        uint32_t next;

        if (current == node) {
            if (MEM32(current) == current)
                MEM32(current) = 0;
            g_esp += 4;
            return;
        }
        next = MEM32(current);
        if (!next) {
            MEM32(current) = node;
            g_esp += 4;
            return;
        }
        if (next == current) {
            MEM32(current) = node;
            g_esp += 4;
            return;
        }
        current = next;
    }

    fprintf(stderr, "[THIRDAGE] completion queue has a multi-node cycle; "
                    "dropping append of 0x%08X\n", node);
    fflush(stderr);
    g_esp += 4;
}

/* ── Register state (defined in xbox_memory_layout.c) ──────── */

extern uint32_t g_eax;
extern ptrdiff_t g_xbox_mem_offset;

/* ── Manual function overrides ─────────────────────────────── */

/*
 * Return a function pointer to override the given Xbox VA, or NULL
 * to fall through to the auto-generated dispatch table.
 *
 * This is called on every indirect call (RECOMP_ICALL) and every
 * direct call through the dispatch table, so keep it fast. A chain
 * of if-statements on uint32_t compiles to a simple comparison
 * sequence; for large override tables, consider a sorted array
 * with binary search.
 *
 * Examples of common override patterns:
 *
 *   // Trace wrapper: log entry/exit around the generated function
 *   extern void sub_00012345(void);
 *   static void traced_sub_00012345(void) {
 *       fprintf(stderr, "[TRACE] sub_00012345 entered, eax=0x%08X\n", g_eax);
 *       sub_00012345();
 *       fprintf(stderr, "[TRACE] sub_00012345 returned, eax=0x%08X\n", g_eax);
 *   }
 *
 *   // Stub: skip a function entirely (return 0 in eax)
 *   static void stub_00067890(void) {
 *       g_eax = 0;
 *   }
 *
 *   // Fix: replace a broken lifted function with correct C
 *   static void fixed_sub_000ABCDE(void) {
 *       // Read arguments from stack/registers per calling convention
 *       uint32_t arg1 = g_ecx;
 *       uint32_t arg2 = MEM32(g_esp + 4);
 *       // ... correct implementation ...
 *       g_eax = result;
 *   }
 */
recomp_func_t recomp_lookup_manual(uint32_t xbox_va)
{
    /*
     * TODO: Add your overrides here. Examples:
     *
     * if (xbox_va == 0x00012345) return traced_sub_00012345;
     * if (xbox_va == 0x00067890) return stub_00067890;
     * if (xbox_va == 0x000ABCDE) return fixed_sub_000ABCDE;
     */

    if (usb_dma_observer_enabled() && xbox_va == MEM32(0x00241B68u) &&
        recomp_lookup_kernel(xbox_va)) return observed_usb_physical_address;
    if (xbox_va == 0x000E4540u) return sub_000E4540;
    return (recomp_func_t)0;
}

/* ── ICALL failure logging ─────────────────────────────────── */

/*
 * Called when RECOMP_ICALL cannot resolve a target address.
 * This usually means one of:
 *   - A vtable dispatch to an address not in the dispatch table
 *   - A function pointer loaded from uninitialized or corrupt memory
 *   - A kernel thunk address that the bridge doesn't handle
 *
 * During early bring-up you will see many of these. Most are harmless
 * (the ICALL macro pops the dummy return address and continues).
 * Focus on the ones that cause crashes or incorrect behavior.
 */
void recomp_icall_fail_log(uint32_t va)
{
    if (usb_dma_observer_enabled()) {
        fprintf(stderr, "[USB-DMA-OBSERVE] unresolved=%08X function=%08X "
                "return=%08X eax=%08X ecx=%08X edx=%08X ebx=%08X "
                "esi=%08X edi=%08X ebp=%08X esp=%08X\n",
                va, g_current_guest_function, MEM32(g_esp), g_eax, g_ecx,
                g_edx, g_ebx, g_esi, g_edi, g_ebp, g_esp);
    }
    /* Preserve the first failures in a small machine-readable log. Console
     * capture from a WIN32-subsystem executable is host-dependent, and once a
     * missed call corrupts guest state the later targets become mostly noise.
     * Keeping only the first 32 events gives seed_from_log the useful prefix
     * without turning a runaway title into an unbounded file writer. */
    static unsigned saved_failures;
    if (saved_failures < 32) {
        FILE *f = fopen("icall_early.log", saved_failures ? "a" : "w");
        if (f) {
            fprintf(f, "[ICALL] Failed to resolve VA 0x%08X "
                       "(total calls: %llu)\n",
                    va, (unsigned long long)g_icall_count);
            fclose(f);
        }
        saved_failures++;
    }

    fprintf(stderr, "[ICALL] Failed to resolve VA 0x%08X (total calls: %llu)\n",
            va, (unsigned long long)g_icall_count);

    /* Dump last 16 call targets from the ring buffer */
    fprintf(stderr, "  Recent ICALL targets:\n");
    for (int i = 0; i < 16; i++) {
        int idx = (g_icall_trace_idx - 16 + i) & 15;
        if (g_icall_trace[idx])
            fprintf(stderr, "    [%2d] 0x%08X\n", i, g_icall_trace[idx]);
    }
    fflush(stderr);
}

/* An indirect call whose target is not code: a null or wild function pointer.
 *
 * Skipping these is right -- calling a data address is worse -- but skipping
 * them *silently* is not. They almost always arrive inside a loop, so the
 * symptom is a hang with no output rather than a diagnosable null vtable call.
 *
 * Rate-limited per address: a spin can produce millions of these, and the
 * useful information is which addresses occur, not how often.
 */
void recomp_icall_not_code_log(uint32_t va)
{
    enum { SLOTS = 16 };
    static uint32_t seen[SLOTS];
    static uint64_t hits[SLOTS];
    static int count;
    int i;

    for (i = 0; i < count; i++)
        if (seen[i] == va)
            break;
    if (i == count) {
        if (count == SLOTS)
            return;
        seen[count] = va;
        hits[count] = 0;
        count++;
    }
    hits[i]++;
    /* Report at 1, 10, 100, 1000 ... rather than once. A single line says a
     * wild pointer was skipped; the progression says it is being skipped in a
     * loop, which is the difference between a curiosity and the reason the
     * title is hung. */
    {
        uint64_t n = hits[i];
        while (n >= 10 && n % 10 == 0)
            n /= 10;
        if (n != 1)
            return;
    }
    fprintf(stderr, "[ICALL] target 0x%08X is not code -- skipped %llu time(s) "
                    "(null or wild function pointer, at call #%llu)\n",
            va, (unsigned long long)hits[i],
            (unsigned long long)g_icall_count);
    fflush(stderr);
}

