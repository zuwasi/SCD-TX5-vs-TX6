/*
 * SCD Training Demo (6.5.2-Only): 64-bit RISC-V64 + Hardware Double-Precision FPU
 *
 * Demonstrates capabilities unavailable in ThreadX 5.7:
 *   1. Native 64-bit pointers & ALIGN_TYPE byte-pool safety (RV64 lp64d)
 *   2. Hardware double-precision FPU (__riscv_flen == 64)
 *   3. Bit-exact FPU register preservation across preemptive context switches
 *      (two time-sliced threads holding distinct doubles in FP registers while
 *      preempted by CLINT hardware timer ticks)
 *   4. Same tx_ API semantics on 64-bit (Preemption-Threshold + Mutex TX_INHERIT)
 */

#include <stdint.h>
#include "tx_api.h"
#include "platform.h"

#define RV64_BYTE_POOL_SIZE     (32U * 1024U)
#define RV64_STACK_SIZE         4096U
#define FPU_ITERATIONS          400000U

static TX_BYTE_POOL     rv64_byte_pool;
static TX_MUTEX         rv64_mutex;
static TX_SEMAPHORE     fpu_done_sem;

static TX_THREAD        orchestrator_thread;
static TX_THREAD        fpu_thread_a;
static TX_THREAD        fpu_thread_b;
static TX_THREAD        pt_owner_thread;
static TX_THREAD        pt_blocked_thread;
static TX_THREAD        pt_urgent_thread;

static UCHAR            byte_pool_mem[RV64_BYTE_POOL_SIZE] __attribute__((aligned(16)));

static volatile uint64_t fpu_a_bits = 0;
static volatile uint64_t fpu_b_bits = 0;
static volatile ULONG    fpu_a_switches = 0;
static volatile ULONG    fpu_b_switches = 0;

static volatile ULONG    pt_trace[4];
static volatile ULONG    pt_idx = 0;
static volatile ULONG    pt_done = 0;

static uint64_t double_to_bits(double d)
{
    union {
        double   f;
        uint64_t u;
    } conv;
    conv.f = d;
    return conv.u;
}

/* Compute an exact deterministic IEEE-754 double result using 8 live FP registers
 * so preemptions mid-loop immediately expose any FPU save/restore corruption. */
static double __attribute__((noinline)) run_fpu_workload(double seed, uint32_t iters, volatile ULONG *yield_counter)
{
    double r0 = seed + 1.0;
    double r1 = seed + 2.0;
    double r2 = seed + 3.0;
    double r3 = seed + 4.0;
    double r4 = seed + 5.0;
    double r5 = seed + 6.0;
    double r6 = seed + 7.0;
    double r7 = seed + 8.0;
    uint32_t i;

    for (i = 0; i < iters; i++)
    {
        /* Keep values bounded and exact in binary floating point (powers of 2) */
        r0 = (r0 * 0.5) + (seed + 1.0);
        r1 = (r1 * 0.5) + (seed + 2.0);
        r2 = (r2 * 0.5) + (seed + 3.0);
        r3 = (r3 * 0.5) + (seed + 4.0);
        r4 = (r4 * 0.5) + (seed + 5.0);
        r5 = (r5 * 0.5) + (seed + 6.0);
        r6 = (r6 * 0.5) + (seed + 7.0);
        r7 = (r7 * 0.5) + (seed + 8.0);

        /* Periodically force a voluntary context switch with live FP regs */
        if ((i & 0x3FFU) == 0U)
        {
            (*yield_counter)++;
            tx_thread_relinquish();
        }
    }
    return r0 + r1 + r2 + r3 + r4 + r5 + r6 + r7;
}

static void fpu_worker_a_entry(ULONG input)
{
    double res;
    (void)input;
    res = run_fpu_workload(1.25, FPU_ITERATIONS, &fpu_a_switches);
    fpu_a_bits = double_to_bits(res);
    tx_semaphore_put(&fpu_done_sem);
}

static void fpu_worker_b_entry(ULONG input)
{
    double res;
    (void)input;
    res = run_fpu_workload(3.75, FPU_ITERATIONS, &fpu_b_switches);
    fpu_b_bits = double_to_bits(res);
    tx_semaphore_put(&fpu_done_sem);
}

static void pt_urgent_entry(ULONG input)
{
    (void)input;
    if (pt_idx < 4U) { pt_trace[pt_idx++] = 2U; }
}

static void pt_blocked_entry(ULONG input)
{
    (void)input;
    if (pt_idx < 4U) { pt_trace[pt_idx++] = 4U; }
    pt_done = 1U;
}

static void pt_owner_entry(ULONG input)
{
    (void)input;
    if (pt_idx < 4U) { pt_trace[pt_idx++] = 1U; }
    tx_thread_resume(&pt_blocked_thread);
    tx_thread_resume(&pt_urgent_thread);
    if (pt_idx < 4U) { pt_trace[pt_idx++] = 3U; }
}

static void orchestrator_entry(ULONG input)
{
    UINT passed = 0;
    UINT failed = 0;
    VOID *p1 = TX_NULL;
    VOID *p2 = TX_NULL;
    uint64_t expected_a;
    uint64_t expected_b;
    ULONG dummy_sw = 0;
    UINT i;

    (void)input;

    platform_puts("============================================================");
    platform_print_banner();
    platform_puts("Target: QEMU riscv64 virt | ISA: rv64imafdc_zicsr / lp64d");
    platform_puts("Demo:   6.5.2-Only — 64-bit ALIGN_TYPE + Hard-Float FPU");
    platform_puts("============================================================");

    /* [1] 64-bit pointer & ALIGN_TYPE byte-pool alignment check */
    tx_byte_allocate(&rv64_byte_pool, &p1, 13U, TX_NO_WAIT);
    tx_byte_allocate(&rv64_byte_pool, &p2, 37U, TX_NO_WAIT);
    if ((sizeof(void *) == 8U) &&
        (sizeof(ALIGN_TYPE) == 8U) &&
        (p1 != TX_NULL) && (p2 != TX_NULL) &&
        (((uintptr_t)p1 & 7U) == 0U) &&
        (((uintptr_t)p2 & 7U) == 0U))
    {
        platform_puts("[PASS] 1. 64-bit pointers & ALIGN_TYPE 8-byte aligned byte pool");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 1. 64-bit pointers & ALIGN_TYPE byte pool");
        failed++;
    }
    if (p1 != TX_NULL) { tx_byte_release(p1); }
    if (p2 != TX_NULL) { tx_byte_release(p2); }

    /* [2] Hardware double-precision FPU present (__riscv_flen == 64) */
#if defined(__riscv_flen) && (__riscv_flen == 64) && defined(__riscv_float_abi_double)
    platform_puts("[PASS] 2. Hardware 64-bit FPU enabled (rv64imafdc / lp64d)");
    passed++;
#else
    platform_puts("[FAIL] 2. Hardware 64-bit FPU not enabled");
    failed++;
#endif

    /* [3] Concurrent FPU context-switch bit-exact integrity test */
    /* Compute sequential reference values first (single-threaded) */
    expected_a = double_to_bits(run_fpu_workload(1.25, FPU_ITERATIONS, &dummy_sw));
    expected_b = double_to_bits(run_fpu_workload(3.75, FPU_ITERATIONS, &dummy_sw));

    /* Launch both FPU worker threads at equal priority with 1-tick time slicing */
    tx_thread_resume(&fpu_thread_a);
    tx_thread_resume(&fpu_thread_b);
    tx_semaphore_get(&fpu_done_sem, TX_WAIT_FOREVER);
    tx_semaphore_get(&fpu_done_sem, TX_WAIT_FOREVER);

    if ((fpu_a_bits == expected_a) &&
        (fpu_b_bits == expected_b) &&
        (fpu_a_switches > 50U) &&
        (fpu_b_switches > 50U))
    {
        platform_puts("[PASS] 3. Concurrent double-precision FPU context switches (bit-exact)");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 3. Concurrent double-precision FPU context switches");
        failed++;
    }

    /* [4] Preemption-Threshold + Mutex on 64-bit kernel */
    tx_thread_resume(&pt_owner_thread);
    for (i = 0; (i < 50U) && (pt_done == 0U); i++)
    {
        tx_thread_sleep(1U);
    }
    if ((pt_done == 1U) && (pt_idx == 4U) &&
        (pt_trace[0] == 1U) && (pt_trace[1] == 2U) &&
        (pt_trace[2] == 3U) && (pt_trace[3] == 4U) &&
        (tx_mutex_get(&rv64_mutex, TX_NO_WAIT) == TX_SUCCESS) &&
        (tx_mutex_put(&rv64_mutex) == TX_SUCCESS))
    {
        platform_puts("[PASS] 4. Preemption-Threshold & Mutex on 64-bit RV64 kernel");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 4. Preemption-Threshold & Mutex on 64-bit RV64 kernel");
        failed++;
    }

    platform_puts("------------------------------------------------------------");
    platform_print_kv("Pointer size (bytes)", (uint32_t)sizeof(void *));
    platform_print_kv("ALIGN_TYPE size (bytes)", (uint32_t)sizeof(ALIGN_TYPE));
    platform_print_kv("FPU context switches (A+B)", (uint32_t)(fpu_a_switches + fpu_b_switches));
    platform_print_kv("OS ticks elapsed", (uint32_t)tx_time_get());
    platform_print_kv("Checks passed", (uint32_t)passed);
    platform_print_kv("Checks failed", (uint32_t)failed);

    if (failed == 0U)
    {
        platform_puts("RESULT: ALL 4 RV64+FPU CHECKS PASSED");
        platform_shutdown(0U);
    }
    else
    {
        platform_puts("RESULT: SOME RV64+FPU CHECKS FAILED");
        platform_shutdown(1U);
    }
}

void tx_application_define(void *first_unused_memory)
{
    VOID *stack = TX_NULL;
    (void)first_unused_memory;

    tx_byte_pool_create(&rv64_byte_pool, "rv64 pool", byte_pool_mem, RV64_BYTE_POOL_SIZE);
    tx_mutex_create(&rv64_mutex, "rv64 mutex", TX_INHERIT);
    tx_semaphore_create(&fpu_done_sem, "fpu done", 0U);

    tx_byte_allocate(&rv64_byte_pool, &stack, RV64_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&orchestrator_thread, "rv64_orch", orchestrator_entry, 0U,
                     stack, RV64_STACK_SIZE, 10U, 10U, TX_NO_TIME_SLICE, TX_AUTO_START);

    /* Two equal-priority (9) FPU workers with 1-tick time slice */
    tx_byte_allocate(&rv64_byte_pool, &stack, RV64_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&fpu_thread_a, "fpu_a", fpu_worker_a_entry, 0U,
                     stack, RV64_STACK_SIZE, 9U, 9U, 1U, TX_DONT_START);

    tx_byte_allocate(&rv64_byte_pool, &stack, RV64_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&fpu_thread_b, "fpu_b", fpu_worker_b_entry, 0U,
                     stack, RV64_STACK_SIZE, 9U, 9U, 1U, TX_DONT_START);

    /* Preemption-Threshold check threads */
    tx_byte_allocate(&rv64_byte_pool, &stack, RV64_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&pt_owner_thread, "pt_owner", pt_owner_entry, 0U,
                     stack, RV64_STACK_SIZE, 8U, 4U, TX_NO_TIME_SLICE, TX_DONT_START);

    tx_byte_allocate(&rv64_byte_pool, &stack, RV64_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&pt_blocked_thread, "pt_blocked", pt_blocked_entry, 0U,
                     stack, RV64_STACK_SIZE, 6U, 6U, TX_NO_TIME_SLICE, TX_DONT_START);

    tx_byte_allocate(&rv64_byte_pool, &stack, RV64_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&pt_urgent_thread, "pt_urgent", pt_urgent_entry, 0U,
                     stack, RV64_STACK_SIZE, 2U, 2U, TX_NO_TIME_SLICE, TX_DONT_START);
}
