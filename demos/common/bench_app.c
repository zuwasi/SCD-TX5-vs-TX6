/*
 * Portable ThreadX RISC-V Micro-Benchmark (0 ThreadX version #ifdefs)
 *
 * Compiles and runs unchanged on:
 *   1. Express Logic ThreadX 5.7        (RV32IMAC soft-float)
 *   2. Eclipse ThreadX 6.5.2            (RV32IMAC soft-float)
 *   3. Eclipse ThreadX 6.5.2 RV64 + FPU (RV64IMAFDC hard-float lp64d)
 *
 * Measures deterministic retired RISC-V instructions via the minstret CSR:
 *   - Cooperative context switch (tx_thread_relinquish)
 *   - Preemptive context switch round-trip (semaphore wake + return)
 *   - Mutex lock/unlock pair (with priority inheritance enabled)
 *   - Message queue send/receive pair (4-word message)
 *   - IEEE-754 double 2nd-order IIR biquad DSP filter (500 samples)
 */

#include <stdint.h>
#include "tx_api.h"
#include "platform.h"

#define BENCH_STACK_WORDS   1024U
#define BENCH_ITERS         1000U
#define DSP_SAMPLES         500U
#define QUEUE_MSG_WORDS     4U
#define QUEUE_STORAGE_WORDS 32U

static TX_THREAD    master_thread;
static TX_THREAD    coop_peer_thread;
static TX_THREAD    preempt_hi_thread;

static ULONG        master_stack[BENCH_STACK_WORDS];
static ULONG        coop_peer_stack[BENCH_STACK_WORDS];
static ULONG        preempt_hi_stack[BENCH_STACK_WORDS];

static TX_SEMAPHORE coop_start_sem;
static TX_SEMAPHORE coop_done_sem;
static TX_SEMAPHORE preempt_go_sem;
static TX_SEMAPHORE preempt_done_sem;
static TX_MUTEX     bench_mutex;
static TX_QUEUE     bench_queue;
static ULONG        queue_storage[QUEUE_STORAGE_WORDS];

static volatile uint32_t g_coop_count    = 0U;
static volatile uint32_t g_preempt_count = 0U;
static volatile double   g_dsp_sink      = 0.0;

static inline uint64_t read_minstret(void)
{
#if __riscv_xlen == 64
    uint64_t val;
    __asm__ volatile ("csrr %0, minstret" : "=r"(val));
    return val;
#else
    uint32_t hi1, lo, hi2;
    do
    {
        __asm__ volatile ("csrr %0, minstreth" : "=r"(hi1));
        __asm__ volatile ("csrr %0, minstret"  : "=r"(lo));
        __asm__ volatile ("csrr %0, minstreth" : "=r"(hi2));
    } while (hi1 != hi2);
    return ((uint64_t)hi1 << 32) | (uint64_t)lo;
#endif
}

/* Peer thread at priority 10 for cooperative tx_thread_relinquish ping-pong */
static void coop_peer_entry(ULONG arg)
{
    uint32_t i;
    (void)arg;

    tx_semaphore_get(&coop_start_sem, TX_WAIT_FOREVER);
    for (i = 0U; i < (BENCH_ITERS / 2U); i++)
    {
        g_coop_count++;
        tx_thread_relinquish();
    }
    tx_semaphore_put(&coop_done_sem);
}

/* Higher-priority thread (prio 5) woken by prio 10 thread for preemptive switch */
static void preempt_hi_entry(ULONG arg)
{
    uint32_t i;
    (void)arg;

    for (i = 0U; i < BENCH_ITERS; i++)
    {
        tx_semaphore_get(&preempt_go_sem, TX_WAIT_FOREVER);
        g_preempt_count++;
    }
    tx_semaphore_put(&preempt_done_sem);
}

/* Prevent GCC from constant-folding the DSP filter loop */
static __attribute__((noinline)) double run_biquad_dsp(uint32_t samples)
{
    /* Standard 2nd-order Butterworth low-pass IIR biquad coefficients */
    const double b0 =  0.0674552738890719;
    const double b1 =  0.1349105477781438;
    const double b2 =  0.0674552738890719;
    const double a1 = -1.1429805025399011;
    const double a2 =  0.4128015980961888;

    double x1 = 0.0, x2 = 0.0;
    double y1 = 0.0, y2 = 0.0;
    double acc = 0.0;
    uint32_t n;

    for (n = 0U; n < samples; n++)
    {
        /* Deterministic step + alternating ripple input */
        double x = ((n & 3U) == 0U) ? 1.25 : ((n & 1U) ? 0.75 : 1.0);
        double y = (b0 * x) + (b1 * x1) + (b2 * x2) - (a1 * y1) - (a2 * y2);
        x2 = x1;
        x1 = x;
        y2 = y1;
        y1 = y;
        acc += y;
    }
    return acc;
}

static void master_entry(ULONG arg)
{
    uint64_t t0, t1, delta;
    uint32_t i;
    ULONG    msg_tx[QUEUE_MSG_WORDS] = { 0x11U, 0x22U, 0x33U, 0x44U };
    ULONG    msg_rx[QUEUE_MSG_WORDS];
    double   dsp_out;
    uint32_t dsp_scaled;
    uint32_t inst_coop, inst_preempt, inst_mutex, inst_queue, inst_dsp_total, inst_dsp_sample;
    UINT     status;

    (void)arg;

    platform_puts("============================================================");
    platform_print_banner();
#if __riscv_xlen == 64
    platform_puts("Target: QEMU riscv64 virt | ISA: rv64imafdc_zicsr / lp64d (Hard FPU)");
#else
    platform_puts("Target: QEMU riscv32 virt | ISA: rv32imac_zicsr / ilp32 (Soft Float)");
#endif
    platform_puts("Bench:  common/bench_app.c (0 ThreadX version #ifdefs)");
    platform_puts("============================================================");

    /* Align to a fresh hardware tick so each timed loop avoids tick-ISR jitter */
    tx_thread_sleep(1U);

    /* 1. Cooperative context switch (BENCH_ITERS total switches = 500 ping-pong round trips) */
    g_coop_count = 0U;
    tx_thread_sleep(1U);
    tx_semaphore_put(&coop_start_sem);

    t0 = read_minstret();
    for (i = 0U; i < (BENCH_ITERS / 2U); i++)
    {
        tx_thread_relinquish();
    }
    t1 = read_minstret();
    tx_semaphore_get(&coop_done_sem, TX_WAIT_FOREVER);
    delta = t1 - t0;
    inst_coop = (uint32_t)(delta / BENCH_ITERS);

    /* 2. Preemptive context switch round-trip (put -> immediate wake prio 5 -> block -> resume prio 10) */
    tx_thread_sleep(1U);
    g_preempt_count = 0U;
    t0 = read_minstret();
    for (i = 0U; i < BENCH_ITERS; i++)
    {
        tx_semaphore_put(&preempt_go_sem);
    }
    t1 = read_minstret();
    tx_semaphore_get(&preempt_done_sem, TX_WAIT_FOREVER);
    delta = t1 - t0;
    inst_preempt = (uint32_t)(delta / BENCH_ITERS);

    /* 3. Mutex get + put (priority inheritance enabled, uncontended fast path) */
    tx_thread_sleep(1U);
    t0 = read_minstret();
    for (i = 0U; i < BENCH_ITERS; i++)
    {
        status = tx_mutex_get(&bench_mutex, TX_NO_WAIT);
        if (status == TX_SUCCESS)
        {
            tx_mutex_put(&bench_mutex);
        }
    }
    t1 = read_minstret();
    delta = t1 - t0;
    inst_mutex = (uint32_t)(delta / BENCH_ITERS);

    /* 4. Message queue send + receive (4-word payload) */
    tx_thread_sleep(1U);
    t0 = read_minstret();
    for (i = 0U; i < BENCH_ITERS; i++)
    {
        tx_queue_send(&bench_queue, msg_tx, TX_NO_WAIT);
        tx_queue_receive(&bench_queue, msg_rx, TX_NO_WAIT);
    }
    t1 = read_minstret();
    delta = t1 - t0;
    inst_queue = (uint32_t)(delta / BENCH_ITERS);

    /* 5. IEEE-754 double 2nd-order IIR biquad DSP filter (DSP_SAMPLES samples) */
    tx_thread_sleep(1U);
    t0 = read_minstret();
    dsp_out = run_biquad_dsp(DSP_SAMPLES);
    t1 = read_minstret();
    g_dsp_sink = dsp_out;
    delta = t1 - t0;
    inst_dsp_total  = (uint32_t)delta;
    inst_dsp_sample = (uint32_t)(delta / DSP_SAMPLES);
    dsp_scaled      = (uint32_t)(dsp_out * 1000.0);

    platform_print_kv("METRIC_COOP_SWITCH_INST",    inst_coop);
    platform_print_kv("METRIC_PREEMPT_RT_INST",     inst_preempt);
    platform_print_kv("METRIC_MUTEX_PAIR_INST",     inst_mutex);
    platform_print_kv("METRIC_QUEUE_PAIR_INST",     inst_queue);
    platform_print_kv("METRIC_DSP_500_TOTAL_INST",  inst_dsp_total);
    platform_print_kv("METRIC_DSP_PER_SAMPLE_INST", inst_dsp_sample);
    platform_print_kv("CHECK_COOP_PEER_RUNS",       g_coop_count);
    platform_print_kv("CHECK_PREEMPT_HI_RUNS",      g_preempt_count);
    platform_print_kv("CHECK_DSP_RESULT_X1000",     dsp_scaled);
    platform_print_kv("CHECK_PTR_BYTES",            (uint32_t)sizeof(void *));

    if ((g_coop_count == (BENCH_ITERS / 2U)) &&
        (g_preempt_count == BENCH_ITERS) &&
        (inst_coop > 0U) &&
        (inst_dsp_total > 0U))
    {
        platform_puts("RESULT: BENCHMARK PASSED");
        platform_shutdown(0U);
    }
    else
    {
        platform_puts("RESULT: BENCHMARK FAILED");
        platform_shutdown(1U);
    }
}

void tx_application_define(void *first_unused_memory)
{
    (void)first_unused_memory;

    tx_semaphore_create(&coop_start_sem,   "coop_start",   0U);
    tx_semaphore_create(&coop_done_sem,    "coop_done",    0U);
    tx_semaphore_create(&preempt_go_sem,   "preempt_go",   0U);
    tx_semaphore_create(&preempt_done_sem, "preempt_done", 0U);
    tx_mutex_create(&bench_mutex,          "bench_mutex",  TX_INHERIT);
    tx_queue_create(&bench_queue,          "bench_queue",  QUEUE_MSG_WORDS,
                    queue_storage, sizeof(queue_storage));

    tx_thread_create(&master_thread, "bench_master",
                     master_entry, 0U,
                     master_stack, sizeof(master_stack),
                     10U, 10U, TX_NO_TIME_SLICE, TX_AUTO_START);

    tx_thread_create(&coop_peer_thread, "bench_coop_peer",
                     coop_peer_entry, 0U,
                     coop_peer_stack, sizeof(coop_peer_stack),
                     10U, 10U, TX_NO_TIME_SLICE, TX_AUTO_START);

    tx_thread_create(&preempt_hi_thread, "bench_preempt_hi",
                     preempt_hi_entry, 0U,
                     preempt_hi_stack, sizeof(preempt_hi_stack),
                     5U, 5U, TX_NO_TIME_SLICE, TX_AUTO_START);
}
