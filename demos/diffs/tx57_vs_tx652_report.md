# ThreadX 5.7 vs. Eclipse ThreadX 6.5.2: Source & Runtime Comparison

Generated directly from:
- **Baseline (ThreadX 5.7 / RISC-V port G5.8.5.0)**: `C:\Projects\SCD-TX\sources\tx57\x-ware_platform\tx`
- **Target (Eclipse ThreadX `v6.5.2.202603b_rel`)**: `C:\Projects\SCD-TX\sources\tx652`

## 1. Headline Numbers: Same API, Hardened Kernel

| Metric | ThreadX 5.7 | Eclipse ThreadX 6.5.2 | Takeaway |
| --- | ---: | ---: | --- |
| Public `tx_*` API services in `tx_api.h` | 91 | 91 | **0 removed, 0 renamed: 100% source compatible** |
| Portable C kernel `.c` files | 184 | 185 | All 184 filenames preserved; 1 new file (`tx_misra.c`) |
| Kernel `.c` files with code changes (comments stripped) | n/a | 100 / 184 | Bug fixes, 64-bit pointer safety, MISRA C hardening |
| License | Express Logic proprietary | **MIT (Eclipse Foundation)** | Open source, vendor-neutral governance |
| Build system | IDE project (SoftConsole `.cproject`) | **CMake + Ninja** | Reproducible CLI/CI builds + `compile_commands.json` |
| RISC-V ports | Soft-float RV32IMA (M-mode only) | **RV32 + RV64, hard-float, lazy FPU, RVV, QEMU CI** | Spec-compliant `mstatus.MPP`, tested in CI on QEMU |
| Included extras | Core single-core kernel | **SMP, Modules, POSIX & FreeRTOS layers, Low-Power, TraceX** | Major platform expansion behind the same `tx_` API |

## 2. Top Kernel Files Changed (Real Code, Comments Stripped)

| File | Added LOC | Removed LOC | 5.7 LOC | 6.5.2 LOC | Primary Theme |
| --- | ---: | ---: | ---: | ---: | --- |
| `tx_byte_pool_search.c` | +41 | -28 | 133 | 146 | `ALIGN_TYPE` 64-bit pointer safety + coalesced `total_theoretical_available` fix |
| `tx_timer_info_get.c` | +39 | -14 | 64 | 89 | Remaining-tick calculation & MISRA pointer conversion helpers |
| `tx_thread_create.c` | +34 | -15 | 141 | 160 | `TX_NAME_CONST`, `ALIGN_TYPE` stack alignment, random stack fill, `TX_MISRA_ENABLE` |
| `tx_thread_terminate.c` | +27 | -17 | 99 | 109 | Interrupt-window race fix (timer deactivate inside `TX_DISABLE`, `_tx_thread_preempt_disable++`, `suspension_sequence`) |
| `tx_thread_stack_analyze.c` | +36 | -7 | 59 | 88 | Overflow guard (`stack_highest > stack_lowest`) + multi-word fill probing |
| `tx_byte_release.c` | +30 | -11 | 140 | 159 | `ALIGN_TYPE` block headers & pointer-arithmetic safety |
| `tx_thread_suspend.c` | +37 | -3 | 358 | 392 | Preemption/safety state guards & cleanup hardening |
| `tx_byte_pool_create.c` | +25 | -15 | 54 | 64 | `ALIGN_TYPE` alignment & minimum pool validation |
| `tx_trace_object_register.c` | +22 | -17 | 126 | 131 | 64-bit safe trace registry pointer handling |
| `tx_timer_deactivate.c` | +29 | -4 | 71 | 96 | Race/re-entrancy hardening during active timer deactivation |
| `tx_thread_resume.c` | +12 | -18 | 259 | 253 | MISRA C helpers, `ALIGN_TYPE` safety & edge-case hardening |
| `tx_trace_enable.c` | +17 | -12 | 186 | 191 | MISRA C helpers, `ALIGN_TYPE` safety & edge-case hardening |
| `tx_mutex_put.c` | +12 | -15 | 284 | 281 | Priority-inheritance restoration & MISRA helpers |
| `tx_block_allocate.c` | +23 | -3 | 142 | 162 | MISRA C helpers, `ALIGN_TYPE` safety & edge-case hardening |
| `tx_event_flags_set.c` | +12 | -13 | 263 | 262 | MISRA C helpers, `ALIGN_TYPE` safety & edge-case hardening |

## 3. Concrete Side-by-Side Code Diffs for Training Slides

### A. Stack Overflow Hang Fix + Multi-Word Fill Probing (`tx_thread_stack_analyze.c`)
In 5.7, a corrupted/overflowed stack could wrap unsigned pointer arithmetic and hang the binary search, and an unwritten stack hole stopped analysis early. 6.5.2 adds an explicit `stack_highest > stack_lowest` guard and probes `TX_THREAD_STACK_ANALYZE_FILL_WORDS` consecutive words.

```diff
--- tx57/tx_thread_stack_analyze.c
+++ tx652/common/src/tx_thread_stack_analyze.c
@@ -7,4 +7,8 @@
 ULONG       *stack_lowest;
 ULONG       *stack_highest;
+ULONG       *probe_ptr;
+ULONG       *stack_limit;
+ULONG       probe_count;
+UINT        fill_present;
 ULONG       size;
 
@@ -22,21 +26,27 @@
 
             /* Pickup the current stack variables.  */
-            stack_lowest =   (ULONG *) thread_ptr -> tx_thread_stack_start;
-    
+            stack_lowest =   TX_VOID_TO_ULONG_POINTER_CONVERT(thread_ptr -> tx_thread_stack_start);
+
             /* Determine if the pointer is null.  */
             if (stack_lowest != TX_NULL)
             {
 
-                /* Pickup the highest stack pointer.  */        
-                stack_highest =  (ULONG *) thread_ptr -> tx_thread_stack_highest_ptr;
+                /* Pickup the highest stack pointer.  */
+                stack_highest =  TX_VOID_TO_ULONG_POINTER_CONVERT(thread_ptr -> tx_thread_stack_highest_ptr);
 
-                /* Determine if the pointer is null.  */
-                if (stack_highest != TX_NULL)
+                /* Determine if the pointer is null or if the highest stack pointer is not above the
+                   start of the stack. The latter indicates a stack overflow or a corrupted thread
+                   control block, and the unsigned pointer arithmetic in the binary search below would
+                   wrap around and never converge, hanging the caller.  */
+                if ((stack_highest != TX_NULL) && (stack_highest > stack_lowest))
                 {
-    
+
+                    /* Remember the upper bound of the search so the scan below cannot run past it.  */
+                    stack_limit =  stack_highest;
+
                     /* Restore interrupts.  */
                     TX_RESTORE
 
-                    /* We need to binary search the remaining stack for missing 0xEFEFEFEF 32-bit data pattern. 
+                    /* We need to binary search the remaining stack for missing 0xEFEFEFEF 32-bit data pattern.
                        This is a best effort algorithm to find the highest stack usage. */
                     do
@@ -47,6 +57,47 @@
                         stack_ptr =  TX_ULONG_POINTER_ADD(stack_lowest, size);
 
-                        /* Determine if the pattern is still there.  */
-                        if (*stack_ptr != TX_STACK_FILL)
+                        /* Determine if the pattern is still there.  To avoid stopping on an
+                           unwritten hole inside an otherwise used region, require several
+                           consecutive fill words, working towards the lowest address.  The scan
... (82 more diff lines omitted)
```

### B. 64-Bit Safe Byte Pool + Fragment Coalescing Fix (`tx_byte_pool_search.c`)
5.7 cast block headers to `ULONG` (breaks on 64-bit LP64/LLP64) and rejected allocations early before accounting for coalescable adjacent free fragments. 6.5.2 uses `ALIGN_TYPE` and `total_theoretical_available`.

```diff
--- tx57/tx_byte_pool_search.c
+++ tx652/common/src/tx_byte_pool_search.c
@@ -1,14 +1,18 @@
-VOID  *_tx_byte_pool_search(TX_BYTE_POOL *pool_ptr, ULONG memory_size)
+UCHAR  *_tx_byte_pool_search(TX_BYTE_POOL *pool_ptr, ULONG memory_size)
 {
 
 TX_INTERRUPT_SAVE_AREA
 
-UCHAR           *current_ptr;                
-UCHAR           *next_ptr;                   
-UCHAR           *search_ptr;
-ULONG           available_bytes;            
-UINT            examine_blocks;             
+UCHAR           *current_ptr;
+UCHAR           *next_ptr;
+UCHAR           **this_block_link_ptr;
+UCHAR           **next_block_link_ptr;
+ULONG           available_bytes;
+UINT            examine_blocks;
 UINT            first_free_block_found =  TX_FALSE;
 TX_THREAD       *thread_ptr;
+ALIGN_TYPE      *free_ptr;
+UCHAR           *work_ptr;
+ULONG           total_theoretical_available;
 
 
@@ -17,5 +21,7 @@
 
     /* First, determine if there are enough bytes in the pool.  */
-    if (memory_size >= pool_ptr -> tx_byte_pool_available)
+    /* Theoretical bytes available = free bytes + ((fragments-2) * overhead of each block) */
+    total_theoretical_available = pool_ptr -> tx_byte_pool_available + ((pool_ptr -> tx_byte_pool_fragments - 2) * ((sizeof(UCHAR *)) + (sizeof(ALIGN_TYPE))));
+    if (memory_size >= total_theoretical_available)
     {
 
@@ -36,6 +42,5 @@
 
         /* Walk through the memory pool in search for a large enough block.  */
-        search_ptr =       pool_ptr -> tx_byte_pool_search;
-        current_ptr =      search_ptr;
+        current_ptr =      pool_ptr -> tx_byte_pool_search;
         examine_blocks =   pool_ptr -> tx_byte_pool_fragments + ((UINT) 1);
         available_bytes =  ((ULONG) 0);
@@ -54,5 +59,7 @@
 
             /* Check to see if this block is free.  */
-            if (*((ULONG *) ((VOID *) (TX_UCHAR_POINTER_ADD(current_ptr, (sizeof(UCHAR *)))))) == TX_BYTE_BLOCK_FREE)
+            work_ptr =  TX_UCHAR_POINTER_ADD(current_ptr, (sizeof(UCHAR *)));
+            free_ptr =  TX_UCHAR_TO_ALIGN_TYPE_POINTER_CONVERT(work_ptr);
+            if ((*free_ptr) == TX_BYTE_BLOCK_FREE)
             {
 
@@ -60,15 +67,6 @@
                 if (first_free_block_found == TX_FALSE)
... (152 more diff lines omitted)
```

### C. Scheduler Safety Guard on Mutex Suspension (`tx_mutex_get.c`)
6.5.2 refuses to suspend when `_tx_thread_preempt_disable != 0` and returns `TX_NOT_AVAILABLE` instead of corrupting scheduler state.

```diff
--- tx57/tx_mutex_get.c
+++ tx652/common/src/tx_mutex_get.c
@@ -4,5 +4,5 @@
 TX_INTERRUPT_SAVE_AREA
 
-TX_THREAD       *thread_ptr;            
+TX_THREAD       *thread_ptr;
 TX_MUTEX        *next_mutex;
 TX_MUTEX        *previous_mutex;
@@ -51,5 +51,5 @@
             if (mutex_ptr -> tx_mutex_inherit == TX_TRUE)
             {
-         
+
                 /* Remember the current priority of thread.  */
                 mutex_ptr -> tx_mutex_original_priority =   thread_ptr -> tx_thread_priority;
@@ -103,5 +103,5 @@
     {
 
-        /* The owning thread is requesting the mutex again, just 
+        /* The owning thread is requesting the mutex again, just
            increment the ownership count.  */
         mutex_ptr -> tx_mutex_ownership_count++;
@@ -120,165 +120,202 @@
         {
 
-            /* Prepare for suspension of this thread.  */
-
-            /* Pickup the mutex owner.  */
-            mutex_owner =  mutex_ptr -> tx_mutex_owner;
+            /* Determine if the preempt disable flag is non-zero.  */
+            if (_tx_thread_preempt_disable != ((UINT) 0))
+            {
+
+                /* Restore interrupts.  */
+                TX_RESTORE
+
+                /* Suspension is not allowed if the preempt disable flag is non-zero at this point - return error completion.  */
+                status =  TX_NOT_AVAILABLE;
+            }
+            else
+            {
+
+                /* Prepare for suspension of this thread.  */
+
... (332 more diff lines omitted)
```

### D. Random Stack Fill, `const` Names & MISRA C Helpers (`tx_thread_create.c` + new `tx_misra.c`)
6.5.2 introduces `TX_NAME_CONST`, `TX_ENABLE_RANDOM_NUMBER_STACK_FILLING`, `ALIGN_TYPE` stack alignment, and routes pointer casts/arithmetic through `tx_misra.c` when `TX_MISRA_ENABLE` is active.

```diff
--- tx57/tx_thread_create.c
+++ tx652/common/src/tx_thread_create.c
@@ -1,3 +1,3 @@
-UINT  _tx_thread_create(TX_THREAD *thread_ptr, CHAR *name_ptr, VOID (*entry_function)(ULONG id), ULONG entry_input,
+UINT  _tx_thread_create(TX_THREAD *thread_ptr, TX_NAME_CONST CHAR *name_ptr, VOID (*entry_function)(ULONG id), ULONG entry_input,
                             VOID *stack_start, ULONG stack_size, UINT priority, UINT preempt_threshold,
                             ULONG time_slice, UINT auto_start)
@@ -8,14 +8,33 @@
 TX_THREAD               *next_thread;
 TX_THREAD               *previous_thread;
-#ifndef TX_DISABLE_PREEMPTION_THRESHOLD
 TX_THREAD               *saved_thread_ptr;
 UINT                    saved_threshold =  ((UINT) 0);
-#endif
+UCHAR                   *temp_ptr;
+
 #ifdef TX_ENABLE_STACK_CHECKING
-ULONG                   new_stack_start;
-ULONG                   updated_stack_start;
+ALIGN_TYPE              new_stack_start;
+ALIGN_TYPE              updated_stack_start;
+#endif
+#if defined(TX_ENABLE_RANDOM_NUMBER_STACK_FILLING) && defined(TX_ENABLE_STACK_CHECKING) && !defined(TX_DISABLE_STACK_FILLING)
+ULONG                   stack_fill_value;
 #endif
 
 #ifndef TX_DISABLE_STACK_FILLING
+#if defined(TX_ENABLE_RANDOM_NUMBER_STACK_FILLING) && defined(TX_ENABLE_STACK_CHECKING)
+
+    /* Initialize the stack fill value to a 8-bit random value.  */
+    stack_fill_value =  ((ULONG) TX_RAND()) & 0xFFUL;
+
+    /* Duplicate the random value in each of the 4 bytes of the stack fill value.  */
+    stack_fill_value =  stack_fill_value |
+                    (stack_fill_value << 8) |
+                    (stack_fill_value << 16) |
+                    (stack_fill_value << 24);
+
+    /* Store the fill value in the control block so that the stack fill below picks it up
+       through the TX_STACK_FILL macro.  The control block is cleared further down in this
+       function, so the value is stored again once that has been done.  */
+    thread_ptr -> tx_thread_stack_fill_value =  stack_fill_value;
+#endif
 
     /* Set the thread stack to a pattern prior to creating the initial
@@ -27,5 +46,5 @@
 #ifdef TX_ENABLE_STACK_CHECKING
 
-    /* Ensure that there are two ULONG of 0xEF patterns at the top and 
+    /* Ensure that there are two ULONG of 0xEF patterns at the top and
        bottom of the thread's stack. This will be used to check for stack
        overflow conditions during run-time.  */
@@ -33,11 +52,15 @@
 
     /* Ensure the starting stack address is evenly aligned.  */
... (151 more diff lines omitted)
```

### E. Real RISC-V Port Modernization Discovered Live on QEMU `virt`
- **ThreadX 5.7 (`tx_thread_schedule.S:161`, `tx_thread_context_restore.S:123,180`)**: sets only `mstatus.MPIE` (`li t0, 0x80`) before `mret`. That assumed a 2017 M-mode-only Mi-V softcore and triggers an instruction-fetch fault on M+S+U RISC-V cores (like QEMU `virt` and PolarFire SoC) because `mret` resets `MPP` to U-mode (`00`).
- **ThreadX 6.5.2 (`ports/risc-v32/gnu/src/tx_thread_context_restore.S:143`)**: explicitly preserves unrelated `mstatus` bits and sets `MPP=Machine | MPIE` (`0x1880`), plus supports hard-float (`rv32gc`/`ilp32d`), lazy FPU stacking, RV64, and RVV.

### F. Suspension-Cleanup ABA Race Fix (`tx_thread_wait_abort.c`)
In 5.7, `suspend_cleanup(TX_THREAD *)` carried no sequence counter: if an ISR resumed a thread and it re-suspended on a different object during an interrupt-enabled window, wait-abort cleanup could act on the wrong suspension (classic ABA race). 6.5.2 adds `ULONG suspension_sequence` (`tx_thread_suspension_sequence`) across all suspension cleanup paths plus an explicit `tx_thread_suspend_cleanup == TX_NULL` race guard (logged in `CHANGELOG.md` 6.2.1).

```diff
--- tx57/tx_thread_wait_abort.c
+++ tx652/common/src/tx_thread_wait_abort.c
@@ -4,6 +4,7 @@
 TX_INTERRUPT_SAVE_AREA
 
-VOID            (*suspend_cleanup)(struct TX_THREAD_STRUCT *suspend_thread_ptr);
+VOID            (*suspend_cleanup)(struct TX_THREAD_STRUCT *suspend_thread_ptr, ULONG suspension_sequence);
 UINT            status;
+ULONG           suspension_sequence;
 
 
@@ -20,6 +21,6 @@
     if (thread_ptr -> tx_thread_state < TX_SLEEP)
     {
-    
-        /* Thread is either ready, completed, terminated, or in a pure 
+
+        /* Thread is either ready, completed, terminated, or in a pure
            suspension condition.  */
 
@@ -27,8 +28,8 @@
         TX_RESTORE
 
-        /* Just return with an error message to indicate that 
+        /* Just return with an error message to indicate that
            nothing was done.  */
         status =  TX_WAIT_ABORT_ERROR;
-    }    
+    }
     else
     {
@@ -57,9 +58,21 @@
 #endif
         }
+        else if(thread_ptr -> tx_thread_suspend_cleanup == TX_NULL)
+        {
+            /* Thread is coming out of suspension elsewhere.  */
+
+#ifndef TX_NOT_INTERRUPTABLE
+            /* Increment the disable preemption flag.  */
+            _tx_thread_preempt_disable++;
+
+            /* Restore interrupts.  */
+            TX_RESTORE
+#endif
+        }
         else
         {
 
             /* Process all other suspension timeouts.  */
-    
+
             /* Set the state to suspended.  */
             thread_ptr -> tx_thread_state =    TX_SUSPENDED;
@@ -67,4 +80,15 @@
             /* Pickup the cleanup routine address.  */
             suspend_cleanup =  thread_ptr -> tx_thread_suspend_cleanup;
+
+#ifndef TX_NOT_INTERRUPTABLE
+
+            /* Pickup the suspension sequence number that is used later to verify that the
+               cleanup is still necessary.  */
+            suspension_sequence =  thread_ptr -> tx_thread_suspension_sequence;
+#else
+
+            /* When not interruptable is selected, the suspension sequence is not used - just set to 0.  */
+            suspension_sequence =  ((ULONG) 0);
+#endif
 
             /* Set the TX_WAIT_ABORTED status in the thread that was
... (33 more diff lines omitted)
```

### G. Thread Termination Interrupt-Window Race Fix (`tx_thread_terminate.c`)
In 5.7, `_tx_thread_terminate` released mutexes and called `_tx_timer_system_deactivate()` before `TX_DISABLE`, leaving an interrupt window while tearing down the thread. 6.5.2 moves timer deactivation inside `TX_DISABLE`, guards termination with `_tx_thread_preempt_disable++`, and passes `suspension_sequence` into `suspend_cleanup`.

```diff
--- tx57/tx_thread_terminate.c
+++ tx652/common/src/tx_thread_terminate.c
@@ -4,9 +4,10 @@
 TX_INTERRUPT_SAVE_AREA
 
-VOID        (*suspend_cleanup)(struct TX_THREAD_STRUCT *suspend_thread_ptr);
+VOID        (*suspend_cleanup)(struct TX_THREAD_STRUCT *suspend_thread_ptr, ULONG suspension_sequence);
 #ifndef TX_DISABLE_NOTIFY_CALLBACKS
 VOID        (*entry_exit_notify)(TX_THREAD *notify_thread_ptr, UINT id);
 #endif
 UINT        status;
+ULONG       suspension_sequence;
 
 
@@ -14,15 +15,4 @@
     status =  TX_SUCCESS;
 
-    /* Determine if the application is using mutexes.  */
-    if (_tx_thread_mutex_release != TX_NULL)
-    {
-
-        /* Yes, call the mutex release function via a function pointer that 
-           is setup during initialization.  */
-        (_tx_thread_mutex_release)(thread_ptr);
-    }
-
-#ifdef TX_NOT_INTERRUPTABLE
-
     /* Lockout interrupts while the thread is being terminated.  */
     TX_DISABLE
@@ -30,13 +20,4 @@
     /* Deactivate thread timer, if active.  */
     _tx_timer_system_deactivate(&thread_ptr -> tx_thread_timer);
-
-#else
-
-    /* Deactivate thread timer, if active.  */
-    _tx_timer_system_deactivate(&thread_ptr -> tx_thread_timer);
-
-    /* Lockout interrupts while the thread is being terminated.  */
-    TX_DISABLE
-#endif
 
     /* If trace is enabled, insert this event into the trace buffer.  */
@@ -49,10 +30,10 @@
     if (thread_ptr -> tx_thread_state == TX_TERMINATED)
     {
-    
+
         /* Restore interrupts.  */
         TX_RESTORE
 
         /* Return success since thread is already terminated.  */
-        status =  TX_SUCCESS; 
+        status =  TX_SUCCESS;
     }
 
@@ -61,4 +42,6 @@
     {
 
+        /* Disable preemption.  */
+        _tx_thread_preempt_disable++;
 
 #ifndef TX_DISABLE_NOTIFY_CALLBACKS
@@ -80,4 +63,14 @@
 #ifdef TX_NOT_INTERRUPTABLE
 
+            /* Set the suspending flag, so that the termination transition is marked
+               as in progress for the same interval it is marked in the interruptable
+               configuration below.  Nothing in this configuration needs the flag to
+               cancel an interrupted suspension -- interrupts stay disabled through
+               the whole transition -- but the notification callback below is
+               application code, reached by a direct call, and interrupt lockout does
+               not stop it from calling a thread lifecycle service on this same
+               control block.  The flag is cleared in the common tail below.  */
... (170 more diff lines omitted)
```

## 4. Measured QEMU RISC-V Execution Evidence (All 4 Demos)

Compiled with **MSYS2 GCC 16.1.0** (`-O2`) and executed on **QEMU 11.1.4** (`qemu-system-riscv32` / `qemu-system-riscv64`, `-machine virt`):

| Demo | Target / ISA | `.text` (B) | `.data` (B) | `.bss` (B) | Checks Passed | Key Runtime Metrics | QEMU Exit |
| --- | --- | ---: | ---: | ---: | --- | --- | ---: |
| **1. ThreadX 5.7** (`G5.8.5.0`, shared app) | `riscv32` / `rv32imac_zicsr` (`ilp32`) | 17,712 | 126 | 36,784 | **7 / 7** | 18 ticks, 9 timer callbacks | 0 |
| **2. ThreadX 6.5.2** (identical `demo_app.c`) | `riscv32` / `rv32imac_zicsr` (`ilp32`) | 22,128 | 135 | 36,728 | **7 / 7** | 18 ticks, 9 timer callbacks | 0 |
| **3. ThreadX 6.5.2 RV64 + FPU** (6.5.2-only) | `riscv64` / `rv64imafdc_zicsr` (`lp64d`) | 17,908 | 135 | 61,296 | **4 / 4** | 64-bit `ALIGN_TYPE`, 782 bit-exact FPU switches across 6 ticks | 0 |
| **4. ThreadX 6.5.2 Bare-Metal POSIX** (6.5.2-only) | `riscv32` / `rv32imac_zicsr` (`ilp32`) | 25,940 | 135 | 135,024 | **5 / 5** | pthreads, mutex+condvar, sem, mq, clock/nanosleep (9 ticks) | 0 |
