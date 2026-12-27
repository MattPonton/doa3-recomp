/**
 * kernel_bridge.c - Bridge between translated game code and kernel functions
 *
 * Problem:
 *   Translated game code calls kernel functions via indirect calls through
 *   the kernel thunk table at VA 0x0036B7C0. In the XBE file, these entries
 *   contain unresolved ordinals (0x80000000 | ordinal). On real Xbox hardware,
 *   the kernel loader replaces these with actual function pointers before the
 *   game runs.
 *
 * Solution:
 *   1. After xbox_MemoryLayoutInit copies .rdata, call xbox_kernel_bridge_init()
 *   2. Replace each ordinal entry in Xbox memory with a synthetic VA
 *   3. When RECOMP_ICALL encounters a synthetic VA, route it to a per-ordinal
 *      bridge function that reads args from the simulated Xbox stack, translates
 *      pointer arguments from Xbox VA→native, and calls the kernel function.
 *
 * Synthetic VA scheme:
 *   Each thunk slot i gets VA 0xFE000000 + i*4
 *   The lookup function checks this range and dispatches appropriately.
 *
 * Why per-ordinal bridges instead of a generic trampoline:
 *   Kernel functions receive Xbox pointers (32-bit VAs) that must be translated
 *   to native pointers by adding g_xbox_mem_offset. Different functions have
 *   different parameter layouts (pointer vs value), so each needs its own bridge.
 */

#include "kernel.h"
#include "xbox_memory_layout.h"
#include "xbox_fiber.h"
#include "xbox_ram_delta.h"
#include "xbox_det.h"
#include "kernel_apc.h"
#include "kernel_interrupt.h"
#include "kernel_stream.h"
#include "kernel_replay.h"
#include "../game/save_compat.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <float.h>

/* D3D vertical-blank event and counter the vblank emulation drives.
 * 3.0 keeps upstream's values: event 0x001C2CF0 (= [0x001C3390] + 0x24F0)
 * and the counter at 0x001C2B08 + 0x820. Other builds read the device
 * pointer found in their own BlockUntilVerticalBlank (xbe_layout.h). */
static uint32_t doa3_vblank_event_va(void);
static uint32_t doa3_vblank_count_va(void);



/* Access to recompiled code globals */
extern uint32_t g_eax, g_ecx, g_edx, g_esp;
extern uint32_t g_ebx, g_esi, g_edi;
extern uint32_t g_seh_ebp;
extern ptrdiff_t g_xbox_mem_offset;

/* Dispatch table lookup (for function pointer args) */
typedef void (*recomp_func_t)(void);
recomp_func_t recomp_lookup(uint32_t xbox_va);
recomp_func_t recomp_lookup_manual(uint32_t xbox_va);

/* Memory access - same as recomp_types.h MEM32 but without the #define guard */
#define BRIDGE_MEM32(addr) (*(volatile uint32_t *)((uintptr_t)(addr) + g_xbox_mem_offset))

/* Translate Xbox VA to native pointer (NULL-safe: 0 → NULL) */
#define XBOX_TO_NATIVE(va) ((va) ? (void*)((uintptr_t)(va) + g_xbox_mem_offset) : NULL)

/* ── Synthetic VA range (for function exports) ─────────── */

#define KERNEL_VA_BASE  0xFE000000u
#define KERNEL_VA_END   (KERNEL_VA_BASE + XBOX_KERNEL_THUNK_TABLE_SIZE * 4)

/* ── Kernel data exports ──────────────────────────────────
 *
 * Some kernel ordinals are DATA exports (structs/variables), not functions.
 * The game reads their thunk entries and dereferences the result to access
 * the data. These cannot use synthetic VAs — they must point to real,
 * dereferenceable addresses in the Xbox VA space.
 *
 * We allocate a "kernel data area" at XBOX_KERNEL_DATA_BASE and populate
 * it with the expected structures.
 */

#define BRIDGE_MEM16(addr) (*(volatile uint16_t *)((uintptr_t)(addr) + g_xbox_mem_offset))
#define BRIDGE_MEM8(addr)  (*(volatile uint8_t  *)((uintptr_t)(addr) + g_xbox_mem_offset))

/**
 * Get the Xbox VA of data for a kernel DATA export ordinal.
 * Returns 0 if the ordinal is not a data export (i.e., it's a function).
 */
static uint32_t kernel_data_va_for_ordinal(ULONG ordinal)
{
    switch (ordinal) {
    case  17: return XBOX_KERNEL_DATA_BASE + KDATA_EVENT_OBJ_TYPE;
    case  65: return XBOX_KERNEL_DATA_BASE + KDATA_IO_COMPLETION_TYPE;
    case  71: return XBOX_KERNEL_DATA_BASE + KDATA_IO_DEVICE_TYPE;
    case 156: return XBOX_KERNEL_DATA_BASE + KDATA_TICK_COUNT;
    case 164: return XBOX_KERNEL_DATA_BASE + KDATA_LAUNCH_DATA_PAGE;
    case 259: return XBOX_KERNEL_DATA_BASE + KDATA_THREAD_OBJ_TYPE;
    case 322: return XBOX_KERNEL_DATA_BASE + KDATA_HARDWARE_INFO;
    case 323: return XBOX_KERNEL_DATA_BASE + KDATA_HD_KEY;
    case 324: return XBOX_KERNEL_DATA_BASE + KDATA_KRNL_VERSION;
    case 325: return XBOX_KERNEL_DATA_BASE + KDATA_SIGNATURE_KEY;
    case 326: return XBOX_KERNEL_DATA_BASE + KDATA_LAN_KEY;
    case 327: return XBOX_KERNEL_DATA_BASE + KDATA_ALT_SIGNATURE_KEYS;
    case 328: return XBOX_KERNEL_DATA_BASE + KDATA_XE_IMAGE_FILENAME;
    case 355: return XBOX_KERNEL_DATA_BASE + KDATA_LAN_KEY;         /* alias */
    case 356: return XBOX_KERNEL_DATA_BASE + KDATA_ALT_SIGNATURE_KEYS; /* alias */
    case 357: return XBOX_KERNEL_DATA_BASE + KDATA_XE_PUBLIC_KEY;
    default:  return 0;  /* Not a data export */
    }
}

/**
 * Initialize kernel data export values at the kernel data area.
 * Called during bridge init, after Xbox memory is mapped.
 */
/* KeTickCount source: the guest reads the export page directly, so it has
 * to be advanced asynchronously. 1 ms period like the console's clock
 * interrupt; the value is milliseconds since boot. */
static DWORD WINAPI xbox_tick_count_thread(LPVOID arg)
{
    /* 1.0.2: from the guest's performance counter, which stands still while
     * Debug > Frame advance holds the game (kernel_hal.c). */
    LARGE_INTEGER f, t0;
    (void)arg;
    QueryPerformanceFrequency(&f);
    t0 = xbox_KeQueryPerformanceCounter();
    for (;;) {
        LARGE_INTEGER now = xbox_KeQueryPerformanceCounter();
        /* Skipped while a netplay session drives the clock (xbox_det.c). */
        xbox_det_publish_host_tick((uint32_t)((now.QuadPart - t0.QuadPart) * 1000 / f.QuadPart));
        Sleep(1);
    }
    return 0;
}

static void kernel_data_init(void)
{
    BRIDGE_MEM32(XBOX_KERNEL_DATA_BASE + KDATA_HAL_DISK_CACHE_PARTITIONS) = 3;
    BRIDGE_MEM32(XBOX_KERNEL_DATA_BASE + KDATA_HAL_BOOT_SMC_VIDEO_MODE) = 0;
    /* XboxHardwareInfo (ordinal 322) - XBOX_HARDWARE_INFO
     *   +0: ULONG Flags (0 = retail, 0x20 = devkit)
     *   +4: UCHAR GpuRevision
     *   +5: UCHAR McpRevision
     */
    BRIDGE_MEM32(XBOX_KERNEL_DATA_BASE + KDATA_HARDWARE_INFO + 0) = 0;   /* Retail */
    BRIDGE_MEM8(XBOX_KERNEL_DATA_BASE + KDATA_HARDWARE_INFO + 4) = 0xA1; /* NV2A A1 */
    BRIDGE_MEM8(XBOX_KERNEL_DATA_BASE + KDATA_HARDWARE_INFO + 5) = 0xB1; /* MCPX B1 */

    /* XboxKrnlVersion (ordinal 324) - XBOX_KRNL_VERSION
     *   +0: USHORT Major (1)
     *   +2: USHORT Minor (0)
     *   +4: USHORT Build (5849 = XDK version)
     *   +6: USHORT Qfe (0)
     */
    BRIDGE_MEM16(XBOX_KERNEL_DATA_BASE + KDATA_KRNL_VERSION + 0) = 1;
    BRIDGE_MEM16(XBOX_KERNEL_DATA_BASE + KDATA_KRNL_VERSION + 2) = 0;
    BRIDGE_MEM16(XBOX_KERNEL_DATA_BASE + KDATA_KRNL_VERSION + 4) = 5849;
    BRIDGE_MEM16(XBOX_KERNEL_DATA_BASE + KDATA_KRNL_VERSION + 6) = 0;

    /* KeTickCount (ordinal 156). The console's clock interrupt increments
     * this every millisecond from 0 at boot, and the game copies it into
     * its own frame clock every frame (sub_00164400 -> [0x85B9C8]) for the
     * sound and stage-event timing helpers. It used to be written once here
     * and never again, so the guest's millisecond clock stood still for the
     * whole run. Keep it ticking, boot-relative, from a 1 ms thread. */
    BRIDGE_MEM32(XBOX_KERNEL_DATA_BASE + KDATA_TICK_COUNT) = 0;
    {
        HANDLE th = CreateThread(NULL, 0, xbox_tick_count_thread, NULL, 0, NULL);
        if (th) CloseHandle(th);
    }

    /* LaunchDataPage (ordinal 164) - NULL (no launch data) */
    BRIDGE_MEM32(XBOX_KERNEL_DATA_BASE + KDATA_LAUNCH_DATA_PAGE) = 0;

    /* PsThreadObjectType (ordinal 259) - type object (stub: 0) */
    BRIDGE_MEM32(XBOX_KERNEL_DATA_BASE + KDATA_THREAD_OBJ_TYPE) = 0;

    /* ExEventObjectType (ordinal 17) - type object (stub: 0) */
    BRIDGE_MEM32(XBOX_KERNEL_DATA_BASE + KDATA_EVENT_OBJ_TYPE) = 0;

    /* IoCompletionObjectType (ordinal 65) - type object (stub: 0) */
    BRIDGE_MEM32(XBOX_KERNEL_DATA_BASE + KDATA_IO_COMPLETION_TYPE) = 0;

    /* IoDeviceObjectType (ordinal 71) - type object (stub: 0) */
    BRIDGE_MEM32(XBOX_KERNEL_DATA_BASE + KDATA_IO_DEVICE_TYPE) = 0;

    /* XboxHDKey (ordinal 323) - 16 bytes of zeros (no key) */
    memset((void*)((uintptr_t)(XBOX_KERNEL_DATA_BASE + KDATA_HD_KEY) + g_xbox_mem_offset), 0, 16);

    /* Initialize the mapped export before deriving DOA3's per-title key. */
    memset((void*)((uintptr_t)(XBOX_KERNEL_DATA_BASE + KDATA_SIGNATURE_KEY) + g_xbox_mem_offset), 0, 16);
    {
        unsigned header_size = BRIDGE_MEM32(0x10108);
        if (header_size >= 0x11c && header_size <= 0x10000)
            doa3_save_keys_init((const void *)((uintptr_t)0x10000 + g_xbox_mem_offset), header_size);
    }

    /* XboxLANKey (ordinals 326, 355) - 16 bytes of zeros */
    memset((void*)((uintptr_t)(XBOX_KERNEL_DATA_BASE + KDATA_LAN_KEY) + g_xbox_mem_offset), 0, 16);

    /* XboxAlternateSignatureKeys (ordinals 327, 356) - 256 bytes of zeros */
    memset((void*)((uintptr_t)(XBOX_KERNEL_DATA_BASE + KDATA_ALT_SIGNATURE_KEYS) + g_xbox_mem_offset), 0, 256);

    /* XePublicKeyData (ordinal 357) - 284 bytes of zeros */
    memset((void*)((uintptr_t)(XBOX_KERNEL_DATA_BASE + KDATA_XE_PUBLIC_KEY) + g_xbox_mem_offset), 0, 284);

}

/* ── Per-slot ordinal and bridge function ────────────────── */

/* Ordinal for each slot (read from Xbox memory during init) */
static ULONG g_slot_ordinals[XBOX_KERNEL_THUNK_TABLE_SIZE];

/* Log counter - limit output to avoid flooding */
/* 64-bit and unsigned: this counter gates every diagnostic below via
 * <= N tests, and as a signed int it wrapped negative during the CRI
 * resume spin (billions of calls). Once negative, every gate re-opened
 * and the bridge logged ~1M lines per run -- enough I/O to starve the
 * guest and make the movie teardown look like a hang. */
static unsigned long long g_kernel_call_count = 0;

/* Read Xbox stack arg as uint32_t.
 * After kernel_thunk_dispatch pops the dummy return address (g_esp += 4),
 * arg0 is at g_esp+0, arg1 at g_esp+4, etc. */
#define STACK_ARG(n) ((uint32_t)BRIDGE_MEM32(g_esp + (n) * 4))

/* ── Per-ordinal bridge functions ─────────────────────────
 *
 * Each bridge reads args from the Xbox stack, translates pointer
 * args from Xbox VA→native, calls the kernel function, and stores
 * the result in g_eax.
 *
 * Xbox cdecl: args pushed right-to-left, caller cleans stack.
 * Xbox stdcall: args pushed right-to-left, callee cleans stack.
 * In our case the caller (translated code) does "PUSH32" for each arg
 * before calling, and the kernel function's ret-N is handled by the
 * translated code's own stack adjustment.
 */

/* ── PsCreateSystemThreadEx (ordinal 255) ────────────────
 * NTSTATUS PsCreateSystemThreadEx(
 *   PHANDLE ThreadHandle,      // arg0: Xbox VA → pointer
 *   ULONG ThreadExtraSize,     // arg1: value
 *   ULONG KernelStackSize,     // arg2: value
 *   ULONG TlsDataSize,         // arg3: value
 *   PULONG ThreadId,           // arg4: Xbox VA → pointer (can be NULL)
 *   PVOID StartContext1,       // arg5: Xbox VA → opaque
 *   PVOID StartContext2,       // arg6: Xbox VA → opaque
 *   BOOLEAN CreateSuspended,   // arg7: value
 *   BOOLEAN DebugStack,        // arg8: value
 *   PXBOX_SYSTEM_ROUTINE StartRoutine  // arg9: Xbox function pointer
 * )
 *
 * For static recompilation, we don't create a real thread.
 * Instead we call the StartRoutine synchronously via RECOMP_ICALL.
 * This is correct because on Xbox, the entry point creates a system
 * thread and returns, and the thread runs the actual game.
 */
static int g_thread_call_count = 0;

static void bridge_PsCreateSystemThreadEx(void)
{
    uint32_t xbox_handle_ptr = STACK_ARG(0);
    uint32_t thread_id_ptr   = STACK_ARG(4);
    uint32_t start_context1  = STACK_ARG(5);
    uint32_t start_context2  = STACK_ARG(6);
    uint32_t create_suspended = STACK_ARG(7) & 0xFF;
    uint32_t start_routine   = STACK_ARG(9);
    int is_first_call = (g_thread_call_count == 0);
    uint32_t xhandle;
    g_thread_call_count++;
    /* SHARED fake handle for all threads. Unique handles (0xBEEF0000+n) were
     * tried to fix the Sofdec mwPly join spin, but they DEADLOCK THE BOOT:
     * the CRI ADX suspend/resume handshake between the master server and its
     * I/O workers only lines up when every thread handle compares equal (the
     * partition loads never issued a single read otherwise — bisected 2026-07).
     * The mwPly spin needs a different fix (its resume targets do reach the
     * right fibers; the decoder's wait chain is the issue). */
    xhandle = 0xBEEF0001u;
#if !defined(DOA3_XBE_ID_USA)
    /* 3.1: one handle per thread. CRI's ADXM lock/unlock (0x1925D0/0x192610)
     * resumes and SUSPENDS the idle thread [0xC80070] from whatever thread
     * takes the lock; with one shared handle the suspend parked the CALLER --
     * the movie decode server (group-5 thread) blocked at every unlock and
     * advanced one lock/unlock step per wake-up, 120 a second, so the intro
     * movie took ~30 s to prebuffer and its ADX stream starved (FF000C08,
     * thirty-first run). Suspending another thread is a no-op here (see
     * bridge_NtSuspendThread). */
    xhandle = 0xBEEF0100u + (uint32_t)g_thread_call_count;
#endif


    if (xbox_handle_ptr) {
        BRIDGE_MEM32(xbox_handle_ptr) = xhandle;
    }
    if (thread_id_ptr) {
        BRIDGE_MEM32(thread_id_ptr) = xhandle;  /* id == handle in this port */
    }

    /* Call the start routine synchronously through the recomp dispatch.
     * Xbox thread start routines receive two parameters:
     *   void ThreadRoutine(PVOID StartContext1, PVOID StartContext2)
     * We push both onto the simulated stack (right-to-left).
     *
     * First call: the game's main thread entry point. Must run synchronously
     * and inherit the current register state (this IS the game starting).
     *
     * Subsequent calls: worker threads. Must save/restore ALL global registers
     * because on real Xbox each thread has its own register set. Without this,
     * the worker clobbers the caller's g_esi, g_ebx, etc. */
    if (start_routine) {
        recomp_func_t fn = recomp_lookup(start_routine);
        if (!fn) fn = recomp_lookup_manual(start_routine);
        if (fn) {
            if (is_first_call) {
                /* Main game thread: run directly, inheriting register state */
                g_esp -= 4; BRIDGE_MEM32(g_esp) = start_context2;
                g_esp -= 4; BRIDGE_MEM32(g_esp) = start_context1;
                g_esp -= 4; BRIDGE_MEM32(g_esp) = 0;
                fn();
                g_esp += 12;
            } else {
                /* Worker thread: spawn a cooperative fiber. DOA3's CRI relies on
                 * its I/O worker threads actually running (they pump the file-load
                 * queue), so we give each one its own fiber + Xbox stack and let
                 * the cooperative scheduler (yield points: KeWaitForSingleObject and
                 * the game's busy-wait spins) run them. */
                if (xbox_fiber_active() &&
                    xbox_fiber_spawn(start_routine, start_context1, start_context2,
                                     xhandle, (int)create_suspended)) {
                    /* spawned; runs when next scheduled */
                } else {
                }
            }
        } else {
        }
    }

    g_eax = 0; /* STATUS_SUCCESS */
}

/* ── NtWaitForSingleObject (ordinal 234) ──────────────────
 * NTSTATUS NtWaitForSingleObject(HANDLE Handle, BOOLEAN Alertable,
 *                                PLARGE_INTEGER Timeout)
 *
 * Was unbridged, i.e. every wait returned 0 = STATUS_WAIT_0 at once. The
 * one place DOA3 joins a thread is the first-boot cache install: the boot
 * spawns the copy worker (routine 0x0009D440, sub_0009D6C0) and polls it
 * with WaitForSingleObject(hThread, 0) from sub_0009D713 before it loads
 * the partitions from z:\. "Signaled" on the first poll meant the boot
 * read z:\loadfile.afs while the copy was still on voice.afs; the open
 * failed, ADXF parked the partition in error and the boot spun on the
 * mount forever -- the black screen after a first-boot install.
 *
 * Thread pseudo-handles (0xBEEFxxxx) therefore report the worker's real
 * state: STATUS_TIMEOUT while its fiber is alive (a zero timeout is a poll),
 * or block by yielding to it until it exits. Everything else keeps the old
 * behaviour (satisfied immediately). */
static uint32_t doa3_vblank_event_va(void);
static void bridge_NtWaitForSingleObject(void)
{
    uint32_t h = STACK_ARG(0);
    uint32_t timeout_va = STACK_ARG(2);
    if ((h & 0xFFFF0000u) == 0xBEEF0000u) {
#if defined(DOA3_XBE_ID_USA) || defined(DOA3_XBE_ID_JAPAN) || defined(DOA3_XBE_ID_EUROPE)
        /* The installer thread's start routine (the XAPI start context the
         * fiber was spawned with): 3.0 0x9D440; 3.1 0x1C67C0; 3.2 0x1C7130,
         * which opens each AFS through ADXF and CreateFile()s its z:\ copy.
         * While it is copying, pulse the vblank event the CRI workers wait on,
         * so streaming keeps moving, and yield to it. */
#if defined(DOA3_XBE_ID_USA)
        const uint32_t install_ctx = 0x0009D440u;
#elif defined(DOA3_XBE_ID_MULTI)
        const uint32_t install_ctx = DOA3_IS_PAL() ? 0x001C7130u : 0x001C67C0u;
#elif defined(DOA3_XBE_ID_EUROPE)
        const uint32_t install_ctx = 0x001C7130u;
#else
        const uint32_t install_ctx = 0x001C67C0u;
#endif
        uint32_t vbl = doa3_vblank_event_va();
        int zero_timeout = timeout_va &&
                           BRIDGE_MEM32(timeout_va) == 0 && BRIDGE_MEM32(timeout_va + 4) == 0;
        if (xbox_fiber_thread_alive(install_ctx)) {
            static int s_logged;
            if (!s_logged) {
                s_logged = 1;
                fprintf(stderr, "[INSTALL] waiting for the HDD cache copy (installer thread 0x%08X)\n",
                        install_ctx);
            }
            if (xbox_fiber_active()) {
                if (vbl) { BRIDGE_MEM32(vbl + 4) = 1; xbox_fiber_wake(vbl); }
                xbox_fiber_yield();
            }
            if (zero_timeout) { g_eax = 0x00000102u; return; }   /* STATUS_TIMEOUT */
            while (xbox_fiber_thread_alive(install_ctx) && xbox_fiber_active()) {
                if (vbl) { BRIDGE_MEM32(vbl + 4) = 1; xbox_fiber_wake(vbl); }
                xbox_fiber_yield();
            }
            fprintf(stderr, "[INSTALL] installer thread finished\n");
        }
#endif
        g_eax = 0;   /* STATUS_WAIT_0 */
        return;
    }
    g_eax = 0;
}

/* ── KeInitializeInterrupt (ordinal 109) / KeInsertQueueDpc (119) ──
 * KeInitializeInterrupt records the KINTERRUPT's service routine + context;
 * KeInsertQueueDpc queues the DPC (routine/context live in the KDPC written
 * by KeInitializeDpc). The game thread runs queued DPCs from
 * doa3_deliver_dpcs once per frame. (Their user was the recompiled
 * DirectSound driver, now replaced by recomp_dsound.c.) */
static XboxInterruptState s_interrupts;

static void bridge_KeInitializeInterrupt(void)
{
    xbox_interrupt_register(&s_interrupts,(XboxIsrEntry){STACK_ARG(0),STACK_ARG(1),STACK_ARG(2)});
    g_eax=0;
}
static void bridge_KeInsertQueueDpc(void)
{
    g_eax=(uint32_t)xbox_interrupt_push(&s_interrupts,(XboxDpcEntry){STACK_ARG(0),STACK_ARG(1),STACK_ARG(2)});
}
int xbox_kernel_get_isr(int i,uint32_t *obj,uint32_t *routine,uint32_t *ctx)
{
    XboxIsrEntry e;
    if(i<0 || !xbox_interrupt_get_isr(&s_interrupts,(unsigned)i,&e)) return 0;
    *obj=e.obj;*routine=e.routine;*ctx=e.ctx;return 1;
}
int xbox_kernel_pop_dpc(uint32_t *dpc,uint32_t *a1,uint32_t *a2)
{
    XboxDpcEntry e;
    if(!xbox_interrupt_pop(&s_interrupts,&e)) return 0;
    *dpc=e.dpc;*a1=e.a1;*a2=e.a2;return 1;
}
int xbox_kernel_interrupt_begin(void) { return xbox_interrupt_begin(&s_interrupts); }
void xbox_kernel_interrupt_end(void) { xbox_interrupt_end(&s_interrupts); }
static int interrupt_checkpoint_boundary(void)
{
    extern unsigned char xbox_current_irql(void);
    return g_xbox_det_active && xbox_fiber_is_primary() && xbox_current_irql()==0;
}
int xbox_kernel_interrupt_capture(void *out,size_t bytes)
{
    return interrupt_checkpoint_boundary() && xbox_interrupt_capture(&s_interrupts,xbox_det_epoch(),out,bytes);
}
int xbox_kernel_interrupt_validate(const void *saved,size_t bytes)
{
    return interrupt_checkpoint_boundary() && xbox_interrupt_validate(&s_interrupts,xbox_det_epoch(),saved,bytes);
}
int xbox_kernel_interrupt_restore(const void *saved,size_t bytes)
{
    return interrupt_checkpoint_boundary() && xbox_interrupt_restore(&s_interrupts,xbox_det_epoch(),saved,bytes);
}

/* ── NtClose (ordinal 187) ───────────────────────────────
 * NTSTATUS NtClose(HANDLE Handle)
 * Handle is a value (not a pointer), so safe for generic call.
 */
static int xvf_close(uint32_t gh);
static int xbox_fh_release(uint32_t gh);
static void bridge_NtClose(void)
{
    uint32_t raw_handle = STACK_ARG(0);
    HANDLE h = (HANDLE)(uintptr_t)raw_handle;

    if (g_kernel_call_count <= 200) {
    }

    if (xvf_close(raw_handle)) {   /* 1.0.4: a memory file */
        g_eax = 0;
        return;
    }
    /* A published file handle retires its table slot; the id is never
     * reissued, so a later read with it fails instead of aliasing. */
    if (xbox_fh_release(raw_handle)) {
        g_eax = 0;
        return;
    }
    /* Close real handles but skip fake/synthetic ones */
    if (raw_handle && raw_handle != 0xDEAD0001u &&
        raw_handle != 0xBEEF0010u && h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
    }
    g_eax = 0; /* STATUS_SUCCESS */
}

/* rollback.490: the guest's D3D library takes a resource's physical address
 * as & 0x3FFFFFF (D3DResource_Register 0x1E0900), so a contiguous block the
 * GPU reads that lies past 64 MB aliases low RAM. Log every such block. */
static void contiguous_note(uint32_t va, uint32_t size)
{
    static unsigned s_n;
    if (va && va + size > 0x04000000u && s_n++ < 64) {
        fprintf(stderr, "[HEAP] contiguous block past 64 MB: %08X-%08X (0x%X bytes)\n", va, va + size, size);
        fflush(stderr);
    }
}

/* ── MmAllocateContiguousMemory (ordinal 165) ─────────────
 * PVOID MmAllocateContiguousMemory(ULONG NumberOfBytes)
 */
static void bridge_MmAllocateContiguousMemory(void)
{
    uint32_t size = STACK_ARG(0);

    /* Allocate from Xbox heap so MEM32(result) works correctly */
    uint32_t xbox_va = xbox_HeapAlloc(size, 4096);
    contiguous_note(xbox_va, size);

    g_eax = xbox_va;
}

/* ── MmAllocateContiguousMemoryEx (ordinal 166) ───────────
 * PVOID MmAllocateContiguousMemoryEx(SIZE_T size, ULONG_PTR low, ULONG_PTR high,
 *                                     ULONG alignment, ULONG protect)
 */
static void bridge_MmAllocateContiguousMemoryEx(void)
{
    uint32_t size = STACK_ARG(0);
    uint32_t low = STACK_ARG(1);
    uint32_t high = STACK_ARG(2);
    uint32_t align = STACK_ARG(3);
    uint32_t prot = STACK_ARG(4);

    /* Allocate from Xbox heap with requested alignment */
    if (align < 4096) align = 4096;
    uint32_t xbox_va = xbox_HeapAlloc(size, align);
    contiguous_note(xbox_va, size);
    (void)low; (void)high; (void)prot;

    g_eax = xbox_va;
}

/* ── MmFreeContiguousMemory (ordinal 171) ─────────────────
 * VOID MmFreeContiguousMemory(PVOID BaseAddress)
 */
static void bridge_MmFreeContiguousMemory(void)
{
    uint32_t addr = STACK_ARG(0);
    xbox_HeapFree(addr);
    g_eax = 0;
}

/* ── NtAllocateVirtualMemory (ordinal 184) ────────────────
 * NTSTATUS NtAllocateVirtualMemory(PVOID *BaseAddress, ULONG ZeroBits,
 *     PULONG AllocationSize, ULONG AllocationType, ULONG Protect)
 */
static void bridge_NtAllocateVirtualMemory(void)
{
    uint32_t base_ptr = STACK_ARG(0);  /* PVOID* in Xbox VA */
    uint32_t zero_bits = STACK_ARG(1);
    uint32_t size_ptr = STACK_ARG(2);  /* PULONG in Xbox VA */
    uint32_t alloc_type = STACK_ARG(3);
    uint32_t protect = STACK_ARG(4);

    /* Read the requested size from Xbox memory */
    uint32_t size = size_ptr ? BRIDGE_MEM32(size_ptr) : 0;
    /* Read the base address hint (0 = let kernel choose) */
    uint32_t base_hint = base_ptr ? BRIDGE_MEM32(base_ptr) : 0;

    if (g_kernel_call_count <= 200) {
    }

    if (size == 0) {
        g_eax = 0xC0000045u; /* STATUS_INVALID_PAGE_PROTECTION */
        return;
    }

    /*
     * Xbox NtAllocateVirtualMemory supports two modes:
     * - MEM_RESERVE (0x2000): Reserve virtual address space
     * - MEM_COMMIT  (0x1000): Commit pages within a reserved region
     * - MEM_RESERVE|MEM_COMMIT (0x3000): Both in one call
     *
     * Our Xbox heap (bump allocator) always commits memory immediately,
     * so MEM_COMMIT on an already-reserved region is a no-op.
     * Only allocate new memory when MEM_RESERVE is requested.
     */
    if (base_hint != 0 && (alloc_type & 0x2000) == 0) {
        /* MEM_COMMIT only, on an already-reserved region.
         * The memory is already committed by our bump allocator.
         * Don't change the base address - just return success. */
        if (g_kernel_call_count <= 200) {
        }
        g_eax = 0; /* STATUS_SUCCESS */
        return;
    }

    /* Allocate from Xbox heap (MEM_RESERVE or MEM_RESERVE|MEM_COMMIT) */
    uint32_t xbox_va = xbox_HeapAlloc(size, 4096);
    if (!xbox_va) {
        g_eax = 0xC0000017u; /* STATUS_NO_MEMORY */
        return;
    }

    /* Write back the allocated address and actual size */
    if (base_ptr) BRIDGE_MEM32(base_ptr) = xbox_va;
    if (size_ptr) BRIDGE_MEM32(size_ptr) = size;

    g_eax = 0; /* STATUS_SUCCESS */
}

/* ── NtFreeVirtualMemory (ordinal 199) ────────────────────
 * NTSTATUS NtFreeVirtualMemory(PVOID *BaseAddress, PULONG FreeSize,
 *     ULONG FreeType)
 */
static void bridge_NtFreeVirtualMemory(void)
{
    uint32_t base_ptr = STACK_ARG(0);
    uint32_t size_ptr = STACK_ARG(1);
    uint32_t free_type = STACK_ARG(2);
    uint32_t base = base_ptr ? BRIDGE_MEM32(base_ptr) : 0;

    /* The region came from xbox_HeapAlloc (see bridge_NtAllocateVirtualMemory),
     * so it must go back to the guest heap. The old code passed the GUEST VA
     * to the host VirtualFree, which can never match a guest block, so every
     * MEM_RELEASE leaked. Only MEM_RELEASE (0x8000) returns the block; a
     * MEM_DECOMMIT of part of a region is left committed (the guest heap has
     * no page granularity), which the no-op MEM_COMMIT path already assumes. */
    if (base >= XBOX_HEAP_BASE && base < XBOX_LOW_END) {
        if (free_type & 0x8000u) {
            xbox_HeapFree(base);
            BRIDGE_MEM32(base_ptr) = 0;
        }
        g_eax = 0; /* STATUS_SUCCESS */
        return;
    }
    g_eax = (uint32_t)xbox_NtFreeVirtualMemory(
        XBOX_TO_NATIVE(base_ptr), XBOX_TO_NATIVE(size_ptr), free_type);
}

/* ── ExAllocatePool / ExAllocatePoolWithTag (ordinals 15, 16) ─
 * Must allocate from Xbox heap so the returned pointer is an Xbox VA
 * that can be accessed via MEM32(). Native HeapAlloc returns 64-bit
 * pointers that get truncated and produce garbage Xbox VAs.
 */
static void bridge_ExAllocatePool(void)
{
    uint32_t size = STACK_ARG(0);
    uint32_t xbox_va = xbox_HeapAlloc(size, 16);

    if (g_kernel_call_count <= 200) {
    }

    g_eax = xbox_va;
}

static void bridge_ExAllocatePoolWithTag(void)
{
    uint32_t size = STACK_ARG(0);
    uint32_t tag = STACK_ARG(1);
    uint32_t xbox_va = xbox_HeapAlloc(size, 16);

    if (g_kernel_call_count <= 200) {
    }

    g_eax = xbox_va;
}

/* ── KfRaiseIrql / KfLowerIrql (ordinals 160, 161) ────── */
static void bridge_KfRaiseIrql(void)
{
    uint32_t new_irql = g_ecx;   /* fastcall: the stack holds no argument */
    g_eax = (uint32_t)xbox_KfRaiseIrql((UCHAR)new_irql);
}

static void bridge_KfLowerIrql(void)
{
    uint32_t new_irql = g_ecx;   /* fastcall: the stack holds no argument */
    xbox_KfLowerIrql((UCHAR)new_irql);
    g_eax = 0;
}

/* ── KeRaiseIrqlToDpcLevel (ordinal 129) ─────────────────── */
static void bridge_KeRaiseIrqlToDpcLevel(void)
{
    g_eax = (uint32_t)xbox_KeRaiseIrqlToDpcLevel();
}

/* ── RtlInitializeCriticalSection / Enter / Leave (ordinals 291, 277, 294) ─ */
static void bridge_RtlInitializeCriticalSection(void)
{
    uint32_t cs_va = STACK_ARG(0);
    xbox_RtlInitializeCriticalSection(XBOX_TO_NATIVE(cs_va));
    g_eax = 0;
}

static void bridge_RtlEnterCriticalSection(void)
{
    uint32_t cs_va = STACK_ARG(0);
    xbox_RtlEnterCriticalSection(XBOX_TO_NATIVE(cs_va));
    g_eax = 0;
}

static void bridge_RtlLeaveCriticalSection(void)
{
    uint32_t cs_va = STACK_ARG(0);
    xbox_RtlLeaveCriticalSection(XBOX_TO_NATIVE(cs_va));
    g_eax = 0;
}

/* ── RtlInitAnsiString (ordinal 289) ──────────────────────
 * VOID RtlInitAnsiString(PANSI_STRING DestinationString, PCSZ SourceString)
 * Initializes an ANSI_STRING (Length=strlen, MaximumLength=Length+1, Buffer=SourceString).
 * The CRI ADXF middleware calls this to build the filename ANSI_STRING immediately before
 * NtOpenFile (ord 202); without it the ANSI_STRING is uninitialized stack garbage and the
 * loadfile.afs open fails with a malformed OBJECT_ATTRIBUTES. Store the Xbox VA in Buffer
 * (not a native pointer) so NtOpenFile's bridge_get_xbox_path resolves it correctly. */
static void bridge_RtlInitAnsiString(void)
{
    uint32_t dst_va = STACK_ARG(0);
    uint32_t src_va = STACK_ARG(1);
    uint16_t len = 0;
    if (src_va)
        len = (uint16_t)strlen((const char *)XBOX_TO_NATIVE(src_va));
    if (dst_va) {
        BRIDGE_MEM16(dst_va + 0) = len;                                /* Length */
        BRIDGE_MEM16(dst_va + 2) = src_va ? (uint16_t)(len + 1) : 0;   /* MaximumLength */
        BRIDGE_MEM32(dst_va + 4) = src_va;                             /* Buffer (Xbox VA) */
    }
    g_eax = 0;
}

/* ── KeQueryPerformanceCounter / Frequency (ordinals 126, 127) ─ */
static void bridge_KeQueryPerformanceCounter(void)
{
    /* Tight-poll detector: DOA3's DSOUND stream service loops on QPC waiting
     * for APU voice positions our emulation never advances (stalled the boot
     * after the warning screen for minutes). When polled in a hot loop,
     * fast-forward the returned time and yield to keep the CRI/render fibers
     * alive — the wait's deadline math then expires quickly.
     * item 100 (DETERMINISM): the old fast path gated on polls-per-OS-tick
     * (GetTickCount64) — host-speed dependent, so WHICH path tripped varied
     * run-to-run and machine-to-machine (one of item 99's timing dice). A hot
     * QPC loop makes (nearly) ONLY QPC kernel calls, so detect it by
     * CONSECUTIVE kernel-call numbers instead — same trigger point, no wall
     * clock. Yield PRIMARY-ONLY (worker yields here killed boot — bisected;
     * a worker hot loop still exits via the time boost alone). */
    static uint64_t s_boost = 0;
    static uint32_t s_consec = 0;
    static long long s_last_call = -2;   /* 64-bit: see g_kernel_call_count */
    static uint32_t s_run = 0;      /* every-Nth-poll fallback, never reset */
    static uint32_t s_epoch = 0;
    int hot = 0;
    if (s_epoch != xbox_det_epoch()) {
        /* A netplay session started or ended: both machines must begin the
         * session with the same poll history, so it cannot carry over. */
        s_epoch = xbox_det_epoch();
        s_consec = 0;
        s_run = 0;
        s_last_call = -2;
    }
    if (g_xbox_det_active) {
        /* Netplay session: the same hot-poll rules, kept per fiber. The CRI
         * audio workers poll QPC as often as their streaming work demands,
         * which depends on where the menu music was when the session began;
         * counted together with the game thread's polls (and adding to one
         * shared boost) that moved the game thread's time and yields. Each
         * fiber now sees frame time plus only its own boost. */
        extern int xbox_fiber_is_primary(void);
        uint64_t dv;
        /* The poll history must rewind with time, not survive in bridge
         * statics and change the first post-restore boost/yield decision. */
        if (xbox_det_qpc_poll()) {
            /* The game thread's poll loops wait on worker results (loads):
             * let the workers finish everything, so the number of polls --
             * and with it the boost, which reaches the game's frame delta
             * time (sub_000A06D0 -> 0x85B9C0) -- is the same everywhere. */
            if (xbox_fiber_active() && xbox_fiber_is_primary()) xbox_fiber_run_workers_idle(1024);
        }
        dv = xbox_det_qpc();
        g_eax = (uint32_t)(dv & 0xFFFFFFFFu);
        g_edx = (uint32_t)(dv >> 32);
        return;
    }
    if ((long long)g_kernel_call_count <= s_last_call + 2) {   /* tolerate 1 interleaved call
                                                     * (e.g. QPC+QueryFrequency loops) */
        if (++s_consec > 150) hot = 1;   /* >150 near-back-to-back QPC calls = hot loop */
    } else {
        s_consec = 0;
    }
    s_last_call = (long long)g_kernel_call_count;
    if (hot) {
        s_boost += 733333;   /* +~10ms of 73.3MHz Xbox QPC ticks per poll */
        {
            extern int xbox_fiber_is_primary(void);
            if (xbox_fiber_active() && xbox_fiber_is_primary()) xbox_fiber_yield();
        }
        s_run = 0;
    } else if (++s_run >= 2048) {
        /* deterministic companion: even when the per-tick gate never trips
         * (slower iteration in interactive sessions), a sustained QPC poll
         * run still gets a scheduling point + time boost. PRIMARY ONLY —
         * yields from CRI worker fibers break the boot handshakes (bisected;
         * the unguarded version of this exact yield killed boot). */
        s_boost += 733333;
        {
            extern int xbox_fiber_is_primary(void);
            if (xbox_fiber_active() && xbox_fiber_is_primary()) xbox_fiber_yield();
        }
        s_run = 0;
    }
    LARGE_INTEGER li = xbox_KeQueryPerformanceCounter();
    uint64_t v = (uint64_t)li.QuadPart + s_boost + xbox_det_qpc_offset();
    g_eax = (uint32_t)(v & 0xFFFFFFFFu);
    g_edx = (uint32_t)(v >> 32);
}

static void bridge_KeQueryPerformanceFrequency(void)
{
    LARGE_INTEGER li = xbox_KeQueryPerformanceFrequency();
    g_eax = (uint32_t)li.LowPart;
    g_edx = (uint32_t)li.HighPart;
}

/* ── KeQuerySystemTime (ordinal 128) ─────────────────────── */
static void bridge_KeQuerySystemTime(void)
{
    uint32_t time_ptr = STACK_ARG(0);
    if (g_xbox_det_active && time_ptr) {
        uint64_t ft = xbox_det_filetime();   /* netplay session clock */
        BRIDGE_MEM32(time_ptr) = (uint32_t)ft;
        BRIDGE_MEM32(time_ptr + 4) = (uint32_t)(ft >> 32);
    } else {
        xbox_KeQuerySystemTime(XBOX_TO_NATIVE(time_ptr));
    }
    g_eax = 0;
}

/* ── MmQueryStatistics (ordinal 181) ─────────────────────── */
static void bridge_MmQueryStatistics(void)
{
    uint32_t stats_ptr = STACK_ARG(0);
    g_eax = (uint32_t)xbox_MmQueryStatistics(XBOX_TO_NATIVE(stats_ptr));
}

/* ── NtCreateEvent (ordinal 189) ─────────────────────────── */
static void bridge_NtCreateEvent(void)
{
    uint32_t handle_ptr = STACK_ARG(0);
    uint32_t obj_attr_ptr = STACK_ARG(1);
    uint32_t event_type = STACK_ARG(2);
    uint32_t initial_state = STACK_ARG(3);

    /* Use local HANDLE to avoid 8-byte write to 4-byte Xbox memory slot.
     * On x64, HANDLE is 8 bytes but Xbox expects 4-byte handles. */
    HANDLE local_handle = NULL;
    NTSTATUS status = xbox_NtCreateEvent(
        &local_handle,
        XBOX_TO_NATIVE(obj_attr_ptr),
        event_type, initial_state);

    if (handle_ptr) {
        BRIDGE_MEM32(handle_ptr) = (uint32_t)(uintptr_t)local_handle;
    }


    g_eax = (uint32_t)status;
}

/* ── KeSynchronizeExecution (ordinal 153) ─────────────────
 * BOOLEAN KeSynchronizeExecution(PKINTERRUPT, PKSYNCHRONIZE_ROUTINE, PVOID ctx):
 * runs the routine with the interrupt masked and returns its result. The
 * guest code here only ever runs on the game thread, so nothing can preempt
 * the routine and a plain guest call is the whole job. DirectSound's completion DPC (0x1C8D05) uses this to
 * collect the ISR's status bits (0x1C8478); with no bridge it got 0 and never
 * drained a finished buffer, so every one-shot sound effect kept its slot. */
static void bridge_KeSynchronizeExecution(void)
{
    uint32_t routine = STACK_ARG(1), context = STACK_ARG(2);
    recomp_func_t fn = recomp_lookup_manual(routine);
    if (!fn) fn = recomp_lookup(routine);
    if (!fn) {
        g_eax = 0;
        return;
    }
    {
        uint32_t saved_esp = g_esp;
        g_esp -= 4; BRIDGE_MEM32(g_esp) = context;
        g_esp -= 4; BRIDGE_MEM32(g_esp) = 0;          /* dummy return address */
        fn();
        g_esp = saved_esp;                           /* stdcall ret 4 */
    }
    g_eax &= 0xFF;                                   /* BOOLEAN */
}

/* ── KeSetEvent (ordinal 145) ──────────────────────────────
 * Set the KEVENT's signal-state and wake any fiber blocked on it (the CRI worker
 * that's parked in KeWaitForSingleObject). Returns the previous signal-state. */
static void bridge_KeSetEvent(void)
{
    uint32_t event_ptr = STACK_ARG(0);
    int32_t prev = event_ptr ? (int32_t)BRIDGE_MEM32(event_ptr + 4) : 0;
    if (event_ptr) BRIDGE_MEM32(event_ptr + 4) = 1;        /* signaled */
    if (xbox_fiber_active() && event_ptr) xbox_fiber_wake(event_ptr);
    g_eax = (uint32_t)prev;
}

/* ── KeWaitForSingleObject (ordinal 159) ───────────────────
 * Fiber-cooperative, event-accurate wait. cxbx shows DOA3's CRI worker thread
 * BLOCKS here on a KEVENT until the main thread signals it with KeSetEvent, then
 * wakes and opens loadfile.afs. We model that: block the current fiber on the event
 * VA until its DISPATCHER_HEADER signal-state (obj+4) goes positive (set by
 * KeSetEvent -> xbox_fiber_wake). SynchronizationEvent (Type byte at obj+0 == 1)
 * auto-resets on consumption. The big spin cap is a deadlock safety net only. */
static int g_kwait_log = 0;
static void bridge_KeWaitForSingleObject(void)
{
    uint32_t obj = STACK_ARG(0);
    uint32_t timeout_ptr = STACK_ARG(4);
    int infinite = (timeout_ptr == 0);
    if (g_kwait_log < 30) {
        uint32_t tlo = timeout_ptr ? BRIDGE_MEM32(timeout_ptr) : 0;
        uint32_t thi = timeout_ptr ? BRIDGE_MEM32(timeout_ptr + 4) : 0;
        g_kwait_log++;
    }
    if (xbox_fiber_active() && obj && obj == doa3_vblank_event_va()) {
        /* D3D vblank event: on hardware the GPU vblank interrupt signals it
         * every 16.7ms, so an INFINITE wait always returns. We have no GPU
         * interrupt; only boot-time diagnostic wrappers pulsed it, and once
         * those went quiet the main thread parked here forever (frame counter
         * froze at 1801, the whole XAPI task system starved). Model "vblank
         * always fires": yield once so other fibers get their slice, then
         * report the wait satisfied. */
        /* Netplay session: the workers finish all queued work here, so a load
         * wait loop takes the same number of vblanks on every machine. */
        /* The ADX vsync server (sub_0016A570) takes exactly one vblank per
         * lockstep frame: spinning it here ticked the stream ~1000 times a
         * frame and the music stopped reading. The file server keeps
         * finishing all queued I/O inside the frame, so a load completes on
         * the same frame on both machines whatever music was in flight. */
#ifdef DOA3_XBE_ID_USA
        if (g_xbox_det_active && xbox_fiber_current_ctx1() == 0x0016A570u)
            xbox_fiber_block(XBOX_DET_VBLANK_KEY);
        else
#else
        /* Worker threads wait for a real vertical blank. Answering at once
         * ran CRI's vsync and mwPly threads (0x1926F0/0x192760) millions of
         * times a second, and ADX counts its stall check in server ticks: the
         * intro movie's ADX stream saw "no progress for 5 x svrfreq ticks"
         * within microseconds, set error -2 (ADXT_ExecErrChk, 0x19634F) and
         * Sofdec aborted the movie with SFD ERROR(FF000C09) (thirtieth run). */
        if (!g_xbox_det_active && !xbox_fiber_is_primary() && !xbox_fiber_is_coroutine())
            xbox_fiber_vblank_wait();
        /* doa3.1-rollback.8: under the controlled clock the same workers
         * take one vblank per xbox_det_frame, like the USA build's vsync
         * server. A plain yield here ran them on every idle lap and the
         * music stopped on ADX's stall check. */
        else if (g_xbox_det_active && !xbox_fiber_is_primary() && !xbox_fiber_is_coroutine())
            xbox_fiber_block(XBOX_DET_VBLANK_KEY);
        else
#endif
        if (g_xbox_det_active && (xbox_fiber_is_primary() || xbox_fiber_is_coroutine()))
            xbox_fiber_run_workers_idle(1024);
        else xbox_fiber_yield();
        BRIDGE_MEM32(obj + 4) = 0;
        /* Run the CRI server pump on each vblank wait: on hardware the ADXM
         * user callbacks fire from the vsync interrupt, so game-side wait
         * loops ("wait vblank; poll movie status") make progress WITHOUT
         * presenting. Our pump used to live only in the Present path ->
         * those loops livelocked (item 79). Re-entrancy handled inside. */
        if (xbox_fiber_is_primary() || xbox_fiber_is_coroutine()) {
            extern void doa3_pump_cri_servers(void);
            doa3_pump_cri_servers();
        }
        {
            static uint64_t s_vbw = 0;
            if ((++s_vbw % 100000ull) == 0) {
                void *bt[14];
                USHORT nf = CaptureStackBackTrace(1, 14, bt, NULL);
            }
        }
        /* Also advance the D3D vblank COUNTER (device+0x820): the game's
         * frame-pacing loops (e.g. the movie blit throttle) wait the vblank
         * event N times and read the counter to see time pass; without the
         * bump they spin forever inside the frame (Present never runs, so
         * the SetFence-wrapper vblank emulation cannot advance it either). */
        {
            uint32_t cnt = doa3_vblank_count_va();
            if (cnt) BRIDGE_MEM32(cnt) = BRIDGE_MEM32(cnt) + 1;
        }
        g_eax = 0;
        return;
    }
    if (xbox_fiber_active() && obj) {
        long budget = 200000;   /* timed-wait yield budget before STATUS_TIMEOUT */
        for (;;) {
            int32_t sig = (int32_t)BRIDGE_MEM32(obj + 4);   /* SignalState */
            if (sig > 0) {
                /* Consume the signal for SynchronizationEvents (auto-reset)
                 * AND for the D3D vblank event (0x001C2CF0): it is a
                 * notification event that our port pulses but nothing ever
                 * resets, so the CRI ADX master server's per-tick wait
                 * succeeded instantly forever — a hot resume/suspend spin
                 * (600M+ kernel calls) that starved the render loop to 3 fps
                 * once the Sofdec movie player started. (A blanket consume
                 * broke real notification-event handshakes — the CRI I/O
                 * worker's work-pending event must STAY signaled.) */
                if ((BRIDGE_MEM8(obj) & 0xFF) == 1)  /* bisect: vblank consume off */
                    BRIDGE_MEM32(obj + 4) = 0;
                g_eax = 0;                                  /* STATUS_WAIT_0 */
                return;
            }
            if (infinite) {
                xbox_fiber_block(obj);                      /* block until KeSetEvent wakes us */
            } else {
                if (--budget <= 0) { g_eax = 0x00000102u; return; } /* STATUS_TIMEOUT */
                xbox_fiber_yield();                         /* stay runnable, re-check */
            }
        }
    }
    g_eax = 0;
}

/* ── NtYieldExecution (ordinal 238) ──────────────────────── */
static void bridge_NtYieldExecution(void)
{
    g_eax = (uint32_t)xbox_NtYieldExecution();
}

/* ── MmGetPhysicalAddress (ordinal 173) ──────────────────── */
static void bridge_MmGetPhysicalAddress(void)
{
    uint32_t addr = STACK_ARG(0);
    /* Xbox uses identity mapping (physical == virtual) for the lower 64MB.
     * Just return the Xbox VA as-is. Don't call xbox_MmGetPhysicalAddress
     * which would return a native pointer. */
    g_eax = addr;
}

/* ── MmSetAddressProtect (ordinal 182) ───────────────────── */
static void bridge_MmSetAddressProtect(void)
{
    uint32_t addr = STACK_ARG(0);
    uint32_t size = STACK_ARG(1);
    uint32_t prot = STACK_ARG(2);

    xbox_MmSetAddressProtect(XBOX_TO_NATIVE(addr), size, prot);
    g_eax = 0;
}

/* ── AvSetDisplayMode (ordinal 3) ────────────────────────── */
static void bridge_AvSetDisplayMode(void)
{
    uint32_t addr = STACK_ARG(0);
    uint32_t step = STACK_ARG(1);
    uint32_t mode = STACK_ARG(2);
    uint32_t format = STACK_ARG(3);
    uint32_t pitch = STACK_ARG(4);
    uint32_t fb = STACK_ARG(5);

    xbox_AvSetDisplayMode(XBOX_TO_NATIVE(addr), step, mode, format, pitch, fb);
    g_eax = 0;
}

/* ── PsTerminateSystemThread (ordinal 258) ───────────────
 * VOID PsTerminateSystemThread(NTSTATUS ExitStatus)
 *
 * On real Xbox, this terminates the calling thread (never returns).
 * In our recompiled version, threads run synchronously, so we just
 * return. The caller (sub_001D1818) handles this gracefully.
 */
static void bridge_PsTerminateSystemThread(void)
{
    uint32_t exit_status = STACK_ARG(0);


    g_eax = exit_status;
    /* On real Xbox this never returns (the thread is destroyed). In the fiber
     * model, end the current worker fiber and switch away — otherwise control
     * returns to the caller (sub_00164B6F) which then hits its int3. No-op on the
     * primary fiber, where we fall through and return normally. */
    xbox_fiber_exit();
}

/* ── NtSuspendThread (ordinal 231) ─────────────────────────
 * NTSTATUS NtSuspendThread(HANDLE Thread, PULONG PreviousSuspendCount)
 * DOA3's CRI worker self-suspends (NtSuspendThread on its own handle) at the end
 * of each loop iteration to wait for the next I/O request; the main thread later
 * NtResumeThread's it. The real call blocks; modeled here by parking this fiber on
 * its thread handle until xbox_fiber_wake(handle) (NtResumeThread). */
static void bridge_NtSuspendThread(void)
{
    uint32_t handle = STACK_ARG(0);
    uint32_t prev_va = STACK_ARG(1);
    if (prev_va) BRIDGE_MEM32(prev_va) = 0;
    /* Only a CRI worker thread self-suspends to wait for work. The main thread and
     * the XAPI game-task coroutines suspend OTHER threads (e.g. pausing background
     * streaming) — blocking the CALLER there parks the game forever (all fake
     * thread handles are identical, so treat any non-worker caller as suspending
     * someone else and no-op). */
    {
        extern int xbox_fiber_is_coroutine(void);
        if (xbox_fiber_active() && !xbox_fiber_is_primary() && !xbox_fiber_is_coroutine()) {
            /* A thread can run before its creator has stored its handle: our
             * workers start READY, while on hardware XAPI creates them
             * suspended. 3.1's ADXM group-5 thread (0x1927D0) then suspends
             * itself through the still-zero [0xC80078]; parked on a handle no
             * resume names, it never ran again and the game task spun in
             * 0x192640 waiting for it (twenty-fifth run). Treat a zero or
             * current-thread handle as the caller's own thread handle (the
             * shared 0xBEEF0001, see PsCreateSystemThreadEx). */
            if (handle == 0 || handle == 0xFFFFFFFEu) {
                static int s_logged;
                if (s_logged < 4) { s_logged++;
                    fprintf(stderr, "[FIBER] fiber %d self-suspends through handle %08X; parked on its own thread handle\n",
                            xbox_fiber_current(), handle); fflush(stderr); }
#if defined(DOA3_XBE_ID_USA)
                handle = 0xBEEF0001u;
#else
                handle = xbox_fiber_current_xhandle();
#endif
            }
#if defined(DOA3_XBE_ID_USA)
            xbox_fiber_block(handle);
#else
            /* Only a thread suspending ITSELF waits here; suspending another
             * thread (ADXM's idle thread at every lock release) is ignored. */
            if (handle == xbox_fiber_current_xhandle())
                xbox_fiber_block(handle);
#endif
        }
    }
    g_eax = 0;
}

/* ── NtResumeThread (ordinal 224) ──────────────────────────
 * NTSTATUS NtResumeThread(HANDLE Thread, PULONG PreviousSuspendCount)
 * Wake the fiber parked on this thread handle (the suspended CRI worker). */
static void bridge_NtResumeThread(void)
{
    uint32_t handle = STACK_ARG(0);
    uint32_t prev_va = STACK_ARG(1);
    static unsigned s_rn = 0;
    if (prev_va) BRIDGE_MEM32(prev_va) = 0;
    if (++s_rn <= 8 || (s_rn % 200000) == 0) {
    }
    if (xbox_fiber_active()) {
        extern int xbox_fiber_is_coroutine(void);
        extern int xbox_fiber_is_primary(void);
        extern int xbox_fiber_run_thread(uint32_t xhandle);
        /* item 100: do NOT add "resume credits" for resumes that wake nobody —
         * tried twice (unconditional, then wake_count==0-gated) and BOTH
         * collapsed playback: the ADXM protocol retries resumes against an
         * already-running server hundreds of times/frame, so any credit
         * scheme keeps the sfdec servers from ever parking (one worker then
         * monopolizes the scheduler). Lost resumes are healed by the
         * protocol's own retries; the one place the retries STOP (main stuck
         * in the sub_00169150 mount poll) is covered by the gated
         * [MOUNTNUDGE] in that wrapper. */
        xbox_fiber_wake(handle ? handle : 0xFFFFFFFFu);
        /* Scheduling: the resumed thread must actually RUN, or resume-poll
         * loops spin forever.
         *  - game-task coroutines: general yield (proven since item 42).
         *  - the PRIMARY fiber: a DIRECTED handoff to the resumed thread's
         *    fiber only (xbox_fiber_run_thread) — the ADXM lock acquire in
         *    the per-frame server pump resumes the parked CRI server thread
         *    and retries; without running that fiber the retry loop spun
         *    2+ billion kernel calls in interactive launches (evidence:
         *    user's doa3_log.txt). A GENERAL yield here regressed playback
         *    (other fibers re-entered CRI code mid-pump) — do not widen.
         *  - CRI worker fibers: no scheduling point — a yield here deadlocks
         *    the boot-time master<->worker handshake (bisected). */
        /* rollback.56: not from a converted task's step (first 64 calls of
         * the step): CRI's ADXM lock resumes its server thread on every
         * sound a task starts or stops, and that handoff from inside the
         * step kept F5/F9 refused through GET READY. The server runs at the
         * task's next yield instead; a real resume-poll loop still yields
         * once past the budget. */
        extern int xbox_fiber_task_step_lookup(void);
        if (xbox_fiber_is_coroutine()) {
            if (!xbox_fiber_task_step_lookup()) xbox_fiber_yield();
        } else if (xbox_fiber_is_primary())
            xbox_fiber_run_thread(handle);
    }
    g_eax = 0;
}

/* ── HalReadSMCTrayState (ordinal 47) ─────────────────────
 * VOID HalReadSMCTrayState(PDWORD TrayState, PDWORD TrayStateChangeCount)
 *
 * Returns DVD tray state. 0x10 = no disc, 0x14 = tray closed with disc.
 */
static void bridge_HalReadSMCTrayState(void)
{
    uint32_t state_ptr = STACK_ARG(0);
    uint32_t count_ptr = STACK_ARG(1);

    if (state_ptr) BRIDGE_MEM32(state_ptr) = 0x10;  /* No disc */
    if (count_ptr) BRIDGE_MEM32(count_ptr) = 0;
    g_eax = 0;
}

/* ── KeInitializeDpc (ordinal 107) ────────────────────────
 * VOID KeInitializeDpc(PKDPC Dpc, PKDEFERRED_ROUTINE DeferredRoutine,
 *                       PVOID DeferredContext)
 *
 * Initializes a DPC object. The Xbox KDPC structure is 32 bytes.
 * We zero it and set the routine and context pointers.
 */
static void bridge_KeInitializeDpc(void)
{
    uint32_t dpc_va = STACK_ARG(0);
    uint32_t routine = STACK_ARG(1);
    uint32_t context = STACK_ARG(2);

    /* Zero the structure (32 bytes) */
    memset(XBOX_TO_NATIVE(dpc_va), 0, 32);

    /* Set Type (0x13 = DpcObject) and fields */
    BRIDGE_MEM16(dpc_va + 0) = 0x13;   /* Type */
    BRIDGE_MEM32(dpc_va + 12) = routine; /* DeferredRoutine */
    BRIDGE_MEM32(dpc_va + 16) = context; /* DeferredContext */
    g_eax = 0;
}

/* ── KeInitializeTimerEx (ordinal 113) ────────────────────
 * VOID KeInitializeTimerEx(PKTIMER Timer, TIMER_TYPE Type)
 *
 * Initializes a timer object. Xbox KTIMER is 40 bytes.
 */
static void bridge_KeInitializeTimerEx(void)
{
    uint32_t timer_va = STACK_ARG(0);
    uint32_t type = STACK_ARG(1);

    /* Zero the structure (40 bytes) */
    memset(XBOX_TO_NATIVE(timer_va), 0, 40);

    /* Set Type (0x08 = TimerNotificationObject, 0x09 = TimerSynchronizationObject) */
    BRIDGE_MEM16(timer_va + 0) = (uint16_t)(0x08 + (type & 1));
    g_eax = 0;
}

/* ── KeSetTimer / KeSetTimerEx (ordinal 149/150) ──────────
 * BOOLEAN KeSetTimer(PKTIMER Timer, LARGE_INTEGER DueTime, PKDPC Dpc)
 *
 * Sets a timer. We don't actually start timers - just record the state.
 * Returns FALSE (timer was not already set).
 */
static void bridge_KeSetTimer(void)
{
    /* Timer functionality is not needed for basic execution.
     * Return FALSE = timer was not previously set. */
    g_eax = 0;
}

/* ── Ordinal 24 ───────────────────────────────────────────
 * Named ExQueryPoolBlockSize in this table, but every DOA3 caller pushes the
 * five arguments of ExQueryNonVolatileSetting(ValueIndex, &Type, &Value,
 * ValueLength, &ResultLength) -- sub_00163C84/CB1/CDA/D05/D49 are XAPI's
 * XGetLanguage / XGetAVPack / XGetVideoFlags / XGetAudioFlags / parental
 * getters. The stub writes nothing, so each getter reads back whatever its
 * `push ecx` left in the value slot.
 *
 * Only XC_VIDEO (index 8) is answered, from the video settings: bit 16 is
 * XC_VIDEO_FLAGS_WIDESCREEN, which switches the game to its own widescreen
 * projection. The other indices keep the old behaviour.
 */
extern unsigned video_xc_video_value(void);
static void bridge_ExQueryPoolBlockSize(void)
{
    uint32_t index = STACK_ARG(0);
    if (index == 8 && STACK_ARG(2)) {
        BRIDGE_MEM32(STACK_ARG(2)) = video_xc_video_value();
        if (STACK_ARG(1)) BRIDGE_MEM32(STACK_ARG(1)) = 4;   /* REG_DWORD */
        if (STACK_ARG(4)) BRIDGE_MEM32(STACK_ARG(4)) = 4;
    }
    g_eax = 0;
}

/* ── RtlNtStatusToDosError (ordinal 301) ─────────────────
 * ULONG RtlNtStatusToDosError(NTSTATUS Status)
 *
 * Converts an NTSTATUS to a Win32 error code.
 */
static void bridge_RtlNtStatusToDosError(void)
{
    uint32_t status = STACK_ARG(0);

    /* Simple mapping of common status codes */
    switch (status) {
    case 0x00000000: g_eax = 0; break;          /* STATUS_SUCCESS → ERROR_SUCCESS */
    case 0xC0000034: g_eax = 2; break;          /* STATUS_OBJECT_NAME_NOT_FOUND → ERROR_FILE_NOT_FOUND */
    case 0xC000003A: g_eax = 3; break;          /* STATUS_OBJECT_PATH_NOT_FOUND → ERROR_PATH_NOT_FOUND */
    case 0xC0000022: g_eax = 5; break;          /* STATUS_ACCESS_DENIED → ERROR_ACCESS_DENIED */
    case 0xC0000008: g_eax = 6; break;          /* STATUS_INVALID_HANDLE → ERROR_INVALID_HANDLE */
    case 0xC0000017: g_eax = 8; break;          /* STATUS_NO_MEMORY → ERROR_NOT_ENOUGH_MEMORY */
    case 0xC000000D: g_eax = 87; break;         /* STATUS_INVALID_PARAMETER → ERROR_INVALID_PARAMETER */
    default:         g_eax = 317; break;         /* ERROR_MR_MID_NOT_FOUND (generic) */
    }
}

/* ── File I/O bridge helpers ─────────────────────────────── */

/*
 * Xbox structures use 32-bit pointers. On Win64, the C structs
 * (XBOX_OBJECT_ATTRIBUTES, etc.) have 64-bit pointers, so we can't
 * cast Xbox memory to them directly. Instead, parse the 32-bit
 * Xbox layout manually:
 *
 * XBOX_OBJECT_ATTRIBUTES (12 bytes):
 *   offset 0: RootDirectory  (uint32_t)
 *   offset 4: ObjectName     (uint32_t, Xbox VA to ANSI_STRING)
 *   offset 8: Attributes     (uint32_t)
 *
 * XBOX_ANSI_STRING (8 bytes):
 *   offset 0: Length          (uint16_t)
 *   offset 2: MaximumLength   (uint16_t)
 *   offset 4: Buffer          (uint32_t, Xbox VA to char[])
 *
 * XBOX_IO_STATUS_BLOCK (8 bytes):
 *   offset 0: Status          (uint32_t)
 *   offset 4: Information     (uint32_t)
 */

/* Extract the ANSI path string from an Xbox OBJECT_ATTRIBUTES.
 * Layout: +0 RootDirectory (HANDLE), +4 ObjectName (PANSI_STRING), +8 Attributes.
 * ANSI_STRING is a COUNTED string: Length (u16) bytes at Buffer, not necessarily
 * NUL-terminated. XAPI routinely passes a Length shorter than the buffer content
 * (e.g. FindFirstFileA opens the directory part "d:\" of "d:\loadfile.afs" with
 * Length=3), so the Length must be honored — returning the raw buffer opened the
 * wrong object. Copies into a static buffer valid until the next call. */
static const char* bridge_get_xbox_path(uint32_t obj_attrs_va)
{
    static char s_path[MAX_PATH];
    uint32_t ansi_str_va, buf_va;
    uint16_t len;
    if (!obj_attrs_va) return NULL;
    ansi_str_va = BRIDGE_MEM32(obj_attrs_va + 4);
    if (!ansi_str_va) {
        return NULL;
    }
    buf_va = BRIDGE_MEM32(ansi_str_va + 4);
    if (!buf_va) {
        return NULL;
    }
    len = BRIDGE_MEM16(ansi_str_va);
    if (len >= MAX_PATH) len = MAX_PATH - 1;
    memcpy(s_path, (const char*)XBOX_TO_NATIVE(buf_va), len);
    s_path[len] = '\0';
    return s_path;
}

/* Write NTSTATUS + Information into Xbox IO_STATUS_BLOCK */
static void bridge_write_iostatus(uint32_t ios_va, NTSTATUS status, uint32_t info)
{
    if (ios_va) {
        BRIDGE_MEM32(ios_va + 0) = (uint32_t)status;
        BRIDGE_MEM32(ios_va + 4) = info;
    }
}

/* Write a Win32 HANDLE into a 32-bit Xbox memory slot.
 * Win32 handles fit in 32 bits even on Win64. */
/* Guest file handles are opaque and never reused.
 *
 * Handing the guest raw Win32 HANDLE values lets Windows recycle a value the
 * guest still holds: a double-clicked boot issued 0x7F4 for d:\\voice.afs,
 * closed it, and Windows then gave the same 0x7F4 to the z:\\ directory
 * handle. The guest kept reading with its cached 0x7F4 and got
 * ERROR_INVALID_HANDLE from a directory forever -- 482,000 failed reads and a
 * boot that never finished. Which values get recycled depends on open/close
 * ordering, which is why it reproduced on a double-click but not on a
 * shell launch with redirected output.
 *
 * Publish a tagged, monotonically increasing id instead and keep the real
 * HANDLE in a table. A stale guest handle then resolves to a dead slot and
 * fails cleanly rather than aliasing a different live object. Values outside
 * the tagged range pass through untouched, so event/thread/synthetic handles
 * are unaffected. */
#define XFH_TAG   0x66000000u
#define XFH_MAX   16384   /* 2.0.1.14: was 4096 (ids are never reissued) */
static HANDLE s_fh[XFH_MAX];
static WCHAR  s_fh_path[XFH_MAX][MAX_PATH];
static unsigned char s_fh_write[XFH_MAX];   /* opened with write access */
static unsigned s_fh_next;
static unsigned char s_fh_mutable[XFH_MAX];
static int64_t s_fh_pos[XFH_MAX];
static unsigned char s_fh_dir[XFH_MAX];
static unsigned char s_fh_pos_valid[XFH_MAX];
static uint64_t s_fh_io_seq = 1, s_fh_io_gen = 1;
static uint64_t s_fh_epoch;
uint64_t xbox_stream_file_io_gen(void) { return s_fh_io_gen; }
static void xbox_fh_mark_dirty(uint32_t gh)
{
    if ((gh & 0xFF000000u) == XFH_TAG) {
        unsigned i = (gh & 0x00FFFFFFu) / 4u;
        if (i < XFH_MAX) s_fh_pos_valid[i] = 0;
    }
    s_fh_io_gen = ++s_fh_io_seq;
}
static int s_fh_untracked;
static uint32_t s_fh_first_untracked;
static const char *s_fh_untracked_reason;
static XboxStreamFiles *s_stream_files;
static uint32_t s_stream_clock_epoch;
static void stream_directory_handle_closed(HANDLE handle);
static void stream_directory_guard_end(void);

static void stream_files_changed(void)
{
    ++s_fh_epoch;
    stream_directory_guard_end();
    /* Drop pins before the normal operation, so an experimental checkpoint
     * never makes a legitimate open/write fail because of its sharing lease. */
    xbox_stream_files_end(s_stream_files);
}

/* Is any live guest handle writing this host path? (the wxCi cache
 * installer holds its z:\ target open for write while it copies) */
static int xbox_fh_has_writer(const WCHAR *win_path)
{
    unsigned i;
    for (i = 0; i < s_fh_next && i < XFH_MAX; i++)
        if (s_fh[i] && s_fh_write[i] && _wcsicmp(s_fh_path[i], win_path) == 0)
            return 1;
    return 0;
}

static uint32_t xbox_fh_publish(HANDLE h, const WCHAR *win_path)
{
    stream_files_changed();
    if (s_fh_next >= XFH_MAX) {
        if (!s_fh_untracked) {
            s_fh_first_untracked=(uint32_t)(uintptr_t)h;
            s_fh_untracked_reason="table-capacity";
        }
        s_fh_untracked=1;
        s_fh_io_gen = ++s_fh_io_seq;
        static int told = 0;
        if (!told) { told = 1;
             }
        return (uint32_t)(uintptr_t)h;
    }
    s_fh[s_fh_next] = h;
    s_fh_write[s_fh_next] = 0;
    s_fh_pos_valid[s_fh_next] = 0;
    s_fh_path[s_fh_next][0] = 0;
    if (win_path)
        wcsncpy_s(s_fh_path[s_fh_next], MAX_PATH, win_path, MAX_PATH - 1);
    s_fh_io_gen = ++s_fh_io_seq;
    return XFH_TAG | (uint32_t)(s_fh_next++ * 4u);
}

static HANDLE xbox_fh_resolve(uint32_t gh)
{
    if ((gh & 0xFF000000u) == XFH_TAG) {
        unsigned i = (gh & 0x00FFFFFFu) / 4u;
        if (i < XFH_MAX && s_fh[i])
            return s_fh[i];
        /* Retired id. The CRI partition setup closes its d: handles and
         * opens the z: cache equivalents, but one partition keeps reading
         * through its old d: handle -- a use-after-close in the guest that
         * raw Win32 handles used to hide, because Windows had recycled the
         * value to some other live file and the read returned that file's
         * bytes instead. Re-open the file this id actually named, so the
         * read gets the right data and boot proceeds. */
        if (i < XFH_MAX && s_fh_path[i][0]) {
            stream_files_changed();
            HANDLE r = CreateFileW(s_fh_path[i], GENERIC_READ,
                                   FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   NULL, OPEN_EXISTING,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
            if (r != INVALID_HANDLE_VALUE) {
                static int told = 0;
                s_fh[i] = r;
                s_fh_pos_valid[i] = 0;
                s_fh_io_gen = ++s_fh_io_seq;
                if (told < 8) { told++;
                     }
                return r;
            }
        }
        return INVALID_HANDLE_VALUE;
    }
    if (!s_fh_untracked) {
        s_fh_first_untracked=gh;
        s_fh_untracked_reason="raw-handle-resolve";
    }
    s_fh_untracked=1;
    s_fh_io_gen = ++s_fh_io_seq;
    stream_files_changed();
    return (HANDLE)(uintptr_t)gh;               /* not ours: unchanged */
}

static const WCHAR *xbox_fh_path(uint32_t gh)
{
    if ((gh & 0xFF000000u) == XFH_TAG) {
        unsigned i = (gh & 0x00FFFFFFu) / 4u;
        if (i < XFH_MAX) return s_fh_path[i];
    }
    return NULL;
}

static int xbox_fh_release(uint32_t gh)
{
    if ((gh & 0xFF000000u) == XFH_TAG) {
        unsigned i = (gh & 0x00FFFFFFu) / 4u;
        if (i < XFH_MAX && s_fh[i]) {
            stream_files_changed();
            { static int nrel = 0;
              if (nrel < 64) { nrel++;
                   } }
            stream_directory_handle_closed(s_fh[i]);
            CloseHandle(s_fh[i]);
            s_fh[i] = NULL;   /* id never reissued; path kept for reopen */
            s_fh_pos_valid[i] = 0;
            s_fh_io_gen = ++s_fh_io_seq;
        }
        return 1;
    }
    return 0;
}


static void bridge_write_handle(uint32_t handle_va, HANDLE h)
{
    if (handle_va)
        BRIDGE_MEM32(handle_va) = (uint32_t)(uintptr_t)h;
}

/* Read a Win32 HANDLE from a 32-bit Xbox memory slot */
static HANDLE bridge_read_handle(uint32_t va)
{
    return (HANDLE)(uintptr_t)BRIDGE_MEM32(va);
}

/* 1.0.4: memory-backed read-only files (kernel.h, xbox_vfile_provider).
 * Their guest handles carry their own tag, so none of the host-handle code
 * (resolve, stream pins, reopen of retired ids) ever sees them. Ids are never
 * reissued, as for host files. */
#define XVF_TAG 0x67000000u
#define XVF_MAX 1024
static xbox_vfile_provider s_vf_provider[4];   /* rollback.474: DOA2U's and DOA3++'s */
static struct { const unsigned char *data; uint32_t size, pos; unsigned char live; } s_vf[XVF_MAX];
static unsigned s_vf_next;
static void bridge_apc_queue(uint32_t ctx, uint32_t iosb, uint32_t bytes);
/* 2.0.1.11: netplay resimulates the frames that open, read and close memory
 * files (a DOA2U costume loaded as Survival's next opponent jumps in: seven
 * frames that could not be resimulated, each settling every prediction, and
 * the lockstep warm-up after them; Matt and Jay's 2.0.1.10 session). Their
 * table goes in the full file snapshot, so every change to it moves the
 * snapshot generation (s_fh_io_gen), and the directory handles whose memory
 * file listing has been answered (NtQueryDirectoryFile) are kept by guest
 * id there too (they were kept by host handle, which a restore changes).
 * A restore can bring back a handle closed a few frames before, so the last
 * buffers closed count as in use for a while (xbox_vfile_in_use). */
#define XVF_DIRS 8
static uint32_t s_vf_dir[XVF_DIRS];
static unsigned s_vf_dir_next;
#define XVF_RECENT 64
static const unsigned char *s_vf_recent[XVF_RECENT];
static unsigned s_vf_recent_next;
static void xvf_changed(void) { s_fh_io_gen = ++s_fh_io_seq; }

void xbox_vfile_set_provider(xbox_vfile_provider fn)
{
    int i;
    for (i = 0; i < 4; i++) if (s_vf_provider[i] == fn) return;
    for (i = 0; i < 4; i++) if (!s_vf_provider[i]) { s_vf_provider[i] = fn; return; }
}
/* Whether an open memory file still reads from these bytes (the provider
 * frees an old buffer only when none does). */
int xbox_vfile_in_use(const unsigned char *data)
{
    unsigned i;
    if (!data) return 0;
    for (i = 0; i < XVF_MAX; i++) if (s_vf[i].live && s_vf[i].data == data) return 1;
    for (i = 0; i < XVF_RECENT; i++) if (s_vf_recent[i] == data) return 1;   /* 2.0.1.11 */
    return 0;
}
/* The provider's bytes for an Xbox path whose last part starts with '@'. */
static const unsigned char *xvf_lookup(const char *xbox_path, uint32_t *size)
{
    const char *base, *p;
    int i;
    if (!xbox_path) return NULL;
    base = xbox_path;
    for (p = xbox_path; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') base = p + 1;
    if (*base != '@') return NULL;
    for (i = 0; i < 4 && s_vf_provider[i]; i++) {   /* rollback.474: each provider answers its own names */
        const unsigned char *d = s_vf_provider[i](xbox_path, size);
        if (d) return d;
    }
    return NULL;
}
static int xvf_index(uint32_t gh)
{
    unsigned i;
    if ((gh & 0xFF000000u) != XVF_TAG) return -1;
    i = (gh & 0x00FFFFFFu) / 4u;
    return (i < XVF_MAX && s_vf[i].live) ? (int)i : -2;   /* -2: ours, closed */
}
static int xvf_close(uint32_t gh)
{
    int vi = xvf_index(gh);
    if (vi == -1) return 0;
    if (vi >= 0) {
        s_vf[vi].live = 0;
        s_vf_recent[s_vf_recent_next++ % XVF_RECENT] = s_vf[vi].data;   /* 2.0.1.11 */
        xvf_changed();
    }
    return 1;
}
static uint32_t xvf_open(const unsigned char *data, uint32_t size)
{
    unsigned i = s_vf_next;
    if (i >= XVF_MAX) {   /* ids are never reused: wrap only over closed ones */
        for (i = 0; i < XVF_MAX && s_vf[i].live; i++) {}
        if (i >= XVF_MAX) return 0;
    } else s_vf_next++;
    s_vf[i].data = data; s_vf[i].size = size; s_vf[i].pos = 0; s_vf[i].live = 1;
    xvf_changed();   /* 2.0.1.11 */
    return XVF_TAG | (uint32_t)(i * 4u);
}
static void xvf_read(int i)
{
    uint32_t apc_va = STACK_ARG(2), apc_ctx = STACK_ARG(3), iostatus = STACK_ARG(4);
    uint32_t buffer_va = STACK_ARG(5), length = STACK_ARG(6), offset_va = STACK_ARG(7);
    uint32_t pos = s_vf[i].pos, n;
    if (!iostatus || !buffer_va) { g_eax = 0xC000000Du; return; }
    if (offset_va && (int32_t)BRIDGE_MEM32(offset_va + 4) >= 0) {
        if (BRIDGE_MEM32(offset_va + 4)) pos = 0xFFFFFFFFu;
        else pos = BRIDGE_MEM32(offset_va);
    }
    n = pos < s_vf[i].size ? s_vf[i].size - pos : 0;
    if (n > length) n = length;
    xbox_ram_delta_prepare_write(buffer_va, length);
    xbox_ram_delta_prepare_write(iostatus, 8);
    if (n) memcpy(XBOX_TO_NATIVE(buffer_va), s_vf[i].data + pos, n);
    if (s_vf[i].pos != pos + n) xvf_changed();   /* 2.0.1.11 */
    s_vf[i].pos = pos + n;
    if (n == 0 && length > 0) {
        bridge_write_iostatus(iostatus, 0xC0000011u, 0);   /* STATUS_END_OF_FILE */
        g_eax = 0xC0000011u;
        return;
    }
    bridge_write_iostatus(iostatus, STATUS_SUCCESS, n);
    if (apc_va && apc_ctx) {
        bridge_apc_queue(apc_ctx, iostatus, n);
        g_eax = 0x00000103u;   /* STATUS_PENDING, as the host-file read */
        return;
    }
    g_eax = STATUS_SUCCESS;
}
/* NtQueryInformationFile / NtQueryFullAttributesFile records for a
 * memory file: fixed times, read-only + normal attributes. */
#define XVF_TIME_LO 0x00000000u
#define XVF_TIME_HI 0x01C00000u
#define XVF_ATTRS   0x00000081u   /* FILE_ATTRIBUTE_READONLY | NORMAL */
static void xvf_times(uint32_t va, int n)
{
    int k;
    for (k = 0; k < n; k++) { BRIDGE_MEM32(va + k * 8) = XVF_TIME_LO; BRIDGE_MEM32(va + k * 8 + 4) = XVF_TIME_HI; }
}
static void xvf_query(int i)
{
    uint32_t ios_va = STACK_ARG(1), info_va = STACK_ARG(2), infoclass = STACK_ARG(4);
    uint32_t size = s_vf[i].size, alloc = (size + 4095u) & ~4095u;
    if (!ios_va || !info_va) { g_eax = 0xC000000Du; return; }
    switch (infoclass) {
    case 4:  xvf_times(info_va, 4); BRIDGE_MEM32(info_va + 32) = XVF_ATTRS;
             bridge_write_iostatus(ios_va, STATUS_SUCCESS, 36); break;
    case 5:  BRIDGE_MEM32(info_va + 0) = alloc; BRIDGE_MEM32(info_va + 4) = 0;
             BRIDGE_MEM32(info_va + 8) = size;  BRIDGE_MEM32(info_va + 12) = 0;
             BRIDGE_MEM32(info_va + 16) = 1;    BRIDGE_MEM32(info_va + 20) = 0;
             bridge_write_iostatus(ios_va, STATUS_SUCCESS, 24); break;
    case 6:  BRIDGE_MEM32(info_va + 0) = 0x7F000000u + (uint32_t)i; BRIDGE_MEM32(info_va + 4) = 0;
             bridge_write_iostatus(ios_va, STATUS_SUCCESS, 8); break;
    case 14: BRIDGE_MEM32(info_va + 0) = s_vf[i].pos; BRIDGE_MEM32(info_va + 4) = 0;
             bridge_write_iostatus(ios_va, STATUS_SUCCESS, 8); break;
    case 34: xvf_times(info_va, 4);
             BRIDGE_MEM32(info_va + 32) = alloc; BRIDGE_MEM32(info_va + 36) = 0;
             BRIDGE_MEM32(info_va + 40) = size;  BRIDGE_MEM32(info_va + 44) = 0;
             BRIDGE_MEM32(info_va + 48) = XVF_ATTRS;
             bridge_write_iostatus(ios_va, STATUS_SUCCESS, 56); break;
    default: g_eax = 0xC00000BBu; return;
    }
    g_eax = STATUS_SUCCESS;
}

/* Translate Xbox path and open file via Win32 CreateFileW */
/* z:\ cache copies of the game archives: cache MISS -> the d:\ original.
 *
 * DOA3's wxCi installer copies loadfile/bgm/voice.afs to Z: in the background
 * and the boot keeps going meanwhile. On the console a copy that is not there
 * yet is a plain cache miss and the CRI reads the disc instead. Here that
 * miss was fatal: with an empty cache the installer was still on voice.afs
 * when the boot's partition load asked for z:\loadfile.afs, the open failed
 * ("can not open 'z:\loadfile.afs'" from wxCiOpen), ADXF parked the
 * partition in error (-3) and the boot spun on the mount forever. A re-install
 * has the same window: the target is truncated first and grows while the
 * game already reads from it (an interrupted install left a 53 MB
 * loadfile.afs in the user's cache and the post-movie loads read past its
 * end).
 *
 * So a READ open (or path stat) of one of the three archives under z:\ uses
 * the d:\ original while the cache copy is missing or an installer has it
 * open for writing. A complete, stamped copy is used exactly as before, and
 * an interrupted copy fails validation on the next boot and is redone. Write
 * opens are never redirected. */
static int bridge_cache_archive_fallback(const char *xbox_path, WCHAR *win_path,
                                         DWORD win_access, const char *why)
{
    static const char *k_afs[] = { "loadfile.afs", "bgm.afs", "voice.afs" };
    const char *name;
    int i;
    if (!xbox_path || !((xbox_path[0] == 'z' || xbox_path[0] == 'Z') && xbox_path[1] == ':'))
        return 0;
    if (win_access & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA |
                      FILE_WRITE_ATTRIBUTES | DELETE))
        return 0;
    name = xbox_path + 2;
    while (*name == '\\' || *name == '/') name++;
    for (i = 0; i < 3; i++) {
        if (_stricmp(name, k_afs[i]) == 0) {
            int missing = 0;   /* a missing copy must stay visible: the validator decides to install */
            int installing = xbox_fh_has_writer(win_path);
            char dpath[64];
            WCHAR alt[MAX_PATH];
            if (!installing) return 0;
            snprintf(dpath, sizeof dpath, "D:\\%s", k_afs[i]);
            if (xbox_translate_path(dpath, alt, MAX_PATH) &&
                GetFileAttributesW(alt) != INVALID_FILE_ATTRIBUTES) {
                wcscpy_s(win_path, MAX_PATH, alt);
                return 1;
            }
        }
    }
    return 0;
}

static NTSTATUS bridge_create_file_impl(
    uint32_t handle_va, ACCESS_MASK access, uint32_t obj_attrs_va,
    uint32_t iostatus_va, ULONG file_attrs, ULONG share,
    ULONG disposition, ULONG options)
{
    stream_files_changed();
    WCHAR win_path[MAX_PATH];
    HANDLE h;
    DWORD win_access = 0, win_share = 0, win_disp, flags_and_attrs = FILE_ATTRIBUTE_NORMAL;
    const char* xbox_path;
    DWORD err;

    xbox_path = bridge_get_xbox_path(obj_attrs_va);
    if (!xbox_path) {
        bridge_write_iostatus(iostatus_va, STATUS_OBJECT_PATH_NOT_FOUND, 0);
        return STATUS_OBJECT_PATH_NOT_FOUND;
    }
    {   /* 1.0.4: a memory file (read opens only; it is read-only) */
        uint32_t vsize = 0;
        const unsigned char *vdata = xvf_lookup(xbox_path, &vsize);
        if (vdata) {
            uint32_t gh;
            if ((access & (0x40000000u | 0x10000000u | 0x00000002u | 0x00000004u)) ||
                disposition != 1 || (options & 0x00000001u)) {
                bridge_write_iostatus(iostatus_va, 0xC0000022u, 0);
                return 0xC0000022u;   /* STATUS_ACCESS_DENIED */
            }
            gh = xvf_open(vdata, vsize);
            if (!gh) {
                bridge_write_iostatus(iostatus_va, 0xC000009Au, 0);
                return 0xC000009Au;   /* STATUS_INSUFFICIENT_RESOURCES */
            }
            if (handle_va) BRIDGE_MEM32(handle_va) = gh;
            {   static int s_vopens;
                if (s_vopens++ < 64) {
                    fprintf(stderr, "[OPEN] %08X = %s (in memory, %u bytes)\n", gh, xbox_path, vsize);
                    fflush(stderr);
                }
            }
            bridge_write_iostatus(iostatus_va, STATUS_SUCCESS, 1 /* FILE_OPENED */);
            return STATUS_SUCCESS;
        }
    }

    if (!xbox_translate_path(xbox_path, win_path, MAX_PATH)) {
        bridge_write_iostatus(iostatus_va, STATUS_OBJECT_PATH_NOT_FOUND, 0);
        return STATUS_OBJECT_PATH_NOT_FOUND;
    }

    /* Directory-enumeration open: the CRI ADXF middleware opens a path with a trailing
     * wildcard (e.g. "d:\*") to obtain a directory handle for NtQueryDirectoryFile.
     * CreateFileW rejects wildcards, so strip the wildcard component and open the parent
     * directory itself (the wildcard becomes the NtQueryDirectoryFile search pattern). */
    if (wcschr(win_path, L'*') || wcschr(win_path, L'?')) {
        WCHAR *sep = wcsrchr(win_path, L'\\');
        WCHAR *fsep = wcsrchr(win_path, L'/');
        if (fsep && (!sep || fsep > sep)) sep = fsep;
        if (sep) *sep = L'\0';
        options |= 0x00000001;  /* FILE_DIRECTORY_FILE */
        disposition = 1;        /* FILE_OPEN */
    }
    else if (xbox_path_netplay_disc_open_hidden(win_path)) {
        /* rollback.97: a file in HDD\D that is not on the disc does not exist
         * for the game in netplay (the other player may not have it). */
        bridge_write_iostatus(iostatus_va, STATUS_OBJECT_NAME_NOT_FOUND, 0);
        return STATUS_OBJECT_NAME_NOT_FOUND;
    }

    /* Access mask translation. NT generic rights match Win32 bit-for-bit:
     * 0x80000000 = GENERIC_READ (NOT GENERIC_ALL — mapping it to GENERIC_ALL
     * requested write+delete on read-only opens and drew ERROR_ACCESS_DENIED). */
    if (access & 0x80000000) win_access |= GENERIC_READ;
    if (access & 0x40000000) win_access |= GENERIC_WRITE;
    if (access & 0x20000000) win_access |= GENERIC_EXECUTE;
    if (access & 0x10000000) win_access |= GENERIC_ALL;
    if (access & 0x00000001) win_access |= FILE_READ_DATA;
    if (access & 0x00000002) win_access |= FILE_WRITE_DATA;
    if (access & 0x00000004) win_access |= FILE_APPEND_DATA;
    if (access & 0x00000080) win_access |= FILE_READ_ATTRIBUTES;
    if (access & 0x00000100) win_access |= FILE_WRITE_ATTRIBUTES;
    if (access & 0x00100000) win_access |= SYNCHRONIZE;
    if (win_access == 0 || win_access == SYNCHRONIZE)
        win_access |= GENERIC_READ;

    bridge_cache_archive_fallback(xbox_path, win_path, win_access, "open");

    /* Share mode: always grant full sharing. The Xbox kernel's FATX driver
     * was permissive within a title; DOA3's wxCi cache installer holds a
     * WRITE handle to z:\voice.afs while its streamer re-opens the same file
     * for READ — with host share semantics that read open died with
     * ERROR_SHARING_VIOLATION and the whole ADXSTM voice stream failed. */
    (void)share;
    win_share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;

    /* Disposition */
    switch (disposition) {
    case 0: win_disp = CREATE_ALWAYS; break;     /* FILE_SUPERSEDE */
    case 1: win_disp = OPEN_EXISTING; break;     /* FILE_OPEN */
    case 2: win_disp = CREATE_NEW; break;        /* FILE_CREATE */
    case 3: win_disp = OPEN_ALWAYS; break;       /* FILE_OPEN_IF */
    case 4: win_disp = TRUNCATE_EXISTING; break; /* FILE_OVERWRITE */
    case 5: win_disp = CREATE_ALWAYS; break;     /* FILE_OVERWRITE_IF */
    default: win_disp = OPEN_EXISTING; break;
    }

    /* Handle directory requests */
    {
        /* Xbox FATX also lets a title open a DIRECTORY without
         * FILE_DIRECTORY_FILE (DOA3's wxCi cache scanner opens 'z:\.' to
         * enumerate the cache). Host CreateFileW needs BACKUP_SEMANTICS for
         * that or it fails with ACCESS_DENIED — which made the cache scan
         * fail, the cache table stay empty, and the game re-copy its AFS
         * files to z: forever. Detect existing-directory targets and treat
         * them as directory opens. */
        DWORD tattrs = GetFileAttributesW(win_path);
        if (!(options & 0x00000001) &&
            tattrs != INVALID_FILE_ATTRIBUTES && (tattrs & FILE_ATTRIBUTE_DIRECTORY))
            options |= 0x00000001;
    }
    if (options & 0x00000001) { /* FILE_DIRECTORY_FILE */
        if ((disposition == 2 || disposition == 3) && !xbox_path_is_cache_dir(win_path))
            CreateDirectoryW(win_path, NULL);   /* 1.0.2: never the X: Y: Z: cache */
        h = CreateFileW(win_path, win_access, win_share, NULL,
                        OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    } else {
        /* FILE_NO_INTERMEDIATE_BUFFERING (options & 8): do NOT map to
         * FILE_FLAG_NO_BUFFERING — host no-buffering demands sector-aligned
         * buffers/offsets/lengths that Xbox virtual addresses don't satisfy,
         * making every ReadFile fail. Buffered host I/O is semantically fine. */
        if (file_attrs & 0x00000001) /* FILE_ATTRIBUTE_READONLY */
            flags_and_attrs |= FILE_ATTRIBUTE_READONLY;
        h = CreateFileW(win_path, win_access, win_share, NULL,
                        win_disp, flags_and_attrs, NULL);
    }

    /* NT semantics: a FILE_DIRECTORY_FILE open of an EXISTING regular file must fail
     * with STATUS_NOT_A_DIRECTORY (not NAME_NOT_FOUND). The CRI's cache probe
     * (sub_00167A6D) distinguishes exactly these two: NOT_A_DIRECTORY = "it's a plain
     * file", NOT_FOUND = "no such cache entry, use the disc". Do NOT consult the D:
     * disc here — on real hardware the Z: cache is simply empty and the CRI itself
     * falls back to D: on the miss. */
    if (h == INVALID_HANDLE_VALUE && (options & 0x00000001)) {
        DWORD attrs = GetFileAttributesW(win_path);
        if (attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY)) {
            bridge_write_iostatus(iostatus_va, 0xC0000103u, 0); /* STATUS_NOT_A_DIRECTORY */
            return 0xC0000103u;
        }
    }

    if (h == INVALID_HANDLE_VALUE) {
        err = GetLastError();
        bridge_write_iostatus(iostatus_va, STATUS_OBJECT_NAME_NOT_FOUND, 0);
        switch (err) {
        case ERROR_FILE_NOT_FOUND: return STATUS_OBJECT_NAME_NOT_FOUND;
        case ERROR_PATH_NOT_FOUND: return STATUS_OBJECT_PATH_NOT_FOUND;
        case ERROR_ACCESS_DENIED:  return 0xC0000022u; /* STATUS_ACCESS_DENIED */
        case ERROR_ALREADY_EXISTS: return 0xC0000035u; /* STATUS_OBJECT_NAME_COLLISION */
        default:                   return 0xC0000001u; /* STATUS_UNSUCCESSFUL */
        }
    }

    {
        uint32_t gh = xbox_fh_publish(h, win_path);
        if ((gh & 0xFF000000u)==XFH_TAG)
            s_fh_mutable[(gh & 0x00FFFFFFu)/4u]=(win_access &
                (GENERIC_WRITE|GENERIC_ALL|FILE_WRITE_DATA|FILE_APPEND_DATA|FILE_WRITE_ATTRIBUTES|DELETE))!=0;
        if ((gh & 0xFF000000u) == XFH_TAG &&
            (win_access & (GENERIC_WRITE | GENERIC_ALL | FILE_WRITE_DATA | FILE_APPEND_DATA)))
            s_fh_write[(gh & 0x00FFFFFFu) / 4u] = 1;
        if (handle_va) BRIDGE_MEM32(handle_va) = gh;
        {   static int s_opens;
            if (s_opens++ < 200) {
                fprintf(stderr, "[OPEN] %08X = %ls\n", gh, win_path);
                fflush(stderr);
            }
        }
        bridge_write_iostatus(iostatus_va, STATUS_SUCCESS,
                              (disposition == 2) ? 2 /* FILE_CREATED */ : 1 /* FILE_OPENED */);
    }
    return STATUS_SUCCESS;
}

/* ── NtCreateFile (ordinal 190, 9 args = 36 bytes) ─────── */
static void bridge_NtCreateFile(void)
{
    xbox_det_note_io();
    uint32_t handle_va   = STACK_ARG(0);  /* PHANDLE */
    uint32_t access      = STACK_ARG(1);  /* ACCESS_MASK */
    uint32_t obj_attrs   = STACK_ARG(2);  /* POBJECT_ATTRIBUTES */
    uint32_t iostatus    = STACK_ARG(3);  /* PIO_STATUS_BLOCK */
    /* arg4: AllocationSize - ignored */
    uint32_t file_attrs  = STACK_ARG(5);  /* FileAttributes */
    uint32_t share       = STACK_ARG(6);  /* ShareAccess */
    uint32_t disposition = STACK_ARG(7);  /* CreateDisposition */
    uint32_t options     = STACK_ARG(8);  /* CreateOptions */

    g_eax = (uint32_t)bridge_create_file_impl(
        handle_va, access, obj_attrs, iostatus,
        file_attrs, share, disposition, options);
}

/* ── NtOpenFile (ordinal 202, 6 args = 24 bytes) ──────── */
static void bridge_NtOpenFile(void)
{
    xbox_det_note_io();
    uint32_t handle_va = STACK_ARG(0);  /* PHANDLE */
    uint32_t access    = STACK_ARG(1);  /* ACCESS_MASK */
    uint32_t obj_attrs = STACK_ARG(2);  /* POBJECT_ATTRIBUTES */
    uint32_t iostatus  = STACK_ARG(3);  /* PIO_STATUS_BLOCK */
    uint32_t share     = STACK_ARG(4);  /* ShareAccess */
    uint32_t options   = STACK_ARG(5);  /* OpenOptions */

    /* NtOpenFile = NtCreateFile with FILE_OPEN disposition */
    g_eax = (uint32_t)bridge_create_file_impl(
        handle_va, access, obj_attrs, iostatus,
        0, share, 1 /* FILE_OPEN */, options);
}

/* ── NtReadFile (ordinal 219, 8 args = 32 bytes) ──────── */
/* ── Pending user-APC queue (I/O completions from ReadFileEx/WriteFileEx).
 * Real NT delivers these during an alertable wait; the CRI's completion
 * handshake depends on that ordering. Delivered by KeDelayExecutionThread. */
static XboxApcQueue s_apc_queue;
static int stream_directory_guard_prepare(void);
static void stream_directory_guard_begin(void);
static int stream_directory_guard_valid(void);
int xbox_stream_file_checkpoint_begin(void)
{
    if (!g_xbox_det_active || !xbox_fiber_is_primary() || s_fh_untracked ||
        s_apc_queue.delivering || s_apc_queue.tainted) {
        fprintf(stderr,"[ROLLBACK-FILES] refused: clock=%d primary=%d untracked=%d first_untracked=%08X source=%s apc_delivering=%u apc_tainted=%u\n",
            g_xbox_det_active,xbox_fiber_is_primary(),s_fh_untracked,s_fh_first_untracked,
            s_fh_untracked_reason ? s_fh_untracked_reason:"none",
            (unsigned)s_apc_queue.delivering,(unsigned)s_apc_queue.tainted);
        return 0;
    }
    int enumerations=stream_directory_guard_prepare();
    if (enumerations<0) {
        fprintf(stderr,"[ROLLBACK-FILES] refused: untracked-directory-enumeration\n");
        return 0;
    }
    if (!s_stream_files) s_stream_files=xbox_stream_files_create();
    if (!s_stream_files) {
        fprintf(stderr,"[ROLLBACK-FILES] refused: session-allocation\n"); return 0;
    }
    XboxStreamFileBinding *bindings=calloc(XFH_MAX,sizeof(*bindings));
    if (!bindings) {
        fprintf(stderr,"[ROLLBACK-FILES] refused: bindings-allocation\n"); return 0;
    }
    unsigned count=0;
    for (unsigned i=0;i<s_fh_next;++i) if (s_fh[i]) {
        bindings[count].guest=XFH_TAG|(i*4u);
        bindings[count].file=s_fh[i]; bindings[count].path=s_fh_path[i];
        bindings[count].directory_guarded=1;
        bindings[count++].writable=s_fh_mutable[i];
    }
    XboxStreamFileFailure failure;
    int ok=xbox_stream_files_begin_diagnostic(s_stream_files,bindings,count,s_fh_epoch,&failure);
    if (!ok) fprintf(stderr,"[ROLLBACK-FILES] refused: reason=%s index=%u guest=%08X win32=%lu live=%u epoch=%llu path=%ls\n",
        failure.reason ? failure.reason:"unknown",failure.index,failure.guest,
        failure.win32_error,count,(unsigned long long)s_fh_epoch,
        failure.guest && failure.index<count ? bindings[failure.index].path:L"(none)");
    else fprintf(stderr,"[ROLLBACK-FILES] pinned: live=%u epoch=%llu bytes=%zu retained_enumerations=%d\n",
        count,(unsigned long long)s_fh_epoch,xbox_stream_files_size(s_stream_files),enumerations);
    free(bindings);
    if (ok) {
        s_stream_clock_epoch=xbox_det_epoch();
        stream_directory_guard_begin();
    }
    return ok;
}
void xbox_stream_file_checkpoint_end(void)
{
    stream_directory_guard_end();
    xbox_stream_files_end(s_stream_files);
}
size_t xbox_stream_file_checkpoint_size(void) { return xbox_stream_files_size(s_stream_files); }
static int stream_file_checkpoint_ready(void)
{
    return g_xbox_det_active && xbox_fiber_is_primary() && !s_fh_untracked &&
        !s_apc_queue.delivering && !s_apc_queue.tainted && stream_directory_guard_valid() &&
        s_stream_clock_epoch==xbox_det_epoch();
}
int xbox_stream_file_checkpoint_capture(void *out,size_t bytes)
{
    return stream_file_checkpoint_ready() &&
        xbox_stream_files_capture(s_stream_files,s_fh_epoch,out,bytes);
}
int xbox_stream_file_checkpoint_restore(const void *saved,size_t bytes)
{
    if (!stream_file_checkpoint_ready()) return 0;
    return xbox_stream_files_restore(s_stream_files,s_fh_epoch,saved,bytes);
}
int xbox_stream_file_checkpoint_validate(const void *saved,size_t bytes)
{
    return stream_file_checkpoint_ready() &&
        xbox_stream_files_validate(s_stream_files,s_fh_epoch,saved,bytes);
}
/* ---- rollback.39: full file snapshot (save states / the netplay state) ----
 * The pinned checkpoint above restores read positions of the SAME open files
 * and refuses once any file was opened or closed (s_fh_epoch): a movie opens
 * its .sfd, so no save taken before a movie loaded after it. A full snapshot
 * records every guest file id the game has been given (ids are never
 * reissued): path, open or closed, access, and the read position of each
 * open one. Loading closes what the save did not have open, reopens by path
 * what it had, and puts every position back. Directory search state is not
 * kept (the game enumerates its folders at boot only).
 *
 * 2.0.1.14: only the files open at the save are recorded (id, access,
 * position, path). A closed id needs nothing: ids below the saved next are
 * not handed out again along the timeline the save belongs to, so the path
 * kept for it (for the reopen after a use-after-close) is already the one it
 * had. Before, every id ever handed out was recorded, up to 512; each
 * Survival opponent takes about six, and past win 85 or so every save was
 * refused, so the rest of the session ran without rollback (lockstep, the
 * game slowed until Auto raised the delay). */
#define FULL_FILES_MAX 512u   /* files open at once */
typedef struct {
    uint8_t live, write, mutable_, directory;
    uint32_t id;
    int64_t position;
    WCHAR path[MAX_PATH];
} FullFileEntry;
/* 2.0.1.11: version 2 adds the memory files and the directory handles
 * whose memory file listing was answered (see s_vf_dir). Only the first
 * vf_count entries of vf[] are written. */
typedef struct { const unsigned char *data; uint32_t size, pos; uint8_t live, pad[7]; } FullVfEntry;
typedef struct {
    uint32_t version, next, count, pad;
    FullFileEntry e[FULL_FILES_MAX];
    uint32_t vf_next, vf_count, vf_dir_next;
    uint32_t vf_dir[XVF_DIRS];
    FullVfEntry vf[XVF_MAX];
} FullFileSnapshot;
size_t xbox_stream_file_full_size(void) { return sizeof(FullFileSnapshot); }
static int full_file_position(HANDLE h, int *directory, int64_t *pos)
{
    BY_HANDLE_FILE_INFORMATION info; LARGE_INTEGER zero, at; zero.QuadPart = 0;
    if (!GetFileInformationByHandle(h, &info)) return 0;
    *directory = (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (*directory) { *pos = 0; return 1; }
    if (!SetFilePointerEx(h, zero, &at, FILE_CURRENT) || at.QuadPart < 0) return 0;
    *pos = at.QuadPart; return 1;
}
int xbox_stream_file_full_capture(void *out, size_t bytes)
{
    FullFileSnapshot *s = (FullFileSnapshot *)out;
    static unsigned s_told;
    if (!out || bytes != sizeof(*s) || !g_xbox_det_active || !xbox_fiber_is_primary() ||
        s_apc_queue.delivering || s_apc_queue.tainted) return 0;
    if (s_fh_untracked) {
        if (s_told++ < 4) fprintf(stderr, "[STATE] files: cannot save (%s, %u ids)\n",
            s_fh_untracked_reason ? s_fh_untracked_reason : "untracked handle", s_fh_next);
        return 0;
    }
    s->version = 3; s->next = s_fh_next; s->pad = 0;
    s->vf_next = s_vf_next;
    s->vf_count = s_vf_next < XVF_MAX ? s_vf_next : XVF_MAX;
    s->vf_dir_next = s_vf_dir_next;
    memcpy(s->vf_dir, s_vf_dir, sizeof s_vf_dir);
    for (unsigned i = 0; i < s->vf_count; ++i) {
        FullVfEntry *v = &s->vf[i];
        v->data = s_vf[i].data; v->size = s_vf[i].size; v->pos = s_vf[i].pos; v->live = s_vf[i].live;
        memset(v->pad, 0, sizeof v->pad);
    }
    unsigned count = 0;
    for (unsigned i = 0; i < s_fh_next && i < XFH_MAX; ++i) {
        FullFileEntry *e;
        if (!s_fh[i]) continue;
        if (count >= FULL_FILES_MAX) {
            if (s_told++ < 4) fprintf(stderr, "[STATE] files: cannot save (more than %u files open, %u ids)\n",
                FULL_FILES_MAX, s_fh_next);
            return 0;
        }
        if (!s_fh_pos_valid[i]) {
            int dir = 0;
            int64_t pos = 0;
            if (!full_file_position(s_fh[i], &dir, &pos)) return 0;
            s_fh_dir[i] = (unsigned char)dir;
            s_fh_pos[i] = pos;
            s_fh_pos_valid[i] = 1;
        }
        e = &s->e[count++];
        memset(e, 0, sizeof(*e));
        wcsncpy_s(e->path, MAX_PATH, s_fh_path[i], MAX_PATH - 1);
        e->id = i;
        e->live = 1; e->directory = s_fh_dir[i]; e->position = s_fh_pos[i];
        e->write = s_fh_write[i]; e->mutable_ = s_fh_mutable[i];
    }
    s->count = count;
    if (count < FULL_FILES_MAX)   /* the sync test compares whole snapshots */
        memset(&s->e[count], 0, (size_t)(FULL_FILES_MAX - count) * sizeof(FullFileEntry));
    return 1;
}
int xbox_stream_file_full_validate(const void *saved, size_t bytes)
{
    const FullFileSnapshot *s = (const FullFileSnapshot *)saved;
    if (!saved || bytes != sizeof(*s) || s->version != 3 || s->next > XFH_MAX || s->count > FULL_FILES_MAX ||
        s->vf_count > XVF_MAX || !g_xbox_det_active || !xbox_fiber_is_primary() || s_apc_queue.delivering) return 0;
    for (unsigned k = 0; k < s->count; ++k) {
        const FullFileEntry *e = &s->e[k];
        if (!e->live || !e->path[0] || e->position < 0 || e->id >= s->next ||
            (k && e->id <= s->e[k - 1].id)) return 0;   /* ascending ids */
    }
    return 1;
}
static int full_file_restore_impl(const FullFileSnapshot *s, uint64_t gen)
{
    unsigned n, reopened = 0, closed = 0, k = 0;
    if (gen && gen == s_fh_io_gen) return 1;
    stream_files_changed();                      /* drops any pinned session and search state */
    n = s_fh_next > s->next ? s_fh_next : s->next;
    if (n > XFH_MAX) n = XFH_MAX;
    for (unsigned i = 0; i < n; ++i) {
        /* the saved entries are the open ids, ascending (validated) */
        const FullFileEntry *e = k < s->count && s->e[k].id == i ? &s->e[k++] : NULL;
        if (e) {
            int did_reopen = 0;
            if (!s_fh[i] || _wcsicmp(s_fh_path[i], e->path) != 0) {
                if (s_fh[i]) { stream_directory_handle_closed(s_fh[i]); CloseHandle(s_fh[i]); s_fh[i] = NULL; }
                HANDLE h = CreateFileW(e->path, GENERIC_READ | (e->write ? GENERIC_WRITE : 0),
                                       FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                                       e->directory ? FILE_FLAG_BACKUP_SEMANTICS : FILE_ATTRIBUTE_NORMAL, NULL);
                if (h == INVALID_HANDLE_VALUE) {
                    fprintf(stderr, "[STATE] files: could not reopen %ls (error %lu)\n", e->path, GetLastError());
                    return 0;
                }
                s_fh[i] = h; ++reopened; did_reopen = 1;
                wcsncpy_s(s_fh_path[i], MAX_PATH, e->path, MAX_PATH - 1);
            }
            s_fh_write[i] = e->write; s_fh_mutable[i] = e->mutable_;
            if (!e->directory && (did_reopen || !s_fh_pos_valid[i] || s_fh_pos[i] != e->position)) {
                LARGE_INTEGER at; at.QuadPart = e->position;
                if (!SetFilePointerEx(s_fh[i], at, NULL, FILE_BEGIN)) return 0;
            }
            s_fh_dir[i] = e->directory;
            s_fh_pos[i] = e->position;
            s_fh_pos_valid[i] = 1;
        } else {
            if (s_fh[i]) { stream_directory_handle_closed(s_fh[i]); CloseHandle(s_fh[i]); s_fh[i] = NULL; ++closed; }
            if (i >= s->next) s_fh_path[i][0] = 0;   /* handed out after the save */
            s_fh_write[i] = s_fh_mutable[i] = 0;
            s_fh_pos_valid[i] = 0;
        }
    }
    s_fh_next = s->next;
    {   /* 2.0.1.11: the memory files as saved (opened since: closed again) */
        unsigned vn = s_vf_next < XVF_MAX ? s_vf_next : XVF_MAX;
        for (unsigned i = 0; i < s->vf_count; ++i) {
            s_vf[i].data = s->vf[i].data; s_vf[i].size = s->vf[i].size;
            s_vf[i].pos = s->vf[i].pos; s_vf[i].live = s->vf[i].live;
        }
        for (unsigned i = s->vf_count; i < vn; ++i) s_vf[i].live = 0;
        s_vf_next = s->vf_next;
        memcpy(s_vf_dir, s->vf_dir, sizeof s_vf_dir);
        s_vf_dir_next = s->vf_dir_next;
    }
    s_fh_io_gen = gen ? gen : ++s_fh_io_seq;
    if (reopened || closed)
        fprintf(stderr, "[STATE] files: %u reopened by path, %u closed\n", reopened, closed);
    return 1;
}
int xbox_stream_file_full_restore(const void *saved, size_t bytes)
{
    const FullFileSnapshot *s = (const FullFileSnapshot *)saved;
    if (!xbox_stream_file_full_validate(saved, bytes)) return 0;
    return full_file_restore_impl(s, 0);
}
int xbox_stream_file_full_restore_validated(const void *saved, size_t bytes, uint64_t gen)
{
    (void)bytes;
    return full_file_restore_impl((const FullFileSnapshot *)saved, gen);
}

/* Diagnostic counters, not part of restored state. */
unsigned g_rollback_apc_queued, g_rollback_apc_delivered;

size_t xbox_stream_completion_snapshot_size(void) { return sizeof(XboxApcSnapshot); }
int xbox_stream_completion_capture(void *out,size_t bytes)
{
    return g_xbox_det_active && xbox_fiber_is_primary() &&
        xbox_apc_capture(&s_apc_queue,out,bytes);
}
int xbox_stream_completion_restore(const void *saved,size_t bytes)
{
    return g_xbox_det_active && xbox_fiber_is_primary() &&
        xbox_apc_restore(&s_apc_queue,saved,bytes);
}

int xbox_stream_completion_validate(const void *saved,size_t bytes)
{
    return g_xbox_det_active && xbox_fiber_is_primary() &&
        xbox_apc_validate(&s_apc_queue,saved,bytes);
}
static void bridge_apc_queue(uint32_t ctx, uint32_t iosb, uint32_t bytes)
{
    XboxApcEntry entry={ctx,iosb,bytes};
    if (xbox_apc_push(&s_apc_queue,entry)) ++g_rollback_apc_queued;
    else {
        static int warned;
        if (!warned++) fprintf(stderr,"[APC] completion queue overflow/invalid entry; streaming checkpoints disabled\n");
    }
}

/* Deliver all pending APCs (calls the recompiled completion routines).
 * Returns nonzero if any were delivered. */
static int bridge_apc_deliver(void)
{
    XboxApcEntry batch[XBOX_APC_CAPACITY];
    unsigned n=xbox_apc_begin(&s_apc_queue,batch), i;
    if (!n) return 0;
    for (i = 0; i < n; i++) {
        recomp_func_t fn = recomp_lookup_manual(batch[i].ctx);
        if (!fn) fn = recomp_lookup(batch[i].ctx);
        if (fn) {
            uint32_t saved_esp = g_esp;
            g_esp -= 4; BRIDGE_MEM32(g_esp) = batch[i].iosb;  /* lpOverlapped */
            g_esp -= 4; BRIDGE_MEM32(g_esp) = batch[i].bytes; /* dwBytesTransferred */
            g_esp -= 4; BRIDGE_MEM32(g_esp) = 0;                    /* dwErrorCode */
            g_esp -= 4; BRIDGE_MEM32(g_esp) = 0;                    /* dummy return address */
            fn();
            g_esp = saved_esp;  /* stdcall callee-clean; force-restore */
            ++g_rollback_apc_delivered;
        } else {
        }
    }
    xbox_apc_end(&s_apc_queue);
    return n;
}

/* ── KeDelayExecutionThread (ordinal 99, 3 args = 12 bytes) ──
 * (WaitMode, Alertable, Interval). The CRI uses SleepEx(alertable) to receive
 * its I/O-completion APCs; return STATUS_USER_APC (0xC0) when any delivered. */
static void bridge_KeDelayExecutionThread(void)
{
    uint32_t alertable = STACK_ARG(1);
    if (alertable && bridge_apc_deliver()) {
        g_eax = 0x000000C0u; /* STATUS_USER_APC */
        return;
    }
    if (xbox_fiber_active()) {
        if (g_xbox_det_active && (xbox_fiber_is_primary() || xbox_fiber_is_coroutine())) xbox_fiber_run_workers_idle(1024);
        else xbox_fiber_yield();  /* let other fibers run during the sleep */
    }
    g_eax = 0; /* STATUS_SUCCESS (timeout elapsed) */
}

int g_kernel_trace_reads = 0;
extern void (*g_kernel_ptinfo_hook)(const char *where);
/* rollback.475: called after each successful host-file read with the
 * file offset it started at (doa3pp_costumes.c: the 3++ Tina textures over
 * the 3.1 loadfile.afs). NULL when nothing overlays reads. */
void (*g_xbox_read_overlay)(void *handle, unsigned long long off, void *buf, unsigned long n);
static void bridge_NtReadFile(void)
{
    xbox_det_note_io();   /* netplay barrier: waits for file activity to stop */
    {   int vi = xvf_index(STACK_ARG(0));   /* 1.0.4: a memory file */
        if (vi >= 0) { xvf_read(vi); return; }
        if (vi == -2) { bridge_write_iostatus(STACK_ARG(4), 0xC0000008u, 0); g_eax = 0xC0000008u; return; }
    }
    HANDLE   handle     = xbox_fh_resolve(STACK_ARG(0)); /* opaque guest handle */
    /* arg1: Event handle - ignored for sync I/O */
    uint32_t apc_va     = STACK_ARG(2);  /* ApcRoutine (kernel NtUserIoApcDispatcher thunk) */
    uint32_t apc_ctx    = STACK_ARG(3);  /* ApcContext = XAPI user completion routine VA */
    uint32_t iostatus   = STACK_ARG(4);  /* PIO_STATUS_BLOCK (= the OVERLAPPED for ReadFileEx) */
    uint32_t buffer_va  = STACK_ARG(5);  /* PVOID Buffer */
    uint32_t length     = STACK_ARG(6);  /* ULONG Length */
    uint32_t offset_va  = STACK_ARG(7);  /* PLARGE_INTEGER ByteOffset */
    void*    buffer     = XBOX_TO_NATIVE(buffer_va);
    DWORD    bytes_read = 0;
    BOOL     result;
    OVERLAPPED ov;

    if (!iostatus || !buffer) {
        g_eax = 0xC000000Du; /* STATUS_INVALID_PARAMETER */
        return;
    }
    /* rollback.17: ReadFile writes the buffer from kernel mode, which fails
     * the call on a read-only page instead of faulting. */
    xbox_ram_delta_prepare_write(buffer_va, length);
    xbox_ram_delta_prepare_write(iostatus, 8);

    if (offset_va) {
        uint32_t lo = BRIDGE_MEM32(offset_va);
        uint32_t hi = BRIDGE_MEM32(offset_va + 4);
        if ((int32_t)hi >= 0) { /* positive offset = explicit seek */
            memset(&ov, 0, sizeof(ov));
            ov.Offset = lo;
            ov.OffsetHigh = hi;
            result = ReadFile(handle, buffer, length, &bytes_read, &ov);
        } else {
            result = ReadFile(handle, buffer, length, &bytes_read, NULL);
        }
    } else {
        result = ReadFile(handle, buffer, length, &bytes_read, NULL);
    }
    xbox_fh_mark_dirty(STACK_ARG(0));

    if (g_kernel_ptinfo_hook) g_kernel_ptinfo_hook("ntread");
    if (!g_xbox_fiber_no_timing) {   /* The first 40 reads, plus any later read that lands inside the XBE
         * image / static data (below the heap at 0x00D00000): on the 3.1 boot
         * something filled .data and BSS with what looks like audio data. */
        static int s_rd, s_sus;
        static unsigned s_all;
        int suspect = buffer_va < 0x00D00000u && length >= 0x4000u;
        extern unsigned g_doa3_frames_presented;
        if (s_rd < 40 || (suspect && s_sus < 60) || length >= 0x10000u || !result ||
            bytes_read < length || (++s_all % 32u) == 0) {
            if (s_rd < 40) s_rd++; else s_sus++;
            fprintf(stderr, "[READ]%s frame %u h=%08X buf=%08X len=%u off=%08X%s apc=%08X fiber=%d -> %s %lu bytes\n",
                    suspect ? "[LOW-BUFFER]" : "", g_doa3_frames_presented, STACK_ARG(0), buffer_va, length,
                    offset_va ? BRIDGE_MEM32(offset_va) : 0,
                    offset_va ? "" : "(cur)", apc_ctx, xbox_fiber_current(),
                    result ? "ok" : "FAIL", (unsigned long)bytes_read);
        }
    }
    {
        /* DOA3 DIAG: the first 16 reads cover boot; g_kernel_trace_reads is
         * raised by the game once the intro movie is over so the post-movie
         * resource loads (few, and the ones that arrive empty) are visible. */
        static int s_read_log = 0;
        if (s_read_log < 16 || g_kernel_trace_reads) {
            s_read_log++;
        }
    }

    if (result && bytes_read && g_xbox_read_overlay) {   /* rollback.475 */
        unsigned long long at;
        if (offset_va && (int32_t)BRIDGE_MEM32(offset_va + 4) >= 0)
            at = (unsigned long long)BRIDGE_MEM32(offset_va) | (unsigned long long)BRIDGE_MEM32(offset_va + 4) << 32;
        else {
            LARGE_INTEGER z, cur;
            z.QuadPart = 0;
            at = SetFilePointerEx(handle, z, &cur, FILE_CURRENT) ? (unsigned long long)cur.QuadPart - bytes_read : ~0ull;
        }
        if (at != ~0ull) g_xbox_read_overlay(handle, at, buffer, bytes_read);
    }
    if (result || GetLastError() == ERROR_HANDLE_EOF) {
        bridge_write_iostatus(iostatus, STATUS_SUCCESS, bytes_read);
        if (bytes_read == 0 && length > 0) {
            bridge_write_iostatus(iostatus, 0xC0000011u, 0); /* STATUS_END_OF_FILE */
            g_eax = 0xC0000011u;
            return;
        }
        /* Async form (XAPI ReadFileEx): the kernel queues ApcRoutine
         * (NtUserIoApcDispatcher) which, on delivery during an ALERTABLE WAIT,
         * calls the user completion (ApcContext) as completion(dosError, bytes,
         * lpOverlapped) with lpOverlapped == IoStatusBlock. The CRI relies on
         * that ordering (it sets an in-flight flag, enters SleepEx-alertable,
         * and expects the APC to clear the flag DURING the wait), so queue the
         * APC here and deliver it in bridge_KeDelayExecutionThread. */
        if (apc_va && apc_ctx) {
            bridge_apc_queue(apc_ctx, iostatus, bytes_read);
            g_eax = 0x00000103u; /* STATUS_PENDING */
            return;
        }
        g_eax = STATUS_SUCCESS;
        return;
    }

    /* Mapping every ReadFile failure to STATUS_UNSUCCESSFUL loses the only
     * information that says why, and the CRI loader retries such a read
     * forever -- a boot that fails here just spins. Report the Win32 error
     * and the request once per distinct error, and translate the ones the
     * guest knows how to handle. */
    {
        DWORD err = GetLastError();
        static DWORD seen[8]; static int nseen = 0;
        int known = 0, i;
        for (i = 0; i < nseen; i++) if (seen[i] == err) { known = 1; break; }
        if (!known && nseen < 8) {
            seen[nseen++] = err;
        }
        if (err == ERROR_HANDLE_EOF) {
            bridge_write_iostatus(iostatus, 0xC0000011u, 0); /* END_OF_FILE */
            g_eax = 0xC0000011u;
            return;
        }
    }
    bridge_write_iostatus(iostatus, 0xC0000001u, 0); /* STATUS_UNSUCCESSFUL */
    g_eax = 0xC0000001u;
}

/* ── NtWriteFile (ordinal 236, 8 args = 32 bytes) ─────── */
static void bridge_NtWriteFile(void)
{
    stream_files_changed();
    HANDLE   handle     = xbox_fh_resolve(STACK_ARG(0)); /* opaque guest handle */
    uint32_t iostatus   = STACK_ARG(4);
    uint32_t buffer_va  = STACK_ARG(5);
    uint32_t length     = STACK_ARG(6);
    uint32_t offset_va  = STACK_ARG(7);
    void*    buffer     = XBOX_TO_NATIVE(buffer_va);
    DWORD    bytes_written = 0;
    BOOL     result;
    OVERLAPPED ov;

    if (!iostatus || !buffer) {
        g_eax = 0xC000000Du;
        return;
    }

    if (offset_va) {
        uint32_t lo = BRIDGE_MEM32(offset_va);
        uint32_t hi = BRIDGE_MEM32(offset_va + 4);
        if ((int32_t)hi >= 0) {
            memset(&ov, 0, sizeof(ov));
            ov.Offset = lo;
            ov.OffsetHigh = hi;
            result = WriteFile(handle, buffer, length, &bytes_written, &ov);
        } else {
            result = WriteFile(handle, buffer, length, &bytes_written, NULL);
        }
    } else {
        result = WriteFile(handle, buffer, length, &bytes_written, NULL);
    }
    xbox_fh_mark_dirty(STACK_ARG(0));

    if (result) {
        bridge_write_iostatus(iostatus, STATUS_SUCCESS, bytes_written);
        g_eax = STATUS_SUCCESS;
    } else {
        bridge_write_iostatus(iostatus, 0xC0000001u, 0);
        g_eax = 0xC0000001u;
    }
}

/* rollback.72: on the controlled clock every file time the guest sees is
 * one fixed date (the session clock's base, 2001-11-15): the host's
 * LastWriteTime depends on when each PC copied its files, and the game left
 * one on its main stack (0xCFF808..), the last difference between two PCs'
 * runs. The CRI cache check compares d: against z:, which this build never
 * makes, so equal times change nothing there. */
static FILETIME guest_file_time(FILETIME ft)
{
    if (g_xbox_det_active) {
        const uint64_t fixed = 126502272000000000ull;
        ft.dwLowDateTime = (DWORD)fixed;
        ft.dwHighDateTime = (DWORD)(fixed >> 32);
    }
    return ft;
}

/* ── NtQueryInformationFile (ordinal 211, 5 args = 20 bytes) */
/* File times handed to the guest are ALL the host LastWriteTime.
 *
 * DOA3's CRI cache validator (sub_00162F85 -> sub_0009D9B8) compares the
 * times of d:\<file> against its z:\ cache copy with a 60 s tolerance and
 * re-installs the cache on a mismatch. Reporting the host CreationTime and
 * LastAccessTime made that decision depend on the launch: NTFS last-access
 * updates are "system managed" and drift between runs, so one boot passed the
 * check and the next started a multi-hundred-MB background copy whose reads
 * then collided with the post-movie loads (black screen after the movie).
 * Only LastWriteTime is stable for identical copies, so it stands in for
 * every time field. */
static void bridge_NtQueryInformationFile(void)
{
    {   int vi = xvf_index(STACK_ARG(0));   /* 1.0.4: a memory file */
        if (vi >= 0) { xvf_query(vi); return; }
        if (vi == -2) { g_eax = 0xC0000008u; return; }   /* STATUS_INVALID_HANDLE */
    }
    HANDLE   handle  = xbox_fh_resolve(STACK_ARG(0)); /* opaque guest handle */
    uint32_t ios_va  = STACK_ARG(1);
    uint32_t info_va = STACK_ARG(2);
    uint32_t length  = STACK_ARG(3);
    uint32_t infoclass = STACK_ARG(4);
    BY_HANDLE_FILE_INFORMATION fi;
    void* info = XBOX_TO_NATIVE(info_va);

    if (!ios_va || !info) { g_eax = 0xC000000Du; return; }

    switch (infoclass) {
    case 4: { /* FileBasicInformation (36 bytes) */
        if (!GetFileInformationByHandle(handle, &fi)) { g_eax = 0xC0000001u; return; }
        BRIDGE_MEM32(info_va +  0) = guest_file_time(fi.ftLastWriteTime).dwLowDateTime;
        BRIDGE_MEM32(info_va +  4) = guest_file_time(fi.ftLastWriteTime).dwHighDateTime;
        BRIDGE_MEM32(info_va +  8) = guest_file_time(fi.ftLastWriteTime).dwLowDateTime;
        BRIDGE_MEM32(info_va + 12) = guest_file_time(fi.ftLastWriteTime).dwHighDateTime;
        BRIDGE_MEM32(info_va + 16) = guest_file_time(fi.ftLastWriteTime).dwLowDateTime;
        BRIDGE_MEM32(info_va + 20) = guest_file_time(fi.ftLastWriteTime).dwHighDateTime;
        BRIDGE_MEM32(info_va + 24) = guest_file_time(fi.ftLastWriteTime).dwLowDateTime; /* ChangeTime */
        BRIDGE_MEM32(info_va + 28) = guest_file_time(fi.ftLastWriteTime).dwHighDateTime;
        BRIDGE_MEM32(info_va + 32) = fi.dwFileAttributes;
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 36);
        g_eax = STATUS_SUCCESS;
        break;
    }
    case 5: { /* FileStandardInformation (24 bytes) */
        LONGLONG size;
        if (!GetFileInformationByHandle(handle, &fi)) { g_eax = 0xC0000001u; return; }
        size = ((LONGLONG)fi.nFileSizeHigh << 32) | fi.nFileSizeLow;
        BRIDGE_MEM32(info_va +  0) = (uint32_t)((size + 4095) & ~4095LL);       /* AllocationSize.Lo */
        BRIDGE_MEM32(info_va +  4) = (uint32_t)(((size + 4095) & ~4095LL) >> 32);
        BRIDGE_MEM32(info_va +  8) = fi.nFileSizeLow;                            /* EndOfFile.Lo */
        BRIDGE_MEM32(info_va + 12) = fi.nFileSizeHigh;                           /* EndOfFile.Hi */
        BRIDGE_MEM32(info_va + 16) = fi.nNumberOfLinks;                          /* NumberOfLinks */
        BRIDGE_MEM32(info_va + 20) = (fi.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ? 0x00010000 : 0;
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 24);
        g_eax = STATUS_SUCCESS;
        break;
    }
    case 6: { /* FileInternalInformation (8 bytes: IndexNumber) */
        /* CRI cache validator (sub_00162F85) records the file ID alongside the
         * times; host file indices are stable per-file which is what it needs. */
        if (!GetFileInformationByHandle(handle, &fi)) { g_eax = 0xC0000001u; return; }
        BRIDGE_MEM32(info_va + 0) = fi.nFileIndexLow;
        BRIDGE_MEM32(info_va + 4) = fi.nFileIndexHigh;
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 8);
        g_eax = STATUS_SUCCESS;
        break;
    }
    case 14: { /* FilePositionInformation (8 bytes) */
        LARGE_INTEGER pos, zero;
        zero.QuadPart = 0;
        if (!SetFilePointerEx(handle, zero, &pos, FILE_CURRENT)) { g_eax = 0xC0000001u; return; }
        BRIDGE_MEM32(info_va + 0) = pos.LowPart;
        BRIDGE_MEM32(info_va + 4) = pos.HighPart;
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 8);
        g_eax = STATUS_SUCCESS;
        break;
    }
    case 34: { /* FileNetworkOpenInformation (56 bytes) */
        LONGLONG size;
        if (!GetFileInformationByHandle(handle, &fi)) { g_eax = 0xC0000001u; return; }
        size = ((LONGLONG)fi.nFileSizeHigh << 32) | fi.nFileSizeLow;
        BRIDGE_MEM32(info_va +  0) = guest_file_time(fi.ftLastWriteTime).dwLowDateTime;
        BRIDGE_MEM32(info_va +  4) = guest_file_time(fi.ftLastWriteTime).dwHighDateTime;
        BRIDGE_MEM32(info_va +  8) = guest_file_time(fi.ftLastWriteTime).dwLowDateTime;
        BRIDGE_MEM32(info_va + 12) = guest_file_time(fi.ftLastWriteTime).dwHighDateTime;
        BRIDGE_MEM32(info_va + 16) = guest_file_time(fi.ftLastWriteTime).dwLowDateTime;
        BRIDGE_MEM32(info_va + 20) = guest_file_time(fi.ftLastWriteTime).dwHighDateTime;
        BRIDGE_MEM32(info_va + 24) = guest_file_time(fi.ftLastWriteTime).dwLowDateTime;
        BRIDGE_MEM32(info_va + 28) = guest_file_time(fi.ftLastWriteTime).dwHighDateTime;
        /* AllocationSize at +32, EndOfFile at +40 (XAPI's GetFileSize reads
         * +40; the two used to be swapped, so every size came back rounded
         * up to the next 4 KB). */
        BRIDGE_MEM32(info_va + 32) = (uint32_t)((size + 4095) & ~4095LL);
        BRIDGE_MEM32(info_va + 36) = (uint32_t)(((size + 4095) & ~4095LL) >> 32);
        BRIDGE_MEM32(info_va + 40) = fi.nFileSizeLow;
        BRIDGE_MEM32(info_va + 44) = fi.nFileSizeHigh;
        BRIDGE_MEM32(info_va + 48) = fi.dwFileAttributes;
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 56);
        g_eax = STATUS_SUCCESS;
        break;
    }
    default:
        g_eax = 0xC00000BBu; /* STATUS_NOT_SUPPORTED */
        break;
    }
}

/* ── NtSetInformationFile (ordinal 226, 5 args = 20 bytes) ─ */
static void bridge_NtSetInformationFile(void)
{
    {   int vi = xvf_index(STACK_ARG(0));   /* 1.0.4: a memory file: position only */
        if (vi != -1) {
            if (vi >= 0 && STACK_ARG(4) == 14 && STACK_ARG(2)) {
                s_vf[vi].pos = BRIDGE_MEM32(STACK_ARG(2) + 4) ? 0xFFFFFFFFu : BRIDGE_MEM32(STACK_ARG(2));
                bridge_write_iostatus(STACK_ARG(1), STATUS_SUCCESS, 0);
                g_eax = STATUS_SUCCESS;
            } else g_eax = vi >= 0 ? 0xC0000022u : 0xC0000008u;
            return;
        }
    }
    if (STACK_ARG(4)!=14) stream_files_changed();
    HANDLE   handle    = xbox_fh_resolve(STACK_ARG(0)); /* opaque guest handle */
    uint32_t ios_va    = STACK_ARG(1);
    uint32_t info_va   = STACK_ARG(2);
    /* uint32_t length = STACK_ARG(3); */
    uint32_t infoclass = STACK_ARG(4);

    switch (infoclass) {
    case 14: { /* FilePositionInformation */
        LARGE_INTEGER pos;
        pos.LowPart  = BRIDGE_MEM32(info_va);
        pos.HighPart = BRIDGE_MEM32(info_va + 4);
        SetFilePointerEx(handle, pos, NULL, FILE_BEGIN);
        xbox_fh_mark_dirty(STACK_ARG(0));
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 0);
        g_eax = STATUS_SUCCESS;
        break;
    }
    case 20: { /* FileEndOfFileInformation */
        LARGE_INTEGER eof;
        eof.LowPart  = BRIDGE_MEM32(info_va);
        eof.HighPart = BRIDGE_MEM32(info_va + 4);
        SetFilePointerEx(handle, eof, NULL, FILE_BEGIN);
        SetEndOfFile(handle);
        xbox_fh_mark_dirty(STACK_ARG(0));
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 0);
        g_eax = STATUS_SUCCESS;
        break;
    }
    case 13: { /* FileDispositionInformation */
        FILE_DISPOSITION_INFO fdi;
        fdi.DeleteFile = BRIDGE_MEM32(info_va) ? TRUE : FALSE;
        SetFileInformationByHandle(handle, FileDispositionInfo, &fdi, sizeof(fdi));
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 0);
        g_eax = STATUS_SUCCESS;
        break;
    }
    case 4: { /* FileBasicInformation: CreationTime, LastAccessTime,
               * LastWriteTime, ChangeTime (8 bytes each, 0 = leave alone),
               * FileAttributes. The CRI wxCi cache installer stamps each
               * finished z:\ copy with the d:\ source's times; without this
               * the copies never validated on the next boot. */
        FILETIME ct, at, wt;
        FILETIME *pct = NULL, *pat = NULL, *pwt = NULL;
        BOOL ok;
        ct.dwLowDateTime = BRIDGE_MEM32(info_va +  0); ct.dwHighDateTime = BRIDGE_MEM32(info_va +  4);
        at.dwLowDateTime = BRIDGE_MEM32(info_va +  8); at.dwHighDateTime = BRIDGE_MEM32(info_va + 12);
        wt.dwLowDateTime = BRIDGE_MEM32(info_va + 16); wt.dwHighDateTime = BRIDGE_MEM32(info_va + 20);
        if (ct.dwLowDateTime | ct.dwHighDateTime) pct = &ct;
        if (at.dwLowDateTime | at.dwHighDateTime) pat = &at;
        if (wt.dwLowDateTime | wt.dwHighDateTime) pwt = &wt;
        ok = SetFileTime(handle, pct, pat, pwt);
        if (!ok) {
            /* The guest handle may lack FILE_WRITE_ATTRIBUTES on the host
             * side; retry through a fresh attributes-only handle by path. */
            const WCHAR *path = xbox_fh_path(STACK_ARG(0));
            if (path && path[0]) {
                HANDLE h2 = CreateFileW(path, FILE_WRITE_ATTRIBUTES,
                                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
                if (h2 != INVALID_HANDLE_VALUE) {
                    ok = SetFileTime(h2, pct, pat, pwt);
                    CloseHandle(h2);
                }
            }
        }
        bridge_write_iostatus(ios_va, ok ? STATUS_SUCCESS : 0xC0000022u, 0); /* ACCESS_DENIED */
        g_eax = ok ? STATUS_SUCCESS : 0xC0000022u;
        break;
    }
    default:
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 0);
        g_eax = STATUS_SUCCESS;
        break;
    }
}

/* ── NtQueryVolumeInformationFile (ordinal 218, 5 args = 20 bytes) */
static void bridge_NtQueryVolumeInformationFile(void)
{
    /* handle (STACK_ARG(0)) unused: class-1 volume info is synthesized below */
    uint32_t ios_va    = STACK_ARG(1);
    uint32_t info_va   = STACK_ARG(2);
    /* uint32_t length = STACK_ARG(3); */
    uint32_t infoclass = STACK_ARG(4);

    switch (infoclass) {
    case 3: { /* FileFsSizeInformation (24 bytes) */
        /* Report plenty of free space. (The earlier "drive full" hack — meant
         * to skip the then-broken cache copy — backfired: the boot showed the
         * "not enough free space" prompt (sub_00021F70's first hold checks
         * free blocks >= 0x10000) and waited for input. The copy machinery
         * has since been unblocked by the stack-leak/FPU/share/dir fixes.) */
        BRIDGE_MEM32(info_va +  0) = 1048576;  /* TotalAllocationUnits.Lo */
        BRIDGE_MEM32(info_va +  4) = 0;
        BRIDGE_MEM32(info_va +  8) = 524288;   /* AvailableAllocationUnits */
        BRIDGE_MEM32(info_va + 12) = 0;
        BRIDGE_MEM32(info_va + 16) = 8;        /* SectorsPerAllocationUnit */
        BRIDGE_MEM32(info_va + 20) = 512;      /* BytesPerSector */
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 24);
        g_eax = STATUS_SUCCESS;
        break;
    }
    case 1: { /* FileFsVolumeInformation (0x18 + label) */
        /* The CRI cache validator (sub_00162F85 -> sub_0009D9B8) queries the
         * VOLUME creation time + serial of both d: and z: handles and treats a
         * mismatch vs its recorded values as "cache stale" (a reformatted Xbox
         * cache partition gets a new volume time/serial). Synthesize CONSTANT
         * values so the comparison is stable across boots and across volumes. */
        BRIDGE_MEM32(info_va +  0) = 0x00000000u;  /* VolumeCreationTime.Lo */
        BRIDGE_MEM32(info_va +  4) = 0x01C00000u;  /* VolumeCreationTime.Hi (fixed) */
        BRIDGE_MEM32(info_va +  8) = 0xD0A3D0A3u;  /* VolumeSerialNumber (fixed) */
        BRIDGE_MEM32(info_va + 12) = 0;            /* VolumeLabelLength */
        BRIDGE_MEM32(info_va + 16) = 0;            /* SupportsObjects + pad */
        BRIDGE_MEM32(info_va + 20) = 0;
        bridge_write_iostatus(ios_va, STATUS_SUCCESS, 24);
        g_eax = STATUS_SUCCESS;
        break;
    }
    default:
        g_eax = 0xC00000BBu;
        break;
    }
}

/* ── NtQueryFullAttributesFile (ordinal 210, 2 args = 8 bytes) */
static void bridge_NtQueryFullAttributesFile(void)
{
    uint32_t obj_attrs = STACK_ARG(0);
    uint32_t info_va   = STACK_ARG(1);
    WCHAR win_path[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA fad;
    LONGLONG size;
    const char* xbox_path;

    xbox_path = bridge_get_xbox_path(obj_attrs);
    {   uint32_t vsize = 0;   /* 1.0.4: a memory file */
        if (xvf_lookup(xbox_path, &vsize) && info_va) {
            xvf_times(info_va, 4);
            BRIDGE_MEM32(info_va + 32) = vsize; BRIDGE_MEM32(info_va + 36) = 0;
            BRIDGE_MEM32(info_va + 40) = (vsize + 4095u) & ~4095u; BRIDGE_MEM32(info_va + 44) = 0;
            BRIDGE_MEM32(info_va + 48) = XVF_ATTRS;
            g_eax = STATUS_SUCCESS;
            return;
        }
    }
    if (!xbox_path || !xbox_translate_path(xbox_path, win_path, MAX_PATH)) {
        g_eax = STATUS_OBJECT_PATH_NOT_FOUND;
        return;
    }

    bridge_cache_archive_fallback(xbox_path, win_path, 0, "stat");
    if (!GetFileAttributesExW(win_path, GetFileExInfoStandard, &fad)) {
        DWORD err = GetLastError();
        g_eax = (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND)
                ? STATUS_OBJECT_NAME_NOT_FOUND : 0xC0000001u;
        return;
    }

    size = ((LONGLONG)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
    BRIDGE_MEM32(info_va +  0) = guest_file_time(fad.ftLastWriteTime).dwLowDateTime;
    BRIDGE_MEM32(info_va +  4) = guest_file_time(fad.ftLastWriteTime).dwHighDateTime;
    BRIDGE_MEM32(info_va +  8) = guest_file_time(fad.ftLastWriteTime).dwLowDateTime;
    BRIDGE_MEM32(info_va + 12) = guest_file_time(fad.ftLastWriteTime).dwHighDateTime;
    BRIDGE_MEM32(info_va + 16) = guest_file_time(fad.ftLastWriteTime).dwLowDateTime;
    BRIDGE_MEM32(info_va + 20) = guest_file_time(fad.ftLastWriteTime).dwHighDateTime;
    BRIDGE_MEM32(info_va + 24) = guest_file_time(fad.ftLastWriteTime).dwLowDateTime;
    BRIDGE_MEM32(info_va + 28) = guest_file_time(fad.ftLastWriteTime).dwHighDateTime;
    BRIDGE_MEM32(info_va + 32) = fad.nFileSizeLow;
    BRIDGE_MEM32(info_va + 36) = fad.nFileSizeHigh;
    BRIDGE_MEM32(info_va + 40) = (uint32_t)((size + 4095) & ~4095LL);
    BRIDGE_MEM32(info_va + 44) = (uint32_t)(((size + 4095) & ~4095LL) >> 32);
    BRIDGE_MEM32(info_va + 48) = fad.dwFileAttributes;
    g_eax = STATUS_SUCCESS;
}

/* ── NtFlushBuffersFile (ordinal 198, 2 args = 8 bytes) ─── */
static void bridge_NtFlushBuffersFile(void)
{
    HANDLE handle = xbox_fh_resolve(STACK_ARG(0)); /* opaque guest handle */
    uint32_t ios_va = STACK_ARG(1);
    FlushFileBuffers(handle);
    bridge_write_iostatus(ios_va, STATUS_SUCCESS, 0);
    g_eax = STATUS_SUCCESS;
}

/* ── NtDeleteFile (ordinal 195, 1 arg = 4 bytes) ─────── */
static void bridge_NtDeleteFile(void)
{
    stream_files_changed();
    uint32_t obj_attrs = STACK_ARG(0);
    WCHAR win_path[MAX_PATH];
    const char* xbox_path = bridge_get_xbox_path(obj_attrs);

    if (!xbox_path || !xbox_translate_path(xbox_path, win_path, MAX_PATH)) {
        g_eax = STATUS_OBJECT_PATH_NOT_FOUND;
        return;
    }

    if (DeleteFileW(win_path) || RemoveDirectoryW(win_path))
        g_eax = STATUS_SUCCESS;
    else
        g_eax = STATUS_OBJECT_NAME_NOT_FOUND;
}

/* ── NtQueryDirectoryFile (ordinal 207, 10 args = 40 bytes) ─
 * Xbox signature (per cxbx): (FileHandle, Event, ApcRoutine, ApcContext,
 * IoStatusBlock, FileInformation, Length, FileInformationClass, FileMask,
 * RestartScan). FileMask is a counted STRING; FileMask==NULL means "continue
 * the previous enumeration on this handle", so per-handle find state is kept. */
#define QDIR_MAX_ENUM 8
typedef struct { HANDLE dir; HANDLE find; int disc_next; int disc; } DirectoryEnumeration;   /* rollback.441: disc */
static DirectoryEnumeration s_qdir_enum[QDIR_MAX_ENUM];
static DirectoryEnumeration s_stream_qdir_enum[QDIR_MAX_ENUM];
static int s_stream_qdir_guard;
static int stream_directory_guard_prepare(void)
{
    int count=0;
    for (unsigned i=0;i<QDIR_MAX_ENUM;++i) if (s_qdir_enum[i].find) {
        if (s_qdir_enum[i].find==INVALID_HANDLE_VALUE || !s_qdir_enum[i].dir) return -1;
        unsigned j;
        for (j=0;j<s_fh_next && j<XFH_MAX;++j)
            if (s_fh[j]==s_qdir_enum[i].dir) break;
        if (j==s_fh_next || j==XFH_MAX) return -1;
        for (j=0;j<i;++j)
            if (s_qdir_enum[j].find==s_qdir_enum[i].find) return -1;
        ++count;
    }
    return count;
}
static void stream_directory_guard_begin(void)
{
    /* Process-local retained state, not a serialized/reopenable find cursor.
     * All queries/restarts/guest closes invalidate BEFORE changing this table
     * or advancing FindNextFileW. A valid snapshot may only leave it untouched.
     * These operations and checkpoint calls run on the primary guest thread. */
    memcpy(s_stream_qdir_enum,s_qdir_enum,sizeof(s_qdir_enum));
    s_stream_qdir_guard=1;
}
static int stream_directory_guard_valid(void)
{
    return s_stream_qdir_guard &&
        !memcmp(s_stream_qdir_enum,s_qdir_enum,sizeof(s_qdir_enum));
}
static void stream_directory_guard_end(void)
{
    s_stream_qdir_guard=0;
    memset(s_stream_qdir_enum,0,sizeof(s_stream_qdir_enum));
}
static void stream_directory_handle_closed(HANDLE handle)
{
    /* A find cursor belongs to the guest directory handle. Leaving it alive
     * after close both leaks it and can alias a subsequently recycled HANDLE. */
    for (unsigned i=0;i<QDIR_MAX_ENUM;++i) if (s_qdir_enum[i].dir==handle) {
        if (s_qdir_enum[i].find) FindClose(s_qdir_enum[i].find);
        s_qdir_enum[i].find=NULL;
        s_qdir_enum[i].dir=NULL;
    }
}

/* FATX has no "." or ".." entries, so the Xbox kernel never reports them.
 * Win32 FindFirstFile/FindNextFile do, and handing them to the guest broke
 * DOA3's wxCi cache scanner: it registered "." as the one and only file in
 * z:\ (the registry at 0xC057C0 showed n=1, f0='.'), so every later
 * wxCiOpen/wxCiGetFileSize of z:\loadfile.afs reported "not in cache" even
 * though the file opens fine by name. That failed the post-movie load in a
 * retry loop and the title screen never built. */
static int qdir_is_dot_entry(const WCHAR *n)
{
    return n[0] == L'.' && (n[1] == 0 || (n[1] == L'.' && n[2] == 0));
}

static void bridge_NtQueryDirectoryFile(void)
{
    stream_files_changed();
    HANDLE   handle      = xbox_fh_resolve(STACK_ARG(0)); /* opaque guest handle */
    /* arg1: Event, arg2: ApcRoutine, arg3: ApcContext - ignored */
    uint32_t ios_va      = STACK_ARG(4);
    uint32_t info_va     = STACK_ARG(5);
    uint32_t length      = STACK_ARG(6);
    /* arg7: FileInformationClass - always FileDirectoryInformation(1) on Xbox */
    uint32_t filename_va = STACK_ARG(8);  /* FileMask: counted STRING or NULL */
    uint32_t restart     = STACK_ARG(9);  /* BOOLEAN RestartScan */

    WCHAR dir_path[MAX_PATH];
    WCHAR search_path[MAX_PATH];
    DWORD path_len;
    WCHAR* clean_path;
    WIN32_FIND_DATAW fd;
    char filename_ansi[MAX_PATH];
    int name_len;
    int slot = -1, i;
    int have_entry = 0;
    int list_all = 1;   /* rollback.97: the search is "*" */

    if (!info_va || length < 64) {
        bridge_write_iostatus(ios_va, 0xC0000001u, 0);
        g_eax = 0xC0000001u;
        return;
    }

    /* 1.0.4: the CRI takes a file's size (wxCiGetFileSize) by listing its
     * directory with the file's name as the mask. A memory file answers
     * that itself: one entry, then no more until the next mask. */
    {   /* 2.0.1.11: kept by guest id (s_vf_dir), in the full file snapshot */
        const uint32_t gid = STACK_ARG(0);
        char mask[MAX_PATH];
        uint32_t vsize = 0;
        unsigned k;
        mask[0] = 0;
        if (filename_va) {
            uint16_t fn_len = BRIDGE_MEM16(filename_va);
            uint32_t fn_buf = BRIDGE_MEM32(filename_va + 4);
            if (fn_buf && fn_len > 0 && fn_len < MAX_PATH) {
                memcpy(mask, XBOX_TO_NATIVE(fn_buf), fn_len);
                mask[fn_len] = 0;
            }
        }
        if (mask[0] == '@' && !strpbrk(mask, "*?") && xvf_lookup(mask, &vsize)) {
            uint32_t nlen = (uint32_t)strlen(mask);
            memset(XBOX_TO_NATIVE(info_va), 0, length);
            xvf_times(info_va + 8, 4);
            BRIDGE_MEM32(info_va + 40) = vsize;
            BRIDGE_MEM32(info_va + 48) = (vsize + 4095u) & ~4095u;
            BRIDGE_MEM32(info_va + 56) = XVF_ATTRS;
            BRIDGE_MEM32(info_va + 60) = nlen;
            if (64 + nlen <= length) memcpy(XBOX_TO_NATIVE(info_va + 64), mask, nlen);
            for (k = 0; k < XVF_DIRS && s_vf_dir[k] != gid; k++) {}
            if (k == XVF_DIRS) { s_vf_dir[s_vf_dir_next++ % XVF_DIRS] = gid; xvf_changed(); }
            bridge_write_iostatus(ios_va, STATUS_SUCCESS, 64 + nlen);
            g_eax = STATUS_SUCCESS;
            return;
        }
        for (k = 0; k < XVF_DIRS; k++)
            if (gid && s_vf_dir[k] == gid) {
                s_vf_dir[k] = 0;
                xvf_changed();
                if (!filename_va && !restart) {   /* the listing after the memory file */
                    bridge_write_iostatus(ios_va, 0x80000006u, 0);   /* STATUS_NO_MORE_FILES */
                    g_eax = 0x80000006u;
                    return;
                }
            }
    }

    /* Find existing enumeration state for this handle. */
    for (i = 0; i < QDIR_MAX_ENUM; i++)
        if (s_qdir_enum[i].dir == handle && s_qdir_enum[i].find) { slot = i; break; }


    {   static int s_call_log = 0;
        if (s_call_log < 24) { s_call_log++;
             } }

    if (filename_va || restart || slot < 0) {
        /* (Re)start the enumeration. */
        if (slot >= 0) { FindClose(s_qdir_enum[slot].find); s_qdir_enum[slot].find = NULL; }

        path_len = GetFinalPathNameByHandleW(handle, dir_path, MAX_PATH, FILE_NAME_NORMALIZED);
        if (path_len == 0 || path_len >= MAX_PATH) {
            bridge_write_iostatus(ios_va, 0xC0000001u, 0);
            g_eax = 0xC0000001u;
            return;
        }
        clean_path = dir_path;
        if (wcsncmp(clean_path, L"\\\\?\\", 4) == 0)
            clean_path += 4;

        {
            WCHAR pattern[MAX_PATH]; int have_pat = 0;
            if (filename_va) {
                uint16_t fn_len = BRIDGE_MEM16(filename_va);
                uint32_t fn_buf = BRIDGE_MEM32(filename_va + 4);
                if (fn_buf && fn_len > 0 && fn_len < MAX_PATH) {
                    const char* fn_str = (const char*)XBOX_TO_NATIVE(fn_buf);
                    int wl = MultiByteToWideChar(CP_ACP, 0, fn_str, fn_len, pattern, MAX_PATH - 1);
                    pattern[wl > 0 ? wl : 0] = L'\0';
                    have_pat = (wl > 0);
                }
            }
            swprintf_s(search_path, MAX_PATH, L"%s\\%s", clean_path,
                       have_pat ? pattern : L"*");
            list_all = !have_pat || !wcscmp(pattern, L"*") || !wcscmp(pattern, L"*.*");
        }

        {
            HANDLE fh = FindFirstFileW(search_path, &fd);
            static int s_qdir_log = 0;
            if (s_qdir_log < 24) {
                s_qdir_log++;
                {   /* Name the guest scanner: it takes one entry per directory
                     * and stops, which is why the wxCi cache registry holds
                     * only '\bgm.afs'. */
                    void *bt[10]; USHORT nb = CaptureStackBackTrace(1, 10, bt, NULL); int bi;
                }
            }
            if (fh == INVALID_HANDLE_VALUE) {
                bridge_write_iostatus(ios_va, 0xC000000Fu, 0); /* STATUS_NO_SUCH_FILE */
                g_eax = 0xC000000Fu;
                return;
            }
            /* Virtual disc root (HDD\D + active version overlay HDD\D\{JP,EU,PP}):
             * always list the 25 canonical disc files in fixed order, keeping
             * subdirectories (JP, EU, PP, 2U) and any stray host files invisible
             * to the game both offline and in netplay. */
            int is_disc = xbox_path_disc_is_root(clean_path);
            int disc_root = xbox_path_netplay_disc_root(clean_path);
            int disc_next = 0;
            if (is_disc && list_all) {
                if (!xbox_path_disc_list_next(&disc_next, &fd)) {
                    FindClose(fh);
                    bridge_write_iostatus(ios_va, 0x80000006u, 0); /* NO_MORE_FILES */
                    g_eax = 0x80000006u;
                    return;
                }
            }
            else while (qdir_is_dot_entry(fd.cFileName) ||
                   (is_disc && ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) ||
                                xbox_path_disc_name_hidden(fd.cFileName)))) {
                if (!FindNextFileW(fh, &fd)) {
                    FindClose(fh);
                    bridge_write_iostatus(ios_va, 0x80000006u, 0); /* NO_MORE_FILES */
                    g_eax = 0x80000006u;
                    return;
                }
            }
            /* store enumeration state */
            if (slot < 0)
                for (i = 0; i < QDIR_MAX_ENUM; i++)
                    if (!s_qdir_enum[i].find) { slot = i; break; }
            if (slot >= 0) { s_qdir_enum[slot].dir = handle; s_qdir_enum[slot].find = fh;
                             s_qdir_enum[slot].disc_next = disc_next;
                             s_qdir_enum[slot].disc = is_disc; }
            if (is_disc) xbox_path_disc_overlay_find(&fd);
            if (is_disc || disc_root) xbox_path_disc_canonical_name(fd.cFileName, MAX_PATH);
            have_entry = 1;
        }
    } else {
        /* Continue the existing enumeration. */
        {   /* Keep the result of the LAST FindNextFileW: on failure fd still
             * holds the previous entry, and returning that again made the
             * enumeration never terminate. */
            BOOL more;
            if (s_qdir_enum[slot].disc_next > 0)       /* rollback.97 */
                more = xbox_path_disc_list_next(&s_qdir_enum[slot].disc_next, &fd);
            else do {
                more = FindNextFileW(s_qdir_enum[slot].find, &fd);
            } while (more && qdir_is_dot_entry(fd.cFileName));
            have_entry = more ? 1 : 0;
            {   static int s_cont_log = 0;
                if (s_cont_log < 24) { s_cont_log++;
                     } }
        }
        if (have_entry) {
            /* fall through with the entry */
            if (s_qdir_enum[slot].disc) xbox_path_disc_overlay_find(&fd);   /* rollback.441: 3++'s own sizes */
        } else {
            FindClose(s_qdir_enum[slot].find);
            s_qdir_enum[slot].find = NULL;
            s_qdir_enum[slot].dir = NULL;
            bridge_write_iostatus(ios_va, 0x80000006u, 0); /* STATUS_NO_MORE_FILES */
            g_eax = 0x80000006u;
            return;
        }
    }

    if (!have_entry) {
        bridge_write_iostatus(ios_va, 0x80000006u, 0);
        g_eax = 0x80000006u;
        return;
    }

    /* Fill Xbox FILE_DIRECTORY_INFORMATION:
     * 0 NextEntryOffset, 4 FileIndex, 8 CreationTime, 16 LastAccessTime,
     * 24 LastWriteTime, 32 ChangeTime, 40 EndOfFile, 48 AllocationSize,
     * 56 FileAttributes, 60 FileNameLength, 64 FileName[] */
    memset(XBOX_TO_NATIVE(info_va), 0, length);
    name_len = WideCharToMultiByte(CP_ACP, 0, fd.cFileName, -1,
                                    filename_ansi, MAX_PATH, NULL, NULL);
    if (name_len > 0) name_len--;

    BRIDGE_MEM32(info_va +  0) = 0; /* NextEntryOffset */
    BRIDGE_MEM32(info_va +  4) = 0; /* FileIndex */
    BRIDGE_MEM32(info_va +  8) = guest_file_time(fd.ftLastWriteTime).dwLowDateTime;
    BRIDGE_MEM32(info_va + 12) = guest_file_time(fd.ftLastWriteTime).dwHighDateTime;
    BRIDGE_MEM32(info_va + 16) = guest_file_time(fd.ftLastWriteTime).dwLowDateTime;
    BRIDGE_MEM32(info_va + 20) = guest_file_time(fd.ftLastWriteTime).dwHighDateTime;
    BRIDGE_MEM32(info_va + 24) = guest_file_time(fd.ftLastWriteTime).dwLowDateTime;
    BRIDGE_MEM32(info_va + 28) = guest_file_time(fd.ftLastWriteTime).dwHighDateTime;
    BRIDGE_MEM32(info_va + 32) = guest_file_time(fd.ftLastWriteTime).dwLowDateTime;
    BRIDGE_MEM32(info_va + 36) = guest_file_time(fd.ftLastWriteTime).dwHighDateTime;
    BRIDGE_MEM32(info_va + 40) = fd.nFileSizeLow;
    BRIDGE_MEM32(info_va + 44) = fd.nFileSizeHigh;
    { LONGLONG sz = ((LONGLONG)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
      BRIDGE_MEM32(info_va + 48) = (uint32_t)((sz + 4095) & ~4095LL);
      BRIDGE_MEM32(info_va + 52) = (uint32_t)(((sz + 4095) & ~4095LL) >> 32); }
    BRIDGE_MEM32(info_va + 56) = fd.dwFileAttributes;
    BRIDGE_MEM32(info_va + 60) = name_len;
    if (name_len > 0 && (uint32_t)(64 + name_len) <= length)
        memcpy(XBOX_TO_NATIVE(info_va + 64), filename_ansi, name_len);

    bridge_write_iostatus(ios_va, STATUS_SUCCESS, 64 + name_len);
    g_eax = STATUS_SUCCESS;
}

/* ── NtOpenSymbolicLinkObject (ordinal 203, 2 args = 8 bytes) */
static void bridge_NtOpenSymbolicLinkObject(void)
{
    uint32_t handle_va = STACK_ARG(0);
    /* arg1: POBJECT_ATTRIBUTES - ignored, we return a dummy */
    bridge_write_handle(handle_va, (HANDLE)(uintptr_t)0xDEAD0001u);
    g_eax = STATUS_SUCCESS;
}

/* ── NtQuerySymbolicLinkObject (ordinal 215, 3 args = 12 bytes) */
static void bridge_NtQuerySymbolicLinkObject(void)
{
    /* uint32_t handle = STACK_ARG(0); */
    uint32_t target_va = STACK_ARG(1);
    uint32_t retlen_va = STACK_ARG(2);
    const char* target = "\\Device\\CdRom0";
    USHORT len = (USHORT)strlen(target);

    if (target_va) {
        uint16_t max_len = BRIDGE_MEM16(target_va + 2);
        uint32_t buf_va  = BRIDGE_MEM32(target_va + 4);
        if (buf_va && len < max_len) {
            memcpy(XBOX_TO_NATIVE(buf_va), target, len + 1);
            BRIDGE_MEM16(target_va) = len;
        }
    }
    if (retlen_va) BRIDGE_MEM32(retlen_va) = (uint32_t)len;
    g_eax = STATUS_SUCCESS;
}

/* ── IoCreateFile (ordinal 67, 10 args = 40 bytes) ────── */
static void bridge_IoCreateFile(void)
{
    /* Same as NtCreateFile with an extra Options arg at the end */
    uint32_t handle_va   = STACK_ARG(0);
    uint32_t access      = STACK_ARG(1);
    uint32_t obj_attrs   = STACK_ARG(2);
    uint32_t iostatus    = STACK_ARG(3);
    uint32_t file_attrs  = STACK_ARG(5);
    uint32_t share       = STACK_ARG(6);
    uint32_t disposition = STACK_ARG(7);
    uint32_t options     = STACK_ARG(8);

    g_eax = (uint32_t)bridge_create_file_impl(
        handle_va, access, obj_attrs, iostatus,
        file_attrs, share, disposition, options);
}

/* ── NtDeviceIoControlFile (ordinal 196, 10 args = 40 bytes) */
static void bridge_NtDeviceIoControlFile(void)
{
    uint32_t ioctl = STACK_ARG(5);
    uint32_t ios_va = STACK_ARG(4);
    bridge_write_iostatus(ios_va, 0xC00000BBu, 0);
    g_eax = 0xC00000BBu; /* STATUS_NOT_IMPLEMENTED */
}

/* ── NtFsControlFile (ordinal 200, 10 args = 40 bytes) ──── */
static void bridge_NtFsControlFile(void)
{
    uint32_t fsctl = STACK_ARG(5);
    uint32_t ios_va = STACK_ARG(4);
    bridge_write_iostatus(ios_va, 0xC00000BBu, 0);
    g_eax = 0xC00000BBu;
}

/* ── NtCreateDirectoryObject (ordinal 188) ──────────────── */
static void bridge_NtCreateDirectoryObject(void)
{
    /* Return STATUS_SUCCESS with a fake handle */
    uint32_t handle_ptr = STACK_ARG(0);
    if (handle_ptr) BRIDGE_MEM32(handle_ptr) = 0xBEEF0010;
    g_eax = 0;  /* STATUS_SUCCESS */
}

/* ── IoCreateSymbolicLink (ordinal 63) ───────────────────── */
static void bridge_IoCreateSymbolicLink(void)
{
    g_eax = 0;  /* STATUS_SUCCESS */
}

/* ── ObReferenceObjectByHandle (ordinal 246) ─────────────── */
static void bridge_ObReferenceObjectByHandle(void)
{
    /* Xbox: NTSTATUS ObReferenceObjectByHandle(HANDLE Handle, PVOID ObjectType, PVOID* Object)
     * 3 args (not 6 like Windows NT).
     * *Object = 0 is LOAD-BEARING: callers pass the object to KeWaitForSingle
     * Object / Ke*Thread — with 0 those become no-ops, which is what the CRI
     * boot handshake needs (returning the handle as the object made thread
     * waits real and deadlocked the partition loads — bisected 2026-07). */
    uint32_t object_ptr = STACK_ARG(2);
    if (object_ptr) BRIDGE_MEM32(object_ptr) = 0;
    g_eax = 0;  /* STATUS_SUCCESS */
    /* A game-task coroutine polling a thread in a tight
     * ObReferenceObjectByHandle + wait loop (e.g. the mwPly frame-sync in
     * the movie blit) must yield or the polled worker never runs and the
     * main thread spins forever (same class as the NtResumeThread fix). */
    {   extern int xbox_fiber_task_step_lookup(void);
        if (xbox_fiber_is_coroutine() && !xbox_fiber_task_step_lookup())
            xbox_fiber_yield();
    }
}

/* ── ObfDereferenceObject (ordinal 250, fastcall: object in ecx) ──
 * Refcount bookkeeping only; objects here are fake handles. No-op. */
static void bridge_ObfDereferenceObject(void)
{
    g_eax = 0;
}

/* ── RtlRaiseException (ordinal 302) ─────────────────────
 * VOID RtlRaiseException(PEXCEPTION_RECORD ExceptionRecord)
 *
 * Called by CRT / SEH code to raise structured exceptions.
 * On Xbox this triggers the kernel exception dispatcher.
 * For recompilation, we log and continue (no real SEH dispatch yet).
 */
static void bridge_RtlRaiseException(void)
{
    uint32_t record_ptr = STACK_ARG(0);
    uint32_t code = record_ptr ? BRIDGE_MEM32(record_ptr) : 0;

    static int raise_count = 0;
    raise_count++;
    if (raise_count <= 10) {
    }

    /* Handle float exceptions by clearing the FPU status.
     *
     * On the real Xbox, RtlRaiseException dispatches through the SEH chain.
     * For float exceptions (0xC0000090-0xC0000096), the CRT exception handler
     * clears the x87/SSE status word and continues execution. Without clearing,
     * the caller re-checks the FPU status, sees the exception still pending,
     * and re-raises in an infinite loop.
     *
     * _clearfp() clears both x87 and SSE exception flags on Windows x64.
     */
    if (code >= 0xC0000090u && code <= 0xC0000096u) {
        _clearfp();
    }

    g_eax = 0;
}

/* ── MmMapIoSpace (ordinal 177) ──────────────────────────
 * PVOID MmMapIoSpace(ULONG_PTR PhysicalAddress, ULONG NumberOfBytes, ULONG Protect)
 *
 * Maps physical I/O memory (GPU registers, etc.) into virtual address space.
 * Allocate from Xbox heap so the returned pointer is a valid Xbox VA.
 */
static void bridge_MmMapIoSpace(void)
{
    uint32_t phys_addr = STACK_ARG(0);
    uint32_t num_bytes = STACK_ARG(1);
    uint32_t protect = STACK_ARG(2);
    uint32_t xbox_va = xbox_HeapAlloc(num_bytes, 4096);


    g_eax = xbox_va;
}

/* ── MmPersistContiguousMemory (ordinal 178) ─────────────
 * VOID MmPersistContiguousMemory(PVOID BaseAddress, ULONG NumberOfBytes, BOOLEAN Persist)
 *
 * Marks contiguous memory as persistent across reboots (for save data).
 * No-op for recompilation.
 */
static void bridge_MmPersistContiguousMemory(void)
{
    /* No-op stub */
    g_eax = 0;
}

/* ── Generic fallback for simple value-only functions ────── */
static void bridge_generic_stub(void)
{
    /* For functions we haven't specifically bridged yet, log and return 0 */
    g_eax = 0;
}

/* ── Dispatch table: ordinal → bridge function + stack arg bytes ── */

typedef void (*bridge_func_t)(void);

/**
 * stdcall arg byte count for each kernel ordinal.
 * On x86 stdcall, the callee cleans (ret N). Our bridges must do the same
 * via g_esp += N after execution so the simulated stack stays balanced.
 *
 * Special cases:
 *   - KfRaiseIrql/KfLowerIrql: fastcall (arg in ecx), 0 stack bytes
 *   - KeSetTimer: DueTime is LARGE_INTEGER (8 bytes on stack) + Timer + Dpc
 */
static int stdcall_args_for_ordinal(ULONG ordinal)
{
    switch (ordinal) {
    /* ── Display / AV ── */
    case   1: return  0;  /* AvGetSavedDataAddress(void) */
    case   2: return 16;  /* AvSendTVEncoderOption(4) */
    case   3: return 24;  /* AvSetDisplayMode(6) */
    case   4: return  4;  /* AvSetSavedDataAddress(1) */

    /* ── Unknown stubs ── */
    case   8: return  0;  /* Unknown_8(void) */
    case  23: return  4;  /* ExQueryPoolBlockSize(ptr): called right after each DSOUND
                           * allocation to accumulate pool statistics (1 arg). */
    case  42: return  0;  /* Unknown_42(void) */

    /* ── Pool Allocator ── */
    case  15: return  8;  /* ExAllocatePoolWithTag(size, tag): the only caller (DSOUND's
                           * sub_001C6AA0) pushes the 'DSND' tag then the size. Popping 4
                           * left the tag on the stack after every sound allocation. */
    case  16: return  8;  /* ExAllocatePoolWithTag(2) */
    /* case  17: DATA export - ExEventObjectType */
    case  24: return  4;  /* ExQueryPoolBlockSize(1) */

    /* ── HAL ── */
    case  40: return  4;  /* HalClearSoftwareInterrupt(1) */
    case  41: return  8;  /* HalDisableSystemInterrupt(2) */
    case  44: return  8;  /* HalGetInterruptVector(Level, &Irql): 2 args. Every DOA3 call site
                           * pushes exactly two (0x1C912C: push &irql, push 5); the D3D and
                           * DSOUND sites also push a callee-saved register BEFORE the args
                           * and pop it afterwards, which was misread as a third argument.
                           * Popping 12 discarded that saved register and skewed every
                           * later pop in CMcpxAPU's stream init (sub_001CE8E6). */
    case  46: return  8;  /* HalReadSMCTrayState(2) */
    case  47: return  8;  /* HalRegisterShutdownNotification(&reg, Register): 2 args.
                           * All 8 call sites push two dwords and the first is a struct
                           * whose first field is a routine pointer (0x1CE9AA). */
    case  49: return  4;  /* HalRequestSoftwareInterrupt(1) */
    case 358: return  0;  /* HalIsResetOrShutdownPending(void) */

    /* ── I/O Manager ── */
    case  62: return 36;  /* IoBuildDeviceIoControlRequest(9) */
    /* case  65: DATA export - IoCompletionObjectType */
    case  67: return 40;  /* IoCreateFile(10) */
    case  69: return  4;  /* IoDeleteDevice(1) */
    /* case  71: DATA export - IoDeviceObjectType */
    case  74: return 12;  /* IoInitializeIrp(3) */
    case  81: return 20;  /* IoSetIoCompletion(5) */
    case  83: return  8;  /* IoStartNextPacket(2) */
    case  84: return 12;  /* IoStartNextPacketByKey(3) */
    case  85: return 16;  /* IoStartPacket(4) */
    case  86: return 32;  /* IoSynchronousDeviceIoControlRequest(8) */
    case  87: return 20;  /* IoSynchronousFsdRequest(5) */
    case 359: return  4;  /* IoMarkIrpMustComplete(1) */

    /* ── Kernel Synchronization ── */
    case  95: return  8;  /* KeAlertThread(2) */
    case  97: return  4;  /* KeBugCheck(1) */
    case  98: return  4;  /* DOA3 KeConnectInterrupt(1 arg, XDK 3911) */
    case  99: return 12;  /* DOA3 KeDelayExecutionThread(WaitMode, Alertable, Interval) */
    case 100: return  4;  /* KeConnectInterrupt(1) */
    case 107: return 12;  /* KeInitializeDpc(3) */
    case 109: return 28;  /* KeInitializeInterrupt(7) */
    case 113: return  8;  /* KeInitializeTimerEx(2) */
    case 119: return 12;  /* KeInsertQueueDpc(3) */
    case 124: return  4;  /* KeQueryBasePriorityThread(1) */
    case 126: return  0;  /* KeQueryPerformanceCounter(void) */
    case 127: return  0;  /* KeQueryPerformanceFrequency(void) */
    case 128: return  4;  /* KeQuerySystemTime(1) */
    case 129: return  0;  /* KeRaiseIrqlToDpcLevel(void) */
    case 137: return  4;  /* KeRemoveQueueDpc(1) */
    case 139: return  4;  /* KeRestoreFloatingPointState(1) */
    case 142: return  4;  /* KeSaveFloatingPointState(1) */
    case 143: return  8;  /* KeSetBasePriorityThread(2) */
    case 145: return 12;  /* KeSetEvent(3) */
    case 149: return 16;  /* KeSetTimer(Timer+DueTime[8]+Dpc) */
    case 150: return 20;  /* KeSetTimerEx(Timer+DueTime[8]+Period+Dpc) */
    case 151: return  4;  /* KeStallExecutionProcessor(1) */
    case 153: return 12;  /* KeSynchronizeExecution(3) */
    /* case 156: DATA export - KeTickCount */
    case 158: return 32;  /* KeWaitForMultipleObjects(8) */
    case 159: return 20;  /* KeWaitForSingleObject(5) */
    case 160: return  0;  /* KfRaiseIrql (fastcall: arg in ecx) */
    case 161: return  0;  /* KfLowerIrql (fastcall: arg in ecx) */

    /* ── Launch Data ── */
    /* case 164: DATA export - LaunchDataPage */

    /* ── Memory Management ── */
    case 165: return  4;  /* MmAllocateContiguousMemory(1) */
    case 166: return 20;  /* MmAllocateContiguousMemoryEx(5) */
    case 168: return  8;  /* MmClaimGpuInstanceMemory(2) */
    case 169: return  8;  /* MmCreateKernelStack(2) */
    case 170: return  8;  /* MmDeleteKernelStack(2) */
    case 171: return  4;  /* MmFreeContiguousMemory(1) */
    case 173: return  4;  /* MmGetPhysicalAddress(1) */
    case 175: return 12;  /* MmLockUnlockBufferPages(3) */
    case 176: return  8;  /* MmLockUnlockPhysicalPage(2) */
    case 177: return 12;  /* MmMapIoSpace(3) */
    case 178: return 12;  /* MmPersistContiguousMemory(3) */
    case 179: return  4;  /* MmQueryAddressProtect(1) */
    case 180: return  4;  /* MmQueryAllocationSize(1) */
    case 181: return  4;  /* MmQueryStatistics(1) */
    case 182: return 12;  /* MmSetAddressProtect(3) */

    /* ── NT Virtual Memory ── */
    case 184: return 20;  /* NtAllocateVirtualMemory(5) */

    /* ── NT File I/O & Handle ── */
    case 187: return  4;  /* NtClose(1) */
    case 189: return 16;  /* NtCreateEvent(4) */
    case 190: return 36;  /* NtCreateFile(9) */
    case 193: return 16;  /* NtCreateSemaphore(4) */
    case 195: return  4;  /* NtDeleteFile(1) */
    case 196: return 40;  /* NtDeviceIoControlFile(10) */
    case 197: return 12;  /* NtDuplicateObject(3) */
    case 198: return  8;  /* NtFlushBuffersFile(2) */
    case 199: return 12;  /* NtFreeVirtualMemory(3) */
    case 200: return 40;  /* NtFsControlFile(10) */
    case 202: return 24;  /* NtOpenFile(6) */
    case 203: return  8;  /* NtOpenSymbolicLinkObject(2) */
    case 207: return 40;  /* NtQueryDirectoryFile(10: incl. FileInformationClass) */
    case 210: return  8;  /* NtQueryFullAttributesFile(2) */
    case 211: return 20;  /* NtQueryInformationFile(5) */
    case 215: return 12;  /* NtQuerySymbolicLinkObject(3) */
    case 217: return 16;  /* NtQueryVirtualMemory(4) */
    case 218: return 20;  /* NtQueryVolumeInformationFile(5) */
    case 219: return 32;  /* NtReadFile(8) */
    case 222: return 12;  /* NtReleaseSemaphore(3) */
    case 225: return  8;  /* NtSetEvent(2) */
    case 226: return 20;  /* NtSetInformationFile(5) */
    case 228: return  8;  /* NtSetSystemTime(2) */
    case 233: return 20;  /* NtWaitForMultipleObjectsEx(5) */
    case 234: return 12;  /* NtWaitForSingleObject(3) */
    case 236: return 32;  /* NtWriteFile(8) */
    case 238: return  0;  /* NtYieldExecution(void) */

    /* ── Object Manager ── */
    case 246: return 12;  /* ObReferenceObjectByHandle(3) - Xbox: Handle,Type,Object* */
    case 247: return 20;  /* ObReferenceObjectByName(5) */
    case 250: return  0;  /* ObfDereferenceObject (fastcall: arg in ecx) */

    /* ── Network / PHY ── */
    case 252: return  4;  /* PhyGetLinkState(1) */
    case 253: return  8;  /* PhyInitialize(2) */

    /* ── Threading ── */
    case 224: return  8;  /* NtResumeThread(2) */
    case 231: return  8;  /* NtSuspendThread(2) */
    case 255: return 40;  /* PsCreateSystemThreadEx(10) */
    case 256: return 12;  /* KeDelayExecutionThread(3) */
    case 258: return  4;  /* PsTerminateSystemThread(1) */
    /* case 259: DATA export - PsThreadObjectType */

    /* ── Runtime Library ── */
    case 260: return 12;  /* RtlAnsiStringToUnicodeString(3) */
    case 269: return 12;  /* RtlCompareMemoryUlong(3) */
    case 277: return  4;  /* RtlEnterCriticalSection(1) */
    case 279: return 12;  /* RtlEqualString(3) */
    case 289: return  8;  /* RtlInitAnsiString(2) */
    case 291: return  4;  /* RtlInitializeCriticalSection(1) */
    case 294: return  4;  /* RtlLeaveCriticalSection(1) */
    case 301: return  4;  /* RtlNtStatusToDosError(1) */
    case 302: return  4;  /* RtlRaiseException(1) */
    case 304: return  8;  /* RtlTimeFieldsToTime(2) */
    case 305: return  8;  /* RtlTimeToTimeFields(2) */
    case 308: return 12;  /* RtlUnicodeStringToAnsiString(3) */
    case 312: return 16;  /* RtlUnwind(4) */
    case 354: return 12;  /* RtlRip(3) */

    /* ── Xbox Identity (data exports) ── */
    /* cases 322-328, 355-357: DATA exports */

    /* ── Port I/O ── */
    case 335: return 12;  /* WRITE_PORT_BUFFER_USHORT(3) */
    case 336: return 12;  /* WRITE_PORT_BUFFER_ULONG(3) */

    /* ── Crypto ── */
    case 337: return  4;  /* XcSHAInit(1) */
    case 338: return 12;  /* XcSHAUpdate(3) */
    case 339: return  8;  /* XcSHAFinal(2) */
    case 340: return 12;  /* XcRC4Key(3) */
    case 344: return 12;  /* XcPKDecPrivate(3) */
    case 345: return  4;  /* XcPKGetKeyLen(1) */
    case 346: return 12;  /* XcVerifyPKCS1Signature(3) */
    case 347: return 20;  /* XcModExp(5) */
    case 349: return 12;  /* XcKeyTable(3) */
    case 353: return  8;  /* XcUpdateCrypto(2) */

    default:  return  0;  /* DATA exports or truly unknown */
    }
}

/* ── DbgPrint (ordinal 14) ───────────────────────────────
 * ULONG DbgPrint(PCHAR Format, ...)  — cdecl varargs.
 * Captures the game's own debug output (a valuable boot oracle). Does a
 * minimal printf over the simulated Xbox stack args. */
static void bridge_DbgPrint(void)
{
    uint32_t fmt_va = STACK_ARG(0);
    if (!fmt_va) { g_eax = 0; return; }
    const char *fmt = (const char *)XBOX_TO_NATIVE(fmt_va);
    char out[1024];
    int o = 0, argi = 1;
    for (const char *p = fmt; *p && o < 1000; p++) {
        if (*p != '%') { out[o++] = *p; continue; }
        char spec[24]; int s = 0; spec[s++] = '%';
        p++;
        while (*p && s < 20 &&
               !(*p=='d'||*p=='i'||*p=='u'||*p=='o'||*p=='x'||*p=='X'||
                 *p=='c'||*p=='s'||*p=='p'||*p=='f'||*p=='e'||*p=='g'||
                 *p=='E'||*p=='G'||*p=='%'))
            spec[s++] = *p++;
        if (!*p) break;
        char c = *p; spec[s++] = c; spec[s] = 0;
        if (c == '%') { out[o++] = '%'; continue; }
        uint32_t a = STACK_ARG(argi++);
        int n = (int)(sizeof(out) - o);
        if (c == 's') {
            const char *str = a ? (const char *)XBOX_TO_NATIVE(a) : "(null)";
            o += snprintf(out + o, n, "%s", str);
        } else if (c == 'c') {
            o += snprintf(out + o, n, "%c", (char)a);
        } else if (c=='f'||c=='e'||c=='g'||c=='E'||c=='G') {
            uint32_t hi = STACK_ARG(argi++);
            uint64_t bits = ((uint64_t)hi << 32) | a; double d;
            memcpy(&d, &bits, 8);
            o += snprintf(out + o, n, "%g", d);
        } else if (c == 'p') {
            o += snprintf(out + o, n, "0x%08X", a);
        } else {
            o += snprintf(out + o, n, spec, a);  /* d/i/u/o/x/X (32-bit) */
        }
        if (o > 1000) o = 1000;
    }
    out[o] = 0;
    g_eax = 0;
}

/* ── KeConnectInterrupt (DOA3 ordinal 98) ────────────────
 * BOOLEAN KeConnectInterrupt(PKINTERRUPT InterruptObject)
 * NOTE: DOA3 (XDK 3911) imports KeConnectInterrupt at ordinal 98 (our kernel's
 * later-XDK table calls 98 "KeBugCheckEx" — wrong for this title). Confirmed by
 * the cxbx trace: ord-98 call takes one InterruptObject and returns 0x01.
 * We have no real interrupts (single-threaded, no GPU IRQ), so just report
 * success so the D3D miniport's GPU-interrupt connect doesn't fail-and-panic. */
static void bridge_KeConnectInterrupt_98(void)
{
    g_eax = 1; /* TRUE */
}

/* ── HalGetInterruptVector (DOA3 ordinal 44) ─────────────
 * ULONG HalGetInterruptVector(ULONG BusInterruptLevel, OUT PKIRQL Irql, ...)
 * cxbx returns 33 for DOA3. Return a non-zero vector and write an IRQL out. */
static void bridge_HalGetInterruptVector_44(void)
{
    uint32_t irql_ptr = STACK_ARG(1);
    if (irql_ptr) BRIDGE_MEM32(irql_ptr) = 0x0B; /* a plausible DIRQL */
    g_eax = 33;
}

/* HalRegisterShutdownNotification (ordinal 47): nothing to do on the host. */
static void bridge_HalRegisterShutdownNotification(void)
{
    g_eax = 0;
}

static bridge_func_t bridge_for_ordinal(ULONG ordinal)
{
    switch (ordinal) {
    /* Debug output */
    case 14: return bridge_DbgPrint;
    /* DOA3 (XDK 3911) interrupt-setup ordinals (differ from our default table) */
    case 44: return bridge_HalGetInterruptVector_44;
    case 98: return bridge_KeConnectInterrupt_98;
    case 99: return bridge_KeDelayExecutionThread;

    /* Threading */
    case 255: return bridge_PsCreateSystemThreadEx;
    case 258: return bridge_PsTerminateSystemThread;
    case 231: return bridge_NtSuspendThread;
    case 224: return bridge_NtResumeThread;

    /* File/Handle */
    case 187: return bridge_NtClose;
    case 109: return bridge_KeInitializeInterrupt;
    case 119: return bridge_KeInsertQueueDpc;
    case 234: return bridge_NtWaitForSingleObject;
    case 190: return bridge_NtCreateFile;
    case 195: return bridge_NtDeleteFile;
    case 196: return bridge_NtDeviceIoControlFile;
    case 198: return bridge_NtFlushBuffersFile;
    case 200: return bridge_NtFsControlFile;
    case 202: return bridge_NtOpenFile;
    case 289: return bridge_RtlInitAnsiString;   /* CRI builds the filename string here */
    case 203: return bridge_NtOpenSymbolicLinkObject;
    case 207: return bridge_NtQueryDirectoryFile;
    case 210: return bridge_NtQueryFullAttributesFile;
    case 211: return bridge_NtQueryInformationFile;
    case 218: return bridge_NtQueryVolumeInformationFile;
    case 219: return bridge_NtReadFile;
    case 226: return bridge_NtSetInformationFile;
    case 236: return bridge_NtWriteFile;

    /* Memory - contiguous */
    case 165: return bridge_MmAllocateContiguousMemory;
    case 166: return bridge_MmAllocateContiguousMemoryEx;
    case 171: return bridge_MmFreeContiguousMemory;
    case 173: return bridge_MmGetPhysicalAddress;
    case 182: return bridge_MmSetAddressProtect;
    case 181: return bridge_MmQueryStatistics;

    /* Memory - virtual */
    case 184: return bridge_NtAllocateVirtualMemory;
    case 199: return bridge_NtFreeVirtualMemory;

    /* Pool */
    case  15: return bridge_ExAllocatePool;
    case  16: return bridge_ExAllocatePoolWithTag;
    case  24: return bridge_ExQueryPoolBlockSize;

    /* IRQL */
    case 160: return bridge_KfRaiseIrql;
    case 161: return bridge_KfLowerIrql;
    case 129: return bridge_KeRaiseIrqlToDpcLevel;

    /* Critical sections */
    case 291: return bridge_RtlInitializeCriticalSection;
    case 277: return bridge_RtlEnterCriticalSection;
    case 294: return bridge_RtlLeaveCriticalSection;

    /* Timing */
    case 126: return bridge_KeQueryPerformanceCounter;
    case 127: return bridge_KeQueryPerformanceFrequency;
    case 128: return bridge_KeQuerySystemTime;
    case 149: return bridge_KeSetTimer;
    case 150: return bridge_KeSetTimer;  /* KeSetTimerEx */

    /* DPC / Timer init */
    case 107: return bridge_KeInitializeDpc;
    case 113: return bridge_KeInitializeTimerEx;

    /* Synchronization */
    case 189: return bridge_NtCreateEvent;
    case 145: return bridge_KeSetEvent;
    case 153: return bridge_KeSynchronizeExecution;
    case 159: return bridge_KeWaitForSingleObject;
    case 238: return bridge_NtYieldExecution;

    /* Hardware */
    case  47: return bridge_HalRegisterShutdownNotification;

    /* Display */
    case   3: return bridge_AvSetDisplayMode;

    /* I/O */
    case  63: return bridge_IoCreateSymbolicLink;
    case  67: return bridge_IoCreateFile;
    case 188: return bridge_NtCreateDirectoryObject;
    case 246: return bridge_ObReferenceObjectByHandle;
    case 250: return bridge_ObfDereferenceObject;

    /* Memory - I/O mapping */
    case 177: return bridge_MmMapIoSpace;
    case 178: return bridge_MmPersistContiguousMemory;

    /* RTL */
    case 301: return bridge_RtlNtStatusToDosError;
    case 302: return bridge_RtlRaiseException;

    default:  return NULL;
    }
}

/* ── Per-slot bridge functions (resolved at init) ────────── */

static bridge_func_t g_slot_bridges[XBOX_KERNEL_THUNK_TABLE_SIZE];
static int g_slot_arg_bytes[XBOX_KERNEL_THUNK_TABLE_SIZE];
static uint8_t g_slot_replay_fast[XBOX_KERNEL_THUNK_TABLE_SIZE];

/* Current dispatching slot */
static int g_kernel_dispatch_slot = -1;

static struct { unsigned long long n; uint32_t esp, arg0; uint16_t ordinal; int16_t fiber; }
    g_ktrace_ring[32];
static volatile unsigned g_ktrace_pos;

unsigned long long xbox_kernel_call_count(void) { return g_kernel_call_count; }

/* Per-ordinal call counts (watchdog report: which kernel calls a stalled
 * loop is still making, long after the [KCALL] trace has stopped). */
static unsigned g_kcount[400];
/* Read on the cooperative game thread for the bounded dispatcher audit. */
void xbox_kernel_copy_counts(uint32_t counts[400])
{
    memcpy(counts,g_kcount,sizeof(g_kcount));
}
void doa3_kcount_dump(void)
{
    int i, shown = 0;
    fprintf(stderr, "[KCOUNT] calls by ordinal:");
    for (i = 0; i < 400; i++)
        if (g_kcount[i]) { fprintf(stderr, " %d:%u", i, g_kcount[i]); shown++; }
    fprintf(stderr, "\n");
}

/* Print the last 32 kernel calls (oldest first). Safe to call from handlers. */
void doa3_ktrace_dump(const char *why)
{
    unsigned end = g_ktrace_pos, i = end > 32 ? end - 32 : 0;
    fprintf(stderr, "[KTRACE] %s: last kernel calls (of %llu):\n", why, g_kernel_call_count);
    for (; i < end; i++)
        fprintf(stderr, "[KTRACE]   #%llu ord=%u fiber=%d esp=%08X a0=%08X\n",
                g_ktrace_ring[i & 31].n, g_ktrace_ring[i & 31].ordinal,
                g_ktrace_ring[i & 31].fiber, g_ktrace_ring[i & 31].esp,
                g_ktrace_ring[i & 31].arg0);
    fflush(stderr);
}

static int kernel_replay_supported(ULONG ordinal,bridge_func_t bridge);
int g_xbox_replay_full_files;   /* rollback.108: the checkpoint saves every file (full binding) */
#if defined(DOA3_XBE_ID_3_1)
extern void sub_001F3FFA(void),sub_001F8C51(void);
#endif
static void kernel_thunk_dispatch(void)
{
    int slot = g_kernel_dispatch_slot;
    bridge_func_t bridge;
    ULONG ordinal;

    if (slot < 0 || slot >= XBOX_KERNEL_THUNK_TABLE_SIZE) {
        (void)xbox_kernel_replay_check(UINT32_MAX,0);
        g_eax = 0;
        g_esp += 4;  /* pop dummy return address */
        return;
    }

    ordinal = g_slot_ordinals[slot];
    bridge = g_slot_bridges[slot];

    /* Reject before clock, scheduler, trace or host bridge side effects. The
     * trial observes the sticky fault at its bounded advance boundary. Zero
     * registers are placeholders, not guest success/failure emulation: the
     * caller must stop the failed trial, not continue ordinary gameplay. */
    if(!xbox_kernel_replay_check(ordinal,g_slot_replay_fast[slot] ? 1 : kernel_replay_supported(ordinal,bridge))){
        g_eax=0;g_edx=0;g_esp+=4+g_slot_arg_bytes[slot];return;
    }

    g_kernel_call_count++;
    if (ordinal < 400) g_kcount[ordinal]++;
    xbox_det_on_kernel_call(ordinal);
    int ran_workers = g_fib_slice_due != 0;
    {   /* worker-thread scheduling point (see xbox_fiber_timeslice). Only
         * once the movie is over (its verified timing is left alone), and
         * never from inside the CRI server pump or with the CRI lock held. */
        if (ran_workers) xbox_fiber_timeslice();
    }
    /* A scheduled worker may have faulted the guard. Do not then run the
     * originally approved bridge after returning from that worker. With no
     * scheduling, only deterministic call counters changed since admission;
     * do not take a second guard lock for that same uninterrupted dispatch. */
    if(ran_workers && !xbox_kernel_replay_healthy()){
        g_eax=0;g_edx=0;g_esp+=4+g_slot_arg_bytes[slot];return;
    }

    /* Flight recorder: skipped during fast resimulation frames. */
    if (!g_xbox_fiber_no_timing) {
        int fib = xbox_fiber_current();
        g_ktrace_ring[g_ktrace_pos & 31].ordinal = (uint16_t)ordinal;
        g_ktrace_ring[g_ktrace_pos & 31].fiber = (int16_t)fib;
        g_ktrace_ring[g_ktrace_pos & 31].esp = g_esp;
        g_ktrace_ring[g_ktrace_pos & 31].arg0 = BRIDGE_MEM32(g_esp + 4);
        g_ktrace_ring[g_ktrace_pos & 31].n = g_kernel_call_count;
        g_ktrace_pos++;
    }

    /* Pop the dummy return address that PUSH32(esp, 0) pushed before RECOMP_ICALL.
     * On real x86, "call [thunk]" pushes a real return address and "ret" pops it.
     * In our model, the bridge is called directly (not via the simulated stack),
     * so we must manually consume the dummy return address. */
    g_esp += 4;

    if (bridge) {
        bridge();
    } else {
        /* No specific bridge - log warning and return 0 */
        if (g_kernel_call_count <= 200) {
        }
        g_eax = 0;
    }

    /* Clean stdcall args from the simulated stack.
     * On real x86, stdcall callee does "ret N" to pop the return address
     * and N bytes of arguments. We already popped the dummy return address
     * above; now pop the args. */
    g_esp += g_slot_arg_bytes[slot];

    if (g_kernel_call_count <= 200) {
    }
}

/* ── Dispatch lookup ────────────────────────────────────── */

/**
 * Look up a kernel thunk by synthetic VA.
 * Called as a fallback when recomp_lookup() returns NULL.
 */
recomp_func_t recomp_lookup_kernel(uint32_t xbox_va)
{
    if (xbox_va >= KERNEL_VA_BASE && xbox_va < KERNEL_VA_END) {
        int slot = (xbox_va - KERNEL_VA_BASE) / 4;
        if (slot >= 0 && slot < XBOX_KERNEL_THUNK_TABLE_SIZE) {
            g_kernel_dispatch_slot = slot;
            return kernel_thunk_dispatch;
        }
    }
    return NULL;
}

/* ── Initialization ─────────────────────────────────────── */

/* ══ Kernel ordinals for XDK 4134 builds (3.1, 3.2, 3++) ═══════════════════
 *
 * The tables above came to this project from another title and were tuned
 * against 3.0 by hand: several ordinals carry the name, argument count or
 * data/function kind of a neighbouring export. 3.0 survives that because the
 * affected calls are rare, overridden, or sit in frame-pointer functions that
 * restore esp on exit. 3.1's D3D/XAPI (XDK 4134) call more of them, and each
 * wrong argument count shifts the guest stack. First casualty:
 * HalReadWritePCISpace (46, 6 args) popped as 2, 16 bytes per call during
 * D3D's miniport init, followed by a silent death.
 *
 * Names, calling conventions and argument counts below are the retail
 * kernel's (cross-checked against Cxbx-Reloaded's export definitions and the
 * push counts at the XBE's own call sites). 3.0 keeps the old tables so its
 * verified behaviour does not move. */
#ifndef DOA3_XBE_ID_USA

/* ExAllocatePool / WithTag keep the block size in a 16-byte header so that
 * ExQueryPoolBlockSize can answer. ExFreePool returns the block to the heap:
 * it used to be a no-op, and DirectSound allocates and frees pool blocks for
 * every stream it creates, so the heap ran out after a few game modes. */
static uint32_t kx_pool_alloc(uint32_t size)
{
    uint32_t va = xbox_HeapAlloc(size + 16, 16);
    if (!va) return 0;
    BRIDGE_MEM32(va) = size;
    BRIDGE_MEM32(va + 4) = 0x6C6F6F50u;   /* 'Pool' */
    return va + 16;
}
static void kx_ExAllocatePool(void)        { g_eax = kx_pool_alloc(STACK_ARG(0)); }
static void kx_ExAllocatePoolWithTag(void) { g_eax = kx_pool_alloc(STACK_ARG(0)); }
static void kx_ExFreePool(void)
{
    uint32_t p = STACK_ARG(0);
    if (p >= 16 && BRIDGE_MEM32(p - 12) == 0x6C6F6F50u) {
        BRIDGE_MEM32(p - 12) = 0;          /* a second free of the same block is ignored */
        xbox_HeapFree(p - 16);
    }
    g_eax = 0;
}
static void kx_ExQueryPoolBlockSize(void)
{
    uint32_t p = STACK_ARG(0);
    g_eax = (p >= 16 && BRIDGE_MEM32(p - 12) == 0x6C6F6F50u) ? BRIDGE_MEM32(p - 16) : 0;
}

/* ExQueryNonVolatileSetting(ValueIndex, &Type, Value, ValueLength, &ResultLength) */
static void kx_ExQueryNonVolatileSetting(void)
{
    uint32_t index = STACK_ARG(0), type_p = STACK_ARG(1), val_p = STACK_ARG(2);
    uint32_t len = STACK_ARG(3), res_p = STACK_ARG(4);
    uint32_t v;
    switch (index) {
    case 7:     v = 1; break;                           /* XC_LANGUAGE: English */
    case 8:     v = video_xc_video_value(); break;      /* XC_VIDEO */
    case 9:     v = 0; break;                           /* XC_AUDIO: stereo */
    case 0x103:                                         /* XC_FACTORY_AV_REGION */
#if defined(DOA3_XBE_ID_MULTI)
        v = DOA3_IS_PAL() ? 0x00800300u : 0x00400200u; break;  /* PAL-I vs NTSC-J */
#elif defined(DOA3_XBE_ID_EUROPE)
        v = 0x00800300u; break;                         /* PAL-I, 50 Hz */
#elif defined(DOA3_XBE_ID_USA)
        v = 0x00400100u; break;                         /* NTSC-M, 60 Hz */
#else
        v = 0x00400200u; break;                         /* NTSC-J, 60 Hz */
#endif
    case 0x104:                                         /* XC_FACTORY_GAME_REGION */
#if defined(DOA3_XBE_ID_MULTI)
        v = DOA3_IS_PAL() ? 4u : 2u; break;             /* rest of world vs Japan */
#elif defined(DOA3_XBE_ID_EUROPE)
        v = 4; break;                                   /* rest of world */
#else
        v = 2; break;                                   /* Japan */
#endif
    default:    v = 0; break;                           /* parental controls etc. */
    }
    if (val_p && len >= 4) BRIDGE_MEM32(val_p) = v;
    if (type_p) BRIDGE_MEM32(type_p) = 4;               /* REG_DWORD */
    if (res_p)  BRIDGE_MEM32(res_p) = 4;
    g_eax = 0;
}

/* HalReadWritePCISpace(Bus, Slot, Register, Buffer, Length, Write): a small
 * config space with the IDs D3D's miniport looks for; writes are dropped. */
static void kx_HalReadWritePCISpace(void)
{
    uint32_t bus = STACK_ARG(0), slot = STACK_ARG(1), reg = STACK_ARG(2);
    uint32_t buf = STACK_ARG(3), len = STACK_ARG(4), wr = STACK_ARG(5) & 0xFF;
    static int s_log;
    uint8_t cfg[256];
    memset(cfg, 0, sizeof cfg);
    if (bus == 1 && (slot & 0x1F) == 0) {               /* NV2A */
        cfg[0] = 0xDE; cfg[1] = 0x10; cfg[2] = 0xA0; cfg[3] = 0x02;
        cfg[8] = 0xA1; cfg[0x0B] = 0x03;                /* rev A1, display controller */
    } else if (bus == 0 && (slot & 0x1F) == 0) {        /* host bridge */
        cfg[0] = 0xDE; cfg[1] = 0x10; cfg[2] = 0xA5; cfg[3] = 0x02;
        cfg[8] = 0xB1; cfg[0x0B] = 0x06;
    }
    if (s_log < 16) {
        s_log++;
        fprintf(stderr, "[PCI] %s bus=%u slot=0x%X reg=0x%X len=%u\n",
                wr ? "write" : "read", bus, slot, reg, len);
    }
    if (!wr && buf)
        for (uint32_t i = 0; i < len; i++)
            BRIDGE_MEM8(buf + i) = (reg + i < 256) ? cfg[reg + i] : 0;
    g_eax = 0;
}

static void kx_HalReturnToFirmware(void)
{
    extern void doa3_ktrace_dump(const char *why);
    fprintf(stderr, "[HALT] HalReturnToFirmware(%u) called by the game (reboot/dashboard request)\n",
            STACK_ARG(0));
    doa3_ktrace_dump("HalReturnToFirmware");
    g_eax = 0;
}
static void kx_HalInitiateShutdown(void)
{
    extern void doa3_ktrace_dump(const char *why);
    fprintf(stderr, "[HALT] HalInitiateShutdown called by the game\n");
    doa3_ktrace_dump("HalInitiateShutdown");
    g_eax = 0;
}
static void kx_KeBugCheck(void)
{
    extern void doa3_ktrace_dump(const char *why);
    fprintf(stderr, "[HALT] KeBugCheck(0x%08X) called by the game\n", STACK_ARG(0));
    doa3_ktrace_dump("KeBugCheck");
    g_eax = 0;
}

/* IoCreateDevice(Driver, ExtSize, Name, Type, Exclusive, &DeviceObject) */
static void kx_IoCreateDevice(void)
{
    uint32_t ext = STACK_ARG(1), out = STACK_ARG(5);
    uint32_t dev = xbox_HeapAlloc(0x60 + ext, 16);
    if (dev) {
        memset(XBOX_TO_NATIVE(dev), 0, 0x60 + ext);
        BRIDGE_MEM16(dev) = 3;                          /* IO_TYPE_DEVICE */
        BRIDGE_MEM16(dev + 2) = 0x60;
        BRIDGE_MEM32(dev + 0x14) = ext ? dev + 0x60 : 0; /* DeviceExtension */
    }
    if (out) BRIDGE_MEM32(out) = dev;
    g_eax = dev ? 0 : 0xC000009Au;                      /* STATUS_INSUFFICIENT_RESOURCES */
}
static void kx_IoInvalidDeviceRequest(void) { g_eax = 0xC0000010u; }

static void kx_KeQueryInterruptTime(void)
{
    LARGE_INTEGER c, f;
    static LONGLONG s_t0;
    c = xbox_KeQueryPerformanceCounter();   /* 1.0.2: holds with Frame advance */
    QueryPerformanceFrequency(&f);
    if (!s_t0) s_t0 = c.QuadPart;
    uint64_t t = (uint64_t)((double)(c.QuadPart - s_t0) * 1e7 / (double)f.QuadPart);
    g_eax = (uint32_t)t; g_edx = (uint32_t)(t >> 32);
}

/* MmCreateKernelStack(Size, Debugger): returns the top of a fresh stack. */
static void kx_MmCreateKernelStack(void)
{
    uint32_t size = (STACK_ARG(0) + 0xFFF) & ~0xFFFu;
    uint32_t base = xbox_HeapAlloc(size + 0x1000, 0x1000);
    g_eax = base ? base + size + 0x1000 : 0;
}
/* AvGet/SetSavedDataAddress: D3D keeps a copy of the displayed frame here
 * across display-mode changes (PersistDisplay) and frees the previous copy
 * through AvGetSavedDataAddress before saving a new one. Returning 0 leaked
 * a 720x480x4 block on every mode change. */
static uint32_t s_av_saved_data;
static void kx_AvGetSavedDataAddress(void) { g_eax = s_av_saved_data; }
static void kx_AvSetSavedDataAddress(void) { s_av_saved_data = STACK_ARG(0); g_eax = 0; }
/* MmQueryAllocationSize(BaseAddress) */
static void kx_MmQueryAllocationSize(void) { g_eax = xbox_HeapBlockSize(STACK_ARG(0)); }
static void kx_MmQueryAddressProtect(void) { g_eax = 0x04; }   /* PAGE_READWRITE */

/* NtQueryVirtualMemory(BaseAddress, MEMORY_BASIC_INFORMATION *) */
static void kx_NtQueryVirtualMemory(void)
{
    uint32_t a = STACK_ARG(0) & ~0xFFFu, mbi = STACK_ARG(1);
    if (mbi) {
        BRIDGE_MEM32(mbi + 0)  = a;
        BRIDGE_MEM32(mbi + 4)  = a;
        BRIDGE_MEM32(mbi + 8)  = 0x04;
        BRIDGE_MEM32(mbi + 12) = 0x1000;
        BRIDGE_MEM32(mbi + 16) = 0x1000;                /* MEM_COMMIT */
        BRIDGE_MEM32(mbi + 20) = 0x04;
        BRIDGE_MEM32(mbi + 24) = 0x20000;               /* MEM_PRIVATE */
    }
    g_eax = 0;
}

static void kx_RtlTimeToTimeFields(void)
{
    uint32_t t = STACK_ARG(0), tf = STACK_ARG(1);
    if (t && tf) xbox_RtlTimeToTimeFields(XBOX_TO_NATIVE(t), XBOX_TO_NATIVE(tf));
    g_eax = 0;
}
static void kx_RtlTimeFieldsToTime(void)
{
    uint32_t tf = STACK_ARG(0), t = STACK_ARG(1);
    g_eax = (tf && t) ? (uint32_t)xbox_RtlTimeFieldsToTime(XBOX_TO_NATIVE(tf), XBOX_TO_NATIVE(t)) : 0;
}
static void kx_RtlCompareMemoryUlong(void)
{
    uint32_t src = STACK_ARG(0), len = STACK_ARG(1) & ~3u, pat = STACK_ARG(2), n = 0;
    while (n < len && BRIDGE_MEM32(src + n) == pat) n += 4;
    g_eax = n;
}
static void kx_RtlEqualString(void)
{
    uint32_t a = STACK_ARG(0), b = STACK_ARG(1), ci = STACK_ARG(2) & 0xFF;
    uint16_t la = BRIDGE_MEM16(a), lb = BRIDGE_MEM16(b);
    uint32_t pa = BRIDGE_MEM32(a + 4), pb = BRIDGE_MEM32(b + 4);
    int eq = (la == lb);
    for (uint16_t i = 0; eq && i < la; i++) {
        int x = BRIDGE_MEM8(pa + i), y = BRIDGE_MEM8(pb + i);
        if (ci) { if (x >= 'a' && x <= 'z') x -= 32; if (y >= 'a' && y <= 'z') y -= 32; }
        eq = (x == y);
    }
    g_eax = eq;
}

static void kx_XcSHAInit(void)   { xbox_XcSHAInit(XBOX_TO_NATIVE(STACK_ARG(0))); g_eax = 0; }
static void kx_XcSHAUpdate(void)
{
    xbox_XcSHAUpdate(XBOX_TO_NATIVE(STACK_ARG(0)), XBOX_TO_NATIVE(STACK_ARG(1)), STACK_ARG(2));
    g_eax = 0;
}
static void kx_XcSHAFinal(void)
{
    xbox_XcSHAFinal(XBOX_TO_NATIVE(STACK_ARG(0)), XBOX_TO_NATIVE(STACK_ARG(1)));
    g_eax = 0;
}

/* NtUserIoApcDispatcher(ApcContext, IoStatusBlock, Reserved): XAPI's I/O
 * completion APC. ApcContext is the caller's completion routine and the
 * IO_STATUS_BLOCK is the head of its OVERLAPPED. */
static void kx_NtUserIoApcDispatcher(void)
{
    uint32_t routine = STACK_ARG(0), iosb = STACK_ARG(1);
    uint32_t status = iosb ? BRIDGE_MEM32(iosb) : 0, info = iosb ? BRIDGE_MEM32(iosb + 4) : 0;
    uint32_t err = 0, xfer = 0;
    recomp_func_t fn;
    if ((int32_t)status >= 0) xfer = info;
    else { uint32_t s = g_esp; g_esp -= 4; BRIDGE_MEM32(g_esp) = status;
           bridge_RtlNtStatusToDosError(); err = g_eax; g_esp = s; }
    fn = routine ? recomp_lookup_manual(routine) : NULL;
    if (routine && !fn) fn = recomp_lookup(routine);
    if (fn) {
        uint32_t saved = g_esp;
        g_esp -= 4; BRIDGE_MEM32(g_esp) = iosb;         /* lpOverlapped */
        g_esp -= 4; BRIDGE_MEM32(g_esp) = xfer;
        g_esp -= 4; BRIDGE_MEM32(g_esp) = err;
        g_esp -= 4; BRIDGE_MEM32(g_esp) = 0;            /* return address */
        fn();
        g_esp = saved;
    }
    g_eax = 0;
}

typedef struct { uint16_t ord; uint8_t args; uint8_t kind; bridge_func_t fn; uint32_t data_ofs; } KxOrd;
enum { KX_FUNC = 0, KX_DATA = 1 };
#define KF(o, bytes, f) { o, bytes, KX_FUNC, f, 0 }
#define KD(o, ofs)      { o, 0, KX_DATA, NULL, ofs }
static const KxOrd g_kx_ords[] = {
    KF(  1,  0, kx_AvGetSavedDataAddress),
    KF(  2, 16, NULL),                          /* AvSendTVEncoderOption */
    KF(  3, 24, bridge_AvSetDisplayMode),
    KF(  4,  4, kx_AvSetSavedDataAddress),
    KF(  5,  0, NULL),                          /* DbgBreakPoint */
    KF(  8,  0, bridge_DbgPrint),               /* cdecl */
    KF( 14,  4, kx_ExAllocatePool),
    KF( 15,  8, kx_ExAllocatePoolWithTag),
    KD( 16, KDATA_EVENT_OBJ_TYPE),              /* ExEventObjectType */
    KF( 17,  4, kx_ExFreePool),
    KF( 23,  4, kx_ExQueryPoolBlockSize),
    KF( 24, 20, kx_ExQueryNonVolatileSetting),
    KD( 40, KDATA_HAL_DISK_CACHE_PARTITIONS),   /* HalDiskCachePartitionCount */
    KF( 44,  8, bridge_HalGetInterruptVector_44),
    KF( 46, 24, kx_HalReadWritePCISpace),
    KF( 47,  8, bridge_HalRegisterShutdownNotification),
    KF( 49,  4, kx_HalReturnToFirmware),
    KF( 65, 24, kx_IoCreateDevice),
    KF( 67,  8, bridge_IoCreateSymbolicLink),
    KF( 74,  8, kx_IoInvalidDeviceRequest),
    KF( 81,  4, NULL),                          /* IoStartNextPacket */
    KF( 83, 12, NULL),                          /* IoStartPacket */
    KF( 87,  0, NULL),                          /* IofCompleteRequest (fastcall) */
    KF( 95,  4, kx_KeBugCheck),
    KF( 97,  4, NULL),                          /* KeCancelTimer: timers are not armed (KeSetTimer) */
    KF( 98,  4, bridge_KeConnectInterrupt_98),
    KF( 99, 12, bridge_KeDelayExecutionThread),
    KF(100,  4, NULL),                          /* KeDisconnectInterrupt */
    KF(107, 12, bridge_KeInitializeDpc),
    KF(109, 28, bridge_KeInitializeInterrupt),
    KF(113,  8, bridge_KeInitializeTimerEx),
    KF(119, 12, bridge_KeInsertQueueDpc),
    KF(124,  4, NULL),                          /* KeQueryBasePriorityThread */
    KF(125,  0, kx_KeQueryInterruptTime),
    KF(126,  0, bridge_KeQueryPerformanceCounter),
    KF(127,  0, bridge_KeQueryPerformanceFrequency),
    KF(128,  4, bridge_KeQuerySystemTime),
    KF(129,  0, bridge_KeRaiseIrqlToDpcLevel),
    KF(137,  4, NULL),                          /* KeRemoveQueueDpc */
    KF(139,  4, NULL),                          /* KeRestoreFloatingPointState */
    KF(142,  4, NULL),                          /* KeSaveFloatingPointState */
    KF(143,  8, NULL),                          /* KeSetBasePriorityThread */
    KF(144,  8, NULL),                          /* KeSetDisableBoostThread */
    KF(145, 12, bridge_KeSetEvent),
    KF(149, 16, bridge_KeSetTimer),
    KF(150, 20, bridge_KeSetTimer),             /* KeSetTimerEx */
    KF(151,  4, NULL),                          /* KeStallExecutionProcessor */
    KF(153, 12, bridge_KeSynchronizeExecution),
    KD(156, KDATA_TICK_COUNT),
    KF(159, 20, bridge_KeWaitForSingleObject),
    KF(160,  0, bridge_KfRaiseIrql),            /* fastcall */
    KF(161,  0, bridge_KfLowerIrql),            /* fastcall */
    KD(164, KDATA_LAUNCH_DATA_PAGE),
    KF(165,  4, bridge_MmAllocateContiguousMemory),
    KF(166, 20, bridge_MmAllocateContiguousMemoryEx),
    KF(168,  8, NULL),                          /* MmClaimGpuInstanceMemory: 0, as on 3.0 */
    KF(169,  8, kx_MmCreateKernelStack),
    KF(170,  8, NULL),                          /* MmDeleteKernelStack: stacks are kept */
    KF(171,  4, bridge_MmFreeContiguousMemory),
    KF(173,  4, bridge_MmGetPhysicalAddress),
    KF(175, 12, NULL),                          /* MmLockUnlockBufferPages */
    KF(176,  8, NULL),                          /* MmLockUnlockPhysicalPage */
    KF(178, 12, bridge_MmPersistContiguousMemory),
    KF(179,  4, kx_MmQueryAddressProtect),
    KF(180,  4, kx_MmQueryAllocationSize),
    KF(181,  4, bridge_MmQueryStatistics),
    KF(182, 12, bridge_MmSetAddressProtect),
    KF(184, 20, bridge_NtAllocateVirtualMemory),
    KF(187,  4, bridge_NtClose),
    KF(189, 16, bridge_NtCreateEvent),
    KF(190, 36, bridge_NtCreateFile),
    KF(195,  4, bridge_NtDeleteFile),
    KF(196, 40, bridge_NtDeviceIoControlFile),
    KF(198,  8, bridge_NtFlushBuffersFile),
    KF(199, 12, bridge_NtFreeVirtualMemory),
    KF(200, 40, bridge_NtFsControlFile),
    KF(202, 24, bridge_NtOpenFile),
    KF(203,  8, bridge_NtOpenSymbolicLinkObject),
    KF(207, 40, bridge_NtQueryDirectoryFile),
    KF(210,  8, bridge_NtQueryFullAttributesFile),
    KF(211, 20, bridge_NtQueryInformationFile),
    KF(215, 12, bridge_NtQuerySymbolicLinkObject),
    KF(217,  8, kx_NtQueryVirtualMemory),
    KF(218, 20, bridge_NtQueryVolumeInformationFile),
    KF(219, 32, bridge_NtReadFile),
    KF(224,  8, bridge_NtResumeThread),
    KF(225,  8, NULL),                          /* NtSetEvent */
    KF(226, 20, bridge_NtSetInformationFile),
    KF(231,  8, bridge_NtSuspendThread),
    KF(232, 12, kx_NtUserIoApcDispatcher),
    KF(233, 12, bridge_NtWaitForSingleObject),  /* (Handle, Alertable, Timeout) */
    KF(234, 16, bridge_NtWaitForSingleObject),  /* Ex: (Handle, Mode, Alertable, Timeout) */
    KF(236, 32, bridge_NtWriteFile),
    KF(238,  0, bridge_NtYieldExecution),
    KF(246, 12, bridge_ObReferenceObjectByHandle),
    KF(250,  0, bridge_ObfDereferenceObject),   /* fastcall */
    KF(255, 40, bridge_PsCreateSystemThreadEx),
    KF(258,  4, bridge_PsTerminateSystemThread),
    KD(259, KDATA_THREAD_OBJ_TYPE),
    KF(269, 12, kx_RtlCompareMemoryUlong),
    KF(277,  4, bridge_RtlEnterCriticalSection),
    KF(279, 12, kx_RtlEqualString),
    KF(289,  8, bridge_RtlInitAnsiString),
    KF(291,  4, bridge_RtlInitializeCriticalSection),
    KF(294,  4, bridge_RtlLeaveCriticalSection),
    KF(301,  4, bridge_RtlNtStatusToDosError),
    KF(302,  4, bridge_RtlRaiseException),
    KF(304,  8, kx_RtlTimeFieldsToTime),
    KF(305,  8, kx_RtlTimeToTimeFields),
    KF(312, 16, NULL),                          /* RtlUnwind */
    KD(322, KDATA_HARDWARE_INFO),
    KD(323, KDATA_HD_KEY),
    KD(324, KDATA_KRNL_VERSION),
    KD(325, KDATA_SIGNATURE_KEY),
    KF(327,  4, NULL),                          /* XeLoadSection: every section is already mapped */
    KF(328,  4, NULL),                          /* XeUnloadSection */
    KF(335,  4, kx_XcSHAInit),
    KF(336, 12, kx_XcSHAUpdate),
    KF(337,  8, kx_XcSHAFinal),
    KD(354, KDATA_ALT_SIGNATURE_KEYS),          /* XboxAlternateSignatureKeys */
    KD(355, KDATA_LAN_KEY),
    KD(356, KDATA_HAL_BOOT_SMC_VIDEO_MODE),     /* HalBootSMCVideoMode */
    KD(357, KDATA_XE_PUBLIC_KEY),
    KF(358,  0, NULL),                          /* HalIsResetOrShutdownPending: FALSE */
    KF(359,  4, NULL),                          /* IoMarkIrpMustComplete */
    KF(360,  0, kx_HalInitiateShutdown),
};
#undef KF
#undef KD

/* 1 when the ordinal is in the table; fills the data VA (data export) or the
 * bridge and stdcall argument bytes (function). */
static int kx_resolve(ULONG ordinal, uint32_t *data_va, bridge_func_t *fn, int *arg_bytes)
{
    for (size_t i = 0; i < sizeof g_kx_ords / sizeof g_kx_ords[0]; i++) {
        const KxOrd *k = &g_kx_ords[i];
        if (k->ord != ordinal) continue;
        if (k->kind == KX_DATA) { *data_va = XBOX_KERNEL_DATA_BASE + k->data_ofs; return 1; }
        *data_va = 0; *fn = k->fn ? k->fn : bridge_generic_stub; *arg_bytes = k->args;
        return 1;
    }
    return 0;
}
#endif /* !DOA3_XBE_ID_USA */

/**
 * Resolve the kernel thunk table in Xbox memory.
 *
 * Must be called AFTER xbox_MemoryLayoutInit() so Xbox memory is mapped.
 *
 * Reads the actual ordinals from the XBE memory thunk table (0x80000000|ordinal),
 * resolves each to a per-ordinal bridge function, and replaces the entry
 * with a synthetic VA for dispatch.
 */
void xbox_kernel_bridge_init(void)
{
    xbox_interrupt_reset(&s_interrupts);
    int i;
    int resolved = 0;
    int bridged = 0;
    int unbridged = 0;
    DWORD old_protect;


    /* The thunk table lives in .rdata which is marked PAGE_READONLY.
     * Temporarily make it writable so we can patch the ordinals. */
    VirtualProtect(
        (LPVOID)((uintptr_t)XBOX_KERNEL_THUNK_TABLE_BASE + g_xbox_mem_offset),
        XBOX_KERNEL_THUNK_TABLE_SIZE * 4,
        PAGE_READWRITE,
        &old_protect
    );

    /* Initialize kernel data export values first */
    kernel_data_init();

    for (i = 0; i < XBOX_KERNEL_THUNK_TABLE_SIZE; i++) {
        uint32_t va = XBOX_KERNEL_THUNK_TABLE_BASE + i * 4;
        uint32_t current = BRIDGE_MEM32(va);

        if (current & 0x80000000) {
            /* Read the actual ordinal from Xbox memory */
            ULONG ordinal = current & 0x7FFFFFFF;
            g_slot_ordinals[i] = ordinal;

#ifndef DOA3_XBE_ID_USA
            {   /* XDK 4134 builds: the corrected table (see g_kx_ords) */
                uint32_t kva = 0; bridge_func_t kfn = NULL; int kargs = 0;
                if (kx_resolve(ordinal, &kva, &kfn, &kargs)) {
                    if (kva) {
                        BRIDGE_MEM32(va) = kva;
                    } else {
                        g_slot_bridges[i] = kfn;
                        g_slot_arg_bytes[i] = kargs;
#if defined(DOA3_XBE_ID_3_1)
                        g_slot_replay_fast[i] = (uint8_t)(
                            (ordinal==14 && kfn==kx_ExAllocatePool) ||
                            (ordinal==15 && kfn==kx_ExAllocatePoolWithTag) ||
                            (ordinal==17 && kfn==kx_ExFreePool) ||
                            (ordinal==23 && kfn==kx_ExQueryPoolBlockSize) ||
                            (ordinal==107 && kfn==bridge_KeInitializeDpc) ||
                            (ordinal==109 && kfn==bridge_KeInitializeInterrupt) ||
                            (ordinal==119 && kfn==bridge_KeInsertQueueDpc) ||
                            ((ordinal==124 || ordinal==143 || ordinal==175) && kfn==bridge_generic_stub) ||
                            (ordinal==126 && kfn==bridge_KeQueryPerformanceCounter) ||
                            (ordinal==127 && kfn==bridge_KeQueryPerformanceFrequency) ||
                            (ordinal==128 && kfn==bridge_KeQuerySystemTime) ||
                            (ordinal==145 && kfn==bridge_KeSetEvent) ||
                            (ordinal==160 && kfn==bridge_KfRaiseIrql) ||
                            (ordinal==161 && kfn==bridge_KfLowerIrql) ||
                            (ordinal==179 && kfn==kx_MmQueryAddressProtect) ||
                            (ordinal==180 && kfn==kx_MmQueryAllocationSize) ||
                            (ordinal==250 && kfn==bridge_ObfDereferenceObject) ||
                            (ordinal==277 && kfn==bridge_RtlEnterCriticalSection) ||
                            (ordinal==294 && kfn==bridge_RtlLeaveCriticalSection));
#endif
                        BRIDGE_MEM32(va) = KERNEL_VA_BASE + i * 4;
                    }
                    resolved++; bridged++;
                    continue;
                }
                fprintf(stderr, "[KERNEL] ordinal %lu not in the 4134 table (old mapping used)\n",
                        (unsigned long)ordinal);
            }
#endif
            /* Check if this is a data export */
            uint32_t data_va = kernel_data_va_for_ordinal(ordinal);
            if (data_va) {
                /* DATA export: point thunk to actual data in mapped memory.
                 * This allows the game to dereference the thunk entry. */
                BRIDGE_MEM32(va) = data_va;
                resolved++;
                bridged++;
                continue;
            }

            /* FUNCTION export: use synthetic VA for dispatch */
            g_slot_bridges[i] = bridge_for_ordinal(ordinal);
            g_slot_arg_bytes[i] = stdcall_args_for_ordinal(ordinal);
            if (g_slot_bridges[i]) {
                bridged++;
            } else {
                unbridged++;
            }

            /* Replace Xbox memory entry with synthetic VA */
            uint32_t synthetic = KERNEL_VA_BASE + i * 4;
            BRIDGE_MEM32(va) = synthetic;
            resolved++;
        }
    }

    /* Restore original protection */
    VirtualProtect(
        (LPVOID)((uintptr_t)XBOX_KERNEL_THUNK_TABLE_BASE + g_xbox_mem_offset),
        XBOX_KERNEL_THUNK_TABLE_SIZE * 4,
        old_protect,
        &old_protect
    );


}

static uint32_t doa3_vblank_event_va(void)
{
#if defined(DOA3_XBE_ID_USA)
    return 0x001C2CF0u;
#elif defined(DOA3_D3D_PDEVICE_VA)
    uint32_t dev = BRIDGE_MEM32(DOA3_D3D_PDEVICE_VA);
    return dev ? dev + DOA3_D3D_VBLANK_EVENT_OFS : 0;
#else
    return 0;
#endif
}

static uint32_t doa3_vblank_count_va(void)
{
#if defined(DOA3_XBE_ID_USA)
    return 0x001C2B08u + 0x820u;
#elif defined(DOA3_D3D_PDEVICE_VA) && defined(DOA3_D3D_VBLANK_COUNT_OFS)
    uint32_t dev = BRIDGE_MEM32(DOA3_D3D_PDEVICE_VA);
    return dev ? dev + DOA3_D3D_VBLANK_COUNT_OFS : 0;
#else
    return 0;
#endif
}

/* Intentionally narrow 3.1 policy: RAM/heap, captured interrupt queues,
 * guest event/fiber signaling, deterministic clocks and fixed heap queries.
 * Match the actual binding too, so an ordinal remap cannot silently opt in.
 * File IO, host objects, VM protection, thread lifecycle, native fallbacks,
 * unreviewed waits and all other calls remain unsupported during a trial. */
static int kernel_replay_supported(ULONG ordinal,bridge_func_t bridge)
{
#if defined(DOA3_XBE_ID_3_1)
    switch(ordinal){
    case 14:return bridge==kx_ExAllocatePool;
    case 15:return bridge==kx_ExAllocatePoolWithTag;
    case 17:return bridge==kx_ExFreePool;
    case 23:return bridge==kx_ExQueryPoolBlockSize;
    case 107:return bridge==bridge_KeInitializeDpc;
    case 109:return bridge==bridge_KeInitializeInterrupt;
    case 119:return bridge==bridge_KeInsertQueueDpc;
    /* kx_resolve binds these null table entries to the zero-return stub,
     * not to host thread-priority APIs or a null dispatch target. */
    case 124:case 143:return bridge==bridge_generic_stub;
    /* Buffer pages are already resident; this table entry is a no-op. The
     * physical-address bridge only returns the supplied guest value. */
    case 175:return bridge==bridge_generic_stub;
    case 173:return bridge==bridge_MmGetPhysicalAddress && xbox_GetMemorySize()>=8 &&
        g_esp<=xbox_GetMemorySize()-8;
    case 153:{
        if(bridge!=bridge_KeSynchronizeExecution || xbox_GetMemorySize()<0x700 ||
           g_esp<12 || g_esp>xbox_GetMemorySize()-16)return 0;
        uint32_t routine=BRIDGE_MEM32(g_esp+8),context=BRIDGE_MEM32(g_esp+12);
        recomp_func_t expected=NULL;
        /* Only two audited RAM-only DirectSound completion callbacks. */
        if(routine==0x1F3FFA && context && !(context&3) && context<=xbox_GetMemorySize()-0x700)
            expected=sub_001F3FFA;
        if(routine==0x1F8C51 && context && context<=xbox_GetMemorySize()-0x3C)
            expected=sub_001F8C51;
        if(!expected)return 0;
        recomp_func_t actual=recomp_lookup_manual(routine);
        if(!actual)actual=recomp_lookup(routine);
        return actual==expected;
    }
    case 126:return bridge==bridge_KeQueryPerformanceCounter;
    case 127:return bridge==bridge_KeQueryPerformanceFrequency;
    case 128:return bridge==bridge_KeQuerySystemTime;
    case 145:return bridge==bridge_KeSetEvent;
    /* These CS bridges are currently no-ops in kernel_rtl.c. IRQL changes
     * touch only the thread's level and guest mirror; the fight checkpoint
     * refuses recovery until both are back at passive level. */
    case 160:return bridge==bridge_KfRaiseIrql;
    case 161:return bridge==bridge_KfLowerIrql;
    case 277:return bridge==bridge_RtlEnterCriticalSection;
    case 294:return bridge==bridge_RtlLeaveCriticalSection;
    /* The port's worker-side object reference writes a null object, with no
     * host object/refcount. Coroutine calls also yield inside the bridge and
     * remain excluded. Check arguments before touching guest memory. */
    /* rollback.120: and a converted task's step within its budget, where
     * the bridge does not yield (xbox_fiber_task_step_budget_left) */
    case 246:{
        extern int xbox_fiber_task_step_budget_left(void);
        if(bridge!=bridge_ObReferenceObjectByHandle ||
           (xbox_fiber_is_coroutine() && !xbox_fiber_task_step_budget_left()) ||
           xbox_GetMemorySize()<16 || g_esp>xbox_GetMemorySize()-16)return 0;
        uint32_t out=BRIDGE_MEM32(g_esp+12);
        return !out || (!(out&3) && out<=xbox_GetMemorySize()-4);
    }
    case 250:return bridge==bridge_ObfDereferenceObject;
    case 224:case 231:{
        if(bridge!=(ordinal==224 ? bridge_NtResumeThread:bridge_NtSuspendThread) ||
           xbox_GetMemorySize()<12 || g_esp>xbox_GetMemorySize()-12)return 0;
        uint32_t out=BRIDGE_MEM32(g_esp+8);
        if(out && ((out&3) || out>xbox_GetMemorySize()-4))return 0;
        return xbox_fiber_replay_thread_allowed(BRIDGE_MEM32(g_esp+4),ordinal==224);
    }
    /* Only the null-object wait produced by the reference stub. Real events
     * (including vblank), blocking and timed scheduling remain unadmitted. */
    case 159:{
        if(bridge!=bridge_KeWaitForSingleObject || xbox_GetMemorySize()<24 ||
           g_esp>xbox_GetMemorySize()-24 || BRIDGE_MEM32(g_esp+4))return 0;
        uint32_t timeout=BRIDGE_MEM32(g_esp+20);
        return !timeout || timeout<=xbox_GetMemorySize()-8;
    }
    case 179:return bridge==kx_MmQueryAddressProtect;
    case 180:return bridge==kx_MmQueryAllocationSize;
    /* doa3.1-rollback.8: music streaming inside a window. With the vblank
     * workers paced at one server tick per frame, bgm.afs reads now land
     * inside rollback windows. A read of a pinned read-only game file is
     * replayable: the stream-file part restores every cursor, the read's
     * bytes depend only on file and offset, and its completion goes through
     * the checkpointed APC queue. Refused for writable or untracked handles,
     * guest ranges outside RAM, or completion routines with no translation. */
    /* rollback.108: also with the full file snapshot (netplay's full
     * binding, g_xbox_replay_full_files): every file's position and the
     * completion queue are saved and restored with each frame, and a
     * read-only game file reads the same bytes at the same offset. */
    case 219:{
        uint32_t mem=xbox_GetMemorySize();
        int pinned=s_stream_files && s_stream_clock_epoch==xbox_det_epoch() && stream_directory_guard_valid();
        if(bridge!=bridge_NtReadFile || !(pinned || g_xbox_replay_full_files) || !g_xbox_det_active || s_fh_untracked ||
           s_apc_queue.tainted || mem<64 || g_esp>mem-36)return 0;
        uint32_t gh=BRIDGE_MEM32(g_esp+4),apc=BRIDGE_MEM32(g_esp+12),ctx=BRIDGE_MEM32(g_esp+16),
            iosb=BRIDGE_MEM32(g_esp+20),buf=BRIDGE_MEM32(g_esp+24),len=BRIDGE_MEM32(g_esp+28),
            off=BRIDGE_MEM32(g_esp+32),i=(gh&0x00FFFFFFu)/4u;
        if(!iosb || iosb>mem-8 || !buf || len>mem || buf>mem-len || (off && off>mem-8))return 0;
        if(apc && ctx && !recomp_lookup_manual(ctx) && !recomp_lookup(ctx))return 0;
        /* 2.0.1.11: a memory file's read (its position is in the full file
         * snapshot; a closed one only writes the status) */
        if((gh&0xFF000000u)==XVF_TAG)return g_xbox_replay_full_files && !(gh&3u) && xvf_index(gh)!=-1;
        if((gh&0xFF000000u)!=XFH_TAG || (gh&3u) || i>=s_fh_next || !s_fh[i] || s_fh_mutable[i] || s_fh_write[i])return 0;
        return 1;
    }
    /* 2.0.1.11: the calls of a costume loaded during a netplay fight
     * (Survival's next opponent jumping in), with netplay's full file
     * snapshot, which keeps every guest file id (path, open or closed,
     * position) and the memory files, and on a rollback closes what was
     * opened since and reopens by path what was closed since. Before, each
     * such frame could not be resimulated: every prediction was settled
     * there and the lockstep warm-up followed. */
    case 289:return bridge==bridge_RtlInitAnsiString;   /* writes the guest string header only */
    case 187:{
        uint32_t mem=(uint32_t)xbox_GetMemorySize(),gh,i;
        if(bridge!=bridge_NtClose || !g_xbox_replay_full_files || !g_xbox_det_active || s_fh_untracked ||
           mem<16 || g_esp>mem-8)return 0;
        gh=BRIDGE_MEM32(g_esp+4);i=(gh&0x00FFFFFFu)/4u;
        if(gh&3u)return 0;
        if((gh&0xFF000000u)==XVF_TAG)return 1;
        if((gh&0xFF000000u)!=XFH_TAG || i>=s_fh_next || s_fh_write[i] || s_fh_mutable[i])return 0;
        /* a folder with a listing in progress keeps state a reopen loses */
        if(s_fh[i])for(unsigned k=0;k<QDIR_MAX_ENUM;++k)if(s_qdir_enum[k].find && s_qdir_enum[k].dir==s_fh[i])return 0;
        return 1;
    }
    case 190:case 202:{
        uint32_t mem=(uint32_t)xbox_GetMemorySize(),hva,access,obj,ios,astr,buf,vsize=0;uint16_t len;
        const char *path;
        if(bridge!=(ordinal==190 ? bridge_NtCreateFile:bridge_NtOpenFile) || !g_xbox_replay_full_files ||
           !g_xbox_det_active || s_fh_untracked || s_fh_next+1>=XFH_MAX || mem<64 || g_esp>mem-40)return 0;
        hva=BRIDGE_MEM32(g_esp+4);access=BRIDGE_MEM32(g_esp+8);obj=BRIDGE_MEM32(g_esp+12);ios=BRIDGE_MEM32(g_esp+16);
        if(access&(0x40000000u|0x10000000u|0x00000002u|0x00000004u|0x00000100u|0x00010000u))return 0;   /* read only */
        if(ordinal==190 && BRIDGE_MEM32(g_esp+32)!=1u)return 0;   /* FILE_OPEN only: nothing is created */
        if(!hva || hva>mem-4 || (ios && ios>mem-8) || !obj || obj>mem-12)return 0;
        astr=BRIDGE_MEM32(obj+4);
        if(!astr || astr>mem-8)return 0;
        buf=BRIDGE_MEM32(astr+4);len=BRIDGE_MEM16(astr);
        if(!buf || len>=MAX_PATH || buf>mem-len)return 0;
        path=bridge_get_xbox_path(obj);
        if(!path)return 0;
        if(xvf_lookup(path,&vsize))return s_vf_next<XVF_MAX;   /* the snapshot holds ids below XVF_MAX */
        return 1;
    }
    case 207:{
        uint32_t mem=(uint32_t)xbox_GetMemorySize(),gh,ios,info,len,fn,restart,vsize=0;
        if(bridge!=bridge_NtQueryDirectoryFile || !g_xbox_replay_full_files || !g_xbox_det_active || s_fh_untracked ||
           mem<64 || g_esp>mem-44)return 0;
        gh=BRIDGE_MEM32(g_esp+4);ios=BRIDGE_MEM32(g_esp+20);info=BRIDGE_MEM32(g_esp+24);len=BRIDGE_MEM32(g_esp+28);
        fn=BRIDGE_MEM32(g_esp+36);restart=BRIDGE_MEM32(g_esp+40);   /* as the bridge reads it */
        if((gh&0xFF000000u)!=XFH_TAG || (gh&3u) || (gh&0x00FFFFFFu)/4u>=s_fh_next)return 0;
        if(!info || len<64 || len>mem || info>mem-len || (ios && ios>mem-8))return 0;
        if(fn){   /* only a memory file's own name: the provider answers */
            char mask[MAX_PATH];uint16_t l;uint32_t b;
            if(fn>mem-8)return 0;
            l=BRIDGE_MEM16(fn);b=BRIDGE_MEM32(fn+4);
            if(!b || !l || l>=MAX_PATH || b>mem-l)return 0;
            memcpy(mask,XBOX_TO_NATIVE(b),l);mask[l]=0;
            return mask[0]=='@' && !strpbrk(mask,"*?") && xvf_lookup(mask,&vsize)!=NULL;
        }
        if(restart)return 0;
        for(unsigned k=0;k<XVF_DIRS;++k)if(s_vf_dir[k]==gh)return 1;   /* the end of that listing */
        return 0;
    }
    /* SleepEx: under the controlled clock it only yields to the scheduler
     * (no host time) and delivers the checkpointed completion queue. */
    case 99:return bridge==bridge_KeDelayExecutionThread && g_xbox_det_active && !s_apc_queue.tainted;
    default:return 0;
    }
#else
    (void)ordinal;(void)bridge;return 0;
#endif
}
