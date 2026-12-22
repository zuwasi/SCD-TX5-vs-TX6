/*
 * SCD Training Demo: Shared ThreadX Application (0 version #ifdefs)
 *
 * This exact file compiles and executes unchanged on:
 *   - Express Logic ThreadX 5.7  (QEMU riscv32 virt, GCC rv32ima_zicsr/ilp32)
 *   - Eclipse ThreadX 6.5.2      (QEMU riscv32 virt, GCC rv32ima_zicsr/ilp32)
 *
 * Exercises 7 core ThreadX capabilities:
 *   1. Priority scheduling & CLINT hardware timer ticks
 *   2. Preemption-Threshold (Slide 7)
 *   3. Mutex with Priority Inheritance (TX_INHERIT)
 *   4. Message Queue (FIFO producer/consumer)
 *   5. Counting Semaphore
 *   6. Event Flags (TX_AND_CLEAR)
 *   7. Byte Pool, Block Pool & periodic Application Timer
 */

#include "tx_api.h"
#include "platform.h"

#define DEMO_BYTE_POOL_SIZE     (24U * 1024U)
#define DEMO_STACK_SIZE         2048U
#define DEMO_QUEUE_MSG_WORDS    4U
#define DEMO_QUEUE_CAPACITY     8U
#define DEMO_BLOCK_SIZE         32U
#define DEMO_BLOCK_COUNT        8U

/* Static ThreadX control blocks */
static TX_BYTE_POOL         demo_byte_pool;
static TX_BLOCK_POOL        demo_block_pool;
static TX_QUEUE             demo_queue;
static TX_SEMAPHORE         demo_sem;
static TX_MUTEX             demo_mutex;
static TX_EVENT_FLAGS_GROUP demo_events;
static TX_TIMER             demo_timer;

static TX_THREAD            orchestrator_thread;
static TX_THREAD            pt_owner_thread;
static TX_THREAD            pt_blocked_thread;
static TX_THREAD            pt_urgent_thread;
static TX_THREAD            pi_low_thread;
static TX_THREAD            pi_med_thread;
static TX_THREAD            pi_high_thread;
static TX_THREAD            queue_consumer_thread;
static TX_THREAD            event_waiter_thread;

/* Dedicated pool storage */
static UCHAR                byte_pool_memory[DEMO_BYTE_POOL_SIZE];
static UCHAR                block_pool_memory[DEMO_BLOCK_COUNT * (DEMO_BLOCK_SIZE + sizeof(VOID *))];
static ULONG                queue_storage[DEMO_QUEUE_CAPACITY * DEMO_QUEUE_MSG_WORDS];

/* Verification counters and state */
static volatile ULONG       timer_ticks_fired = 0;

/* Check 2: Preemption-Threshold trace (expected order: 1, 2, 3, 4) */
static volatile ULONG       pt_trace[4];
static volatile ULONG       pt_trace_idx = 0;
static volatile ULONG       pt_done = 0;

/* Check 3: Priority Inheritance trace (expected order: 1, 2, 3, 4)
 *   1 = pi_low (prio 12, boosted to 3) keeps running past pi_med (prio 7)
 *   2 = pi_high (prio 3) acquires mutex immediately on release
 *   3 = pi_med (prio 7) runs next (higher than pi_low's restored prio 12)
 *   4 = pi_low finishes at restored prio 12 */
static volatile ULONG       pi_trace[4];
static volatile ULONG       pi_trace_idx = 0;
static volatile ULONG       pi_done = 0;

/* Check 4: Queue consumer results */
static volatile ULONG       queue_msgs_received = 0;
static volatile ULONG       queue_checksum = 0;

/* Check 6: Event flags waiter */
static volatile ULONG       events_woke = 0;
static volatile ULONG       events_captured = 0;

static void record_pt_step(ULONG step)
{
    if (pt_trace_idx < 4U)
    {
        pt_trace[pt_trace_idx++] = step;
    }
}

/* Periodic application timer callback (every 2 OS ticks) */
static void demo_timer_callback(ULONG id)
{
    (void)id;
    timer_ticks_fired++;
}

/* --- Check 2 threads: Preemption-Threshold ---
 * pt_owner runs at priority 8 with preempt-threshold 4.
 * It resumes pt_blocked (priority 6: > threshold 4 -> MUST NOT preempt owner)
 * and pt_urgent (priority 2: < threshold 4 -> MUST preempt owner immediately). */
static void pt_urgent_entry(ULONG input)
{
    (void)input;
    record_pt_step(2U); /* Preempted pt_owner immediately (prio 2 < threshold 4) */
}

static void pt_blocked_entry(ULONG input)
{
    (void)input;
    record_pt_step(4U); /* Only runs AFTER pt_owner finishes (prio 6 >= threshold 4) */
    pt_done = 1U;
}

static void pt_owner_entry(ULONG input)
{
    (void)input;
    record_pt_step(1U);

    /* Make priority-6 thread ready: blocked from preempting by threshold 4 */
    tx_thread_resume(&pt_blocked_thread);

    /* Make priority-2 thread ready: allowed to preempt (2 < 4) */
    tx_thread_resume(&pt_urgent_thread);

    /* Resume here AFTER pt_urgent completes, still BEFORE pt_blocked runs */
    record_pt_step(3U);
}

static void record_pi_step(ULONG step)
{
    if (pi_trace_idx < 4U)
    {
        pi_trace[pi_trace_idx++] = step;
    }
}

/* --- Check 3 threads: Mutex with Priority Inheritance (no priority inversion) --- */
static void pi_low_entry(ULONG input)
{
    (void)input;

    tx_mutex_get(&demo_mutex, TX_WAIT_FOREVER);

    /* Wake pi_high (prio 3): it preempts, blocks on demo_mutex, and boosts pi_low -> prio 3 */
    tx_thread_resume(&pi_high_thread);

    /* Wake pi_med (prio 7): because pi_low inherited prio 3, pi_med MUST NOT preempt pi_low */
    tx_thread_resume(&pi_med_thread);

    /* Record step 1 BEFORE releasing mutex (proves pi_med did not preempt boosted pi_low) */
    record_pi_step(1U);

    /* Release mutex: pi_low drops back to prio 12; pi_high (3) runs, then pi_med (7) runs */
    tx_mutex_put(&demo_mutex);

    /* Runs last once pi_high and pi_med have finished */
    record_pi_step(4U);
    pi_done = 1U;
}

static void pi_med_entry(ULONG input)
{
    (void)input;
    record_pi_step(3U);
}

static void pi_high_entry(ULONG input)
{
    (void)input;
    if (tx_mutex_get(&demo_mutex, TX_WAIT_FOREVER) == TX_SUCCESS)
    {
        record_pi_step(2U);
        tx_mutex_put(&demo_mutex);
    }
}

/* --- Check 4 thread: Message Queue Consumer --- */
static void queue_consumer_entry(ULONG input)
{
    ULONG msg[DEMO_QUEUE_MSG_WORDS];
    UINT  i;
    (void)input;

    for (i = 0; i < DEMO_QUEUE_CAPACITY; i++)
    {
        if (tx_queue_receive(&demo_queue, msg, TX_WAIT_FOREVER) == TX_SUCCESS)
        {
            queue_msgs_received++;
            queue_checksum += msg[0] + msg[1] + msg[2] + msg[3];
        }
    }
}

/* --- Check 6 thread: Event Flags Waiter --- */
static void event_waiter_entry(ULONG input)
{
    ULONG actual = 0;
    (void)input;

    if (tx_event_flags_get(&demo_events, 0x03UL, TX_AND_CLEAR,
                           &actual, TX_WAIT_FOREVER) == TX_SUCCESS)
    {
        events_captured = actual;
        events_woke = 1U;
    }
}

/* --- Main Orchestrator Thread --- */
static void orchestrator_entry(ULONG input)
{
    UINT  passed = 0;
    UINT  failed = 0;
    ULONG start_tick;
    ULONG end_tick;
    UINT  i;
    ULONG msg[DEMO_QUEUE_MSG_WORDS];
    VOID *byte_ptr = TX_NULL;
    VOID *blk_ptr  = TX_NULL;
    ULONG rem_flags = 0;
    UINT  status;

    (void)input;

    platform_puts("============================================================");
    platform_print_banner();
    platform_puts("Target: QEMU riscv32 virt | ISA: rv32imac_zicsr / ilp32");
    platform_puts("App:    common/demo_app.c (0 version #ifdefs)");
    platform_puts("============================================================");

    /* [1] Timer tick & sleep check */
    start_tick = tx_time_get();
    tx_thread_sleep(5U);
    end_tick = tx_time_get();
    if ((end_tick - start_tick) >= 5U)
    {
        platform_puts("[PASS] 1. Hardware timer tick & tx_thread_sleep");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 1. Hardware timer tick & tx_thread_sleep");
        failed++;
    }

    /* [2] Preemption-Threshold check (Slide 7) */
    tx_thread_resume(&pt_owner_thread);
    for (i = 0; (i < 50U) && (pt_done == 0U); i++)
    {
        tx_thread_sleep(1U);
    }
    if ((pt_done == 1U) && (pt_trace_idx == 4U) &&
        (pt_trace[0] == 1U) && (pt_trace[1] == 2U) &&
        (pt_trace[2] == 3U) && (pt_trace[3] == 4U))
    {
        platform_puts("[PASS] 2. Preemption-Threshold (prio 8 / thresh 4 blocked prio 6, allowed prio 2)");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 2. Preemption-Threshold");
        failed++;
    }

    /* [3] Mutex with Priority Inheritance */
    tx_thread_resume(&pi_low_thread);
    for (i = 0; (i < 50U) && (pi_done == 0U); i++)
    {
        tx_thread_sleep(1U);
    }
    if ((pi_done == 1U) && (pi_trace_idx == 4U) &&
        (pi_trace[0] == 1U) && (pi_trace[1] == 2U) &&
        (pi_trace[2] == 3U) && (pi_trace[3] == 4U))
    {
        platform_puts("[PASS] 3. Mutex priority inheritance (prio 12 boosted to 3 past prio 7, restored to 12)");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 3. Mutex priority inheritance");
        failed++;
    }

    /* [4] Message Queue producer/consumer */
    for (i = 0; i < DEMO_QUEUE_CAPACITY; i++)
    {
        msg[0] = i + 1U;
        msg[1] = (i + 1U) * 10U;
        msg[2] = (i + 1U) * 100U;
        msg[3] = 0x5AU;
        tx_queue_send(&demo_queue, msg, TX_WAIT_FOREVER);
    }
    for (i = 0; (i < 50U) && (queue_msgs_received < DEMO_QUEUE_CAPACITY); i++)
    {
        tx_thread_sleep(1U);
    }
    /* Expected checksum: sum_{k=1..8} (k + 10k + 100k + 90) = 111*36 + 720 = 4716 */
    if ((queue_msgs_received == DEMO_QUEUE_CAPACITY) && (queue_checksum == 4716U))
    {
        platform_puts("[PASS] 4. Message queue (8x 4-word msgs, checksum=4716)");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 4. Message queue");
        failed++;
    }

    /* [5] Counting Semaphore */
    for (i = 0; i < 5U; i++)
    {
        tx_semaphore_put(&demo_sem);
    }
    status = TX_SUCCESS;
    for (i = 0; i < 5U; i++)
    {
        if (tx_semaphore_get(&demo_sem, TX_NO_WAIT) != TX_SUCCESS)
        {
            status = TX_NOT_AVAILABLE;
        }
    }
    if ((status == TX_SUCCESS) &&
        (tx_semaphore_get(&demo_sem, TX_NO_WAIT) == TX_NO_INSTANCE))
    {
        platform_puts("[PASS] 5. Counting semaphore (5 puts/gets + empty TX_NO_INSTANCE)");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 5. Counting semaphore");
        failed++;
    }

    /* [6] Event Flags (TX_AND_CLEAR) */
    tx_event_flags_set(&demo_events, 0x01UL, TX_OR);
    tx_thread_sleep(2U);
    if (events_woke == 0U)
    {
        tx_event_flags_set(&demo_events, 0x02UL, TX_OR);
        for (i = 0; (i < 30U) && (events_woke == 0U); i++)
        {
            tx_thread_sleep(1U);
        }
    }
    status = tx_event_flags_get(&demo_events, 0x03UL, TX_OR, &rem_flags, TX_NO_WAIT);
    if ((events_woke == 1U) && (events_captured == 0x03UL) && (status == TX_NO_EVENTS))
    {
        platform_puts("[PASS] 6. Event flags (TX_AND_CLEAR waited for 0x01|0x02 then cleared)");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 6. Event flags");
        failed++;
    }

    /* [7] Byte Pool, Block Pool & Application Timer */
    tx_thread_sleep(10U); /* Ensure periodic 2-tick timer fires >= 5 times */
    if ((tx_byte_allocate(&demo_byte_pool, &byte_ptr, 256U, TX_NO_WAIT) == TX_SUCCESS) &&
        (tx_block_allocate(&demo_block_pool, &blk_ptr, TX_NO_WAIT) == TX_SUCCESS) &&
        (tx_byte_release(byte_ptr) == TX_SUCCESS) &&
        (tx_block_release(blk_ptr) == TX_SUCCESS) &&
        (timer_ticks_fired >= 5U))
    {
        platform_puts("[PASS] 7. Byte pool, block pool & periodic application timer");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 7. Byte pool, block pool & periodic application timer");
        failed++;
    }

    platform_puts("------------------------------------------------------------");
    platform_print_kv("OS ticks elapsed", (uint32_t)tx_time_get());
    platform_print_kv("App timer callbacks", (uint32_t)timer_ticks_fired);
    platform_print_kv("Checks passed", (uint32_t)passed);
    platform_print_kv("Checks failed", (uint32_t)failed);

    if (failed == 0U)
    {
        platform_puts("RESULT: ALL 7 CHECKS PASSED");
        platform_shutdown(0U);
    }
    else
    {
        platform_puts("RESULT: SOME CHECKS FAILED");
        platform_shutdown(1U);
    }
}

void tx_application_define(void *first_unused_memory)
{
    VOID *stack = TX_NULL;
    (void)first_unused_memory;

    tx_byte_pool_create(&demo_byte_pool, "demo byte pool",
                        byte_pool_memory, DEMO_BYTE_POOL_SIZE);

    tx_block_pool_create(&demo_block_pool, "demo block pool",
                         DEMO_BLOCK_SIZE, block_pool_memory,
                         sizeof(block_pool_memory));

    tx_queue_create(&demo_queue, "demo queue", DEMO_QUEUE_MSG_WORDS,
                    queue_storage, sizeof(queue_storage));

    tx_semaphore_create(&demo_sem, "demo sem", 0U);

    tx_mutex_create(&demo_mutex, "demo mutex", TX_INHERIT);

    tx_event_flags_create(&demo_events, "demo events");

    tx_timer_create(&demo_timer, "demo timer", demo_timer_callback,
                    0U, 2U, 2U, TX_AUTO_ACTIVATE);

    /* Orchestrator (priority 10) */
    tx_byte_allocate(&demo_byte_pool, &stack, DEMO_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&orchestrator_thread, "orchestrator", orchestrator_entry, 0U,
                     stack, DEMO_STACK_SIZE, 10U, 10U, TX_NO_TIME_SLICE, TX_AUTO_START);

    /* Check 2: Preemption-Threshold threads */
    tx_byte_allocate(&demo_byte_pool, &stack, DEMO_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&pt_owner_thread, "pt_owner", pt_owner_entry, 0U,
                     stack, DEMO_STACK_SIZE, 8U, 4U, TX_NO_TIME_SLICE, TX_DONT_START);

    tx_byte_allocate(&demo_byte_pool, &stack, DEMO_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&pt_blocked_thread, "pt_blocked", pt_blocked_entry, 0U,
                     stack, DEMO_STACK_SIZE, 6U, 6U, TX_NO_TIME_SLICE, TX_DONT_START);

    tx_byte_allocate(&demo_byte_pool, &stack, DEMO_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&pt_urgent_thread, "pt_urgent", pt_urgent_entry, 0U,
                     stack, DEMO_STACK_SIZE, 2U, 2U, TX_NO_TIME_SLICE, TX_DONT_START);

    /* Check 3: Priority Inheritance threads */
    tx_byte_allocate(&demo_byte_pool, &stack, DEMO_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&pi_low_thread, "pi_low", pi_low_entry, 0U,
                     stack, DEMO_STACK_SIZE, 12U, 12U, TX_NO_TIME_SLICE, TX_DONT_START);

    tx_byte_allocate(&demo_byte_pool, &stack, DEMO_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&pi_med_thread, "pi_med", pi_med_entry, 0U,
                     stack, DEMO_STACK_SIZE, 7U, 7U, TX_NO_TIME_SLICE, TX_DONT_START);

    tx_byte_allocate(&demo_byte_pool, &stack, DEMO_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&pi_high_thread, "pi_high", pi_high_entry, 0U,
                     stack, DEMO_STACK_SIZE, 3U, 3U, TX_NO_TIME_SLICE, TX_DONT_START);

    /* Check 4: Queue consumer (priority 9, runs as soon as orchestrator sends) */
    tx_byte_allocate(&demo_byte_pool, &stack, DEMO_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&queue_consumer_thread, "q_consumer", queue_consumer_entry, 0U,
                     stack, DEMO_STACK_SIZE, 9U, 9U, TX_NO_TIME_SLICE, TX_AUTO_START);

    /* Check 6: Event flags waiter (priority 9) */
    tx_byte_allocate(&demo_byte_pool, &stack, DEMO_STACK_SIZE, TX_NO_WAIT);
    tx_thread_create(&event_waiter_thread, "ev_waiter", event_waiter_entry, 0U,
                     stack, DEMO_STACK_SIZE, 9U, 9U, TX_NO_TIME_SLICE, TX_AUTO_START);
}
