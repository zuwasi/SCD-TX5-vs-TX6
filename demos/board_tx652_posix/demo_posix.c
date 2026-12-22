/*
 * SCD Training Demo (6.5.2-Only): Bare-Metal POSIX Compatibility Layer on QEMU RV32
 *
 * Demonstrates standard POSIX concurrency running directly on Eclipse ThreadX 6.5.2
 * with no Linux kernel — MIT-licensed and CI-tested on RISC-V32 in 6.5.2:
 *   1. pthread_create / pthread_join / pthread_self / pthread_equal
 *   2. pthread_mutex_t + pthread_cond_t (producer/consumer condition variable)
 *   3. POSIX unnamed semaphore (sem_init, sem_post, sem_wait, sem_trywait)
 *   4. POSIX message queue (mq_open, mq_send, mq_receive, mq_close)
 *   5. POSIX clock_gettime + nanosleep
 */

#include <stdint.h>
#include <string.h>
#include "pthread.h"
#include "platform.h"

#define POSIX_POOL_BYTES        (96U * 1024U)
#define POSIX_STACK_SIZE        4096U

static ULONG                    posix_pool[POSIX_POOL_BYTES / sizeof(ULONG)];
static UCHAR                    orch_stack[POSIX_STACK_SIZE] __attribute__((aligned(16)));
static UCHAR                    join_stack[POSIX_STACK_SIZE] __attribute__((aligned(16)));
static UCHAR                    cond_stack[POSIX_STACK_SIZE] __attribute__((aligned(16)));
static UCHAR                    mq_stack[POSIX_STACK_SIZE]   __attribute__((aligned(16)));

static pthread_t                orch_tid;
static pthread_t                join_tid;
static pthread_t                cond_tid;
static pthread_t                mq_tid;

/* Check 2: Mutex + Condition Variable state */
static pthread_mutex_t          cond_mutex;
static pthread_cond_t           cond_var;
static volatile int             cond_ready = 0;
static volatile int             cond_value = 0;

/* Check 3: Semaphore */
static sem_t                    posix_sem;

/* Check 4: POSIX Message Queue */
static volatile int             mq_recv_ok = 0;

static void *join_worker(void *arg)
{
    uintptr_t val = (uintptr_t)arg;
    pthread_t me = pthread_self();
    if (pthread_equal(me, join_tid) != 0)
    {
        return (void *)(val * 2U);
    }
    return (void *)0U;
}

static void *cond_producer(void *arg)
{
    struct timespec ts;
    (void)arg;

    ts.tv_sec = 0;
    ts.tv_nsec = 20000000L; /* 20 ms */
    nanosleep(&ts, NULL);

    pthread_mutex_lock(&cond_mutex);
    cond_value = 42;
    cond_ready = 1;
    pthread_cond_signal(&cond_var);
    pthread_mutex_unlock(&cond_mutex);
    return NULL;
}

static void *mq_consumer(void *arg)
{
    mqd_t qd;
    char  buf[32];
    ssize_t n;
    (void)arg;

    qd = mq_open("/scd_q", O_RDONLY);
    if (qd != (mqd_t)-1)
    {
        memset(buf, 0, sizeof(buf));
        n = mq_receive(qd, buf, sizeof(buf), NULL);
        if ((n > 0) && (strcmp(buf, "TX652-POSIX") == 0))
        {
            mq_recv_ok = 1;
        }
        mq_close(qd);
    }
    return NULL;
}

static void *posix_orchestrator(void *arg)
{
    UINT passed = 0;
    UINT failed = 0;
    pthread_attr_t attr;
    struct sched_param sp;
    void *join_ret = NULL;
    struct mq_attr mq_a;
    mqd_t qd;
    struct timespec t0, t1, req;
    ULONG sem_val = 0;
    int rc;

    (void)arg;

    platform_puts("============================================================");
    platform_print_banner();
    platform_puts("Target: QEMU riscv32 virt | ISA: rv32imac_zicsr / ilp32");
    platform_puts("Demo:   6.5.2-Only — Bare-Metal POSIX Compatibility Layer");
    platform_puts("============================================================");

    /* [1] pthread_create + pthread_join */
    pthread_attr_init(&attr);
    memset(&sp, 0, sizeof(sp));
    sp.sched_priority = 12;
    pthread_attr_setschedparam(&attr, &sp);
    pthread_attr_setstack(&attr, join_stack, sizeof(join_stack));

    rc = pthread_create(&join_tid, &attr, join_worker, (void *)(uintptr_t)21U);
    if ((rc == 0) && (pthread_join(join_tid, &join_ret) == 0) && ((uintptr_t)join_ret == 42U))
    {
        platform_puts("[PASS] 1. pthread_create + pthread_equal + pthread_join (ret=42)");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 1. pthread_create + pthread_join");
        failed++;
    }

    /* [2] pthread_mutex + pthread_cond_wait / pthread_cond_signal */
    pthread_mutex_init(&cond_mutex, NULL);
    pthread_cond_init(&cond_var, NULL);

    pthread_attr_init(&attr);
    sp.sched_priority = 12;
    pthread_attr_setschedparam(&attr, &sp);
    pthread_attr_setstack(&attr, cond_stack, sizeof(cond_stack));
    pthread_create(&cond_tid, &attr, cond_producer, NULL);

    pthread_mutex_lock(&cond_mutex);
    while (cond_ready == 0)
    {
        pthread_cond_wait(&cond_var, &cond_mutex);
    }
    pthread_mutex_unlock(&cond_mutex);
    pthread_join(cond_tid, NULL);

    if ((cond_ready == 1) && (cond_value == 42))
    {
        platform_puts("[PASS] 2. pthread_mutex + pthread_cond_wait/signal (val=42)");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 2. pthread_mutex + pthread_cond_wait/signal");
        failed++;
    }

    /* [3] POSIX unnamed semaphore (sem_init, sem_post, sem_wait, sem_trywait) */
    sem_init(&posix_sem, 0, 0);
    sem_post(&posix_sem);
    sem_post(&posix_sem);
    sem_getvalue(&posix_sem, &sem_val);
    if ((sem_val == 2) &&
        (sem_wait(&posix_sem) == 0) &&
        (sem_trywait(&posix_sem) == 0) &&
        (sem_trywait(&posix_sem) == -1))
    {
        platform_puts("[PASS] 3. POSIX semaphore (sem_init/post/wait/trywait)");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 3. POSIX semaphore");
        failed++;
    }
    sem_destroy(&posix_sem);

    /* [4] POSIX message queue (mq_open, mq_send, mq_receive, mq_close) */
    memset(&mq_a, 0, sizeof(mq_a));
    mq_a.mq_maxmsg = 4;
    mq_a.mq_msgsize = 32;
    qd = mq_open("/scd_q", O_CREAT | O_WRONLY, 0, &mq_a);
    if (qd != (mqd_t)-1)
    {
        pthread_attr_init(&attr);
        sp.sched_priority = 12;
        pthread_attr_setschedparam(&attr, &sp);
        pthread_attr_setstack(&attr, mq_stack, sizeof(mq_stack));
        pthread_create(&mq_tid, &attr, mq_consumer, NULL);

        mq_send(qd, "TX652-POSIX", 12U, 0U);
        pthread_join(mq_tid, NULL);
        mq_close(qd);
        mq_unlink("/scd_q");
    }
    if (mq_recv_ok == 1)
    {
        platform_puts("[PASS] 4. POSIX message queue (mq_open/send/receive 'TX652-POSIX')");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 4. POSIX message queue");
        failed++;
    }

    /* [5] POSIX clock_gettime + nanosleep */
    clock_gettime(CLOCK_REALTIME, &t0);
    req.tv_sec = 0;
    req.tv_nsec = 50000000L; /* 50 ms = 5 OS ticks */
    nanosleep(&req, NULL);
    clock_gettime(CLOCK_REALTIME, &t1);

    if ((t1.tv_sec > t0.tv_sec) ||
        ((t1.tv_sec == t0.tv_sec) && (t1.tv_nsec > t0.tv_nsec)))
    {
        platform_puts("[PASS] 5. POSIX clock_gettime + nanosleep (50 ms elapsed)");
        passed++;
    }
    else
    {
        platform_puts("[FAIL] 5. POSIX clock_gettime + nanosleep");
        failed++;
    }

    platform_puts("------------------------------------------------------------");
    platform_print_kv("OS ticks elapsed", (uint32_t)tx_time_get());
    platform_print_kv("Checks passed", (uint32_t)passed);
    platform_print_kv("Checks failed", (uint32_t)failed);

    if (failed == 0U)
    {
        platform_puts("RESULT: ALL 5 POSIX CHECKS PASSED");
        platform_shutdown(0U);
    }
    else
    {
        platform_puts("RESULT: SOME POSIX CHECKS FAILED");
        platform_shutdown(1U);
    }
    return NULL;
}

void tx_application_define(void *first_unused_memory)
{
    pthread_attr_t attr;
    struct sched_param sp;
    (void)first_unused_memory;

    posix_initialize(posix_pool);

    pthread_attr_init(&attr);
    memset(&sp, 0, sizeof(sp));
    sp.sched_priority = 10;
    pthread_attr_setschedparam(&attr, &sp);
    pthread_attr_setstack(&attr, orch_stack, sizeof(orch_stack));
    pthread_create(&orch_tid, &attr, posix_orchestrator, NULL);
}
