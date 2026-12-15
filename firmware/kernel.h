/*
 * PillOS kernel - public API
 *
 * A tiny preemptive, round-robin kernel for Cortex-M3:
 *   - SysTick fires every 1 ms (CONFIG_TICK_HZ)
 *   - tasks get a CONFIG_TIME_SLICE_MS quantum, then PendSV switches
 *   - tasks can block with kernel_delay_ms() and wake on tick
 *   - everything is static: no heap, bounded stacks, painted stack
 *     high-water marks available for the `tasks` shell command
 */
#ifndef PILLOS_KERNEL_H
#define PILLOS_KERNEL_H

#include <stdint.h>

/* Opaque task control block (defined in kernel.c). The first word of the
 * real struct is the saved stack pointer; port.c relies on that. */
struct tcb;
typedef struct tcb tcb_t;

typedef void (*task_fn_t)(void *arg);

typedef enum {
    TASK_UNUSED = 0,
    TASK_READY,
    TASK_RUNNING,
    TASK_BLOCKED
} task_state_t;

typedef struct {
    const char *name;
    task_state_t state;
    uint32_t stack_words;        /* total stack size in words */
    uint32_t stack_used_words;   /* high-water mark estimate  */
} task_info_t;

/* Initialise the kernel: ticks, task table, idle task. Call before
 * creating tasks and before kernel_start(). */
void kernel_init(void);

/* Create a task. Returns 0 on success, -1 on failure (table full,
 * pool exhausted). stack_words is in 32-bit words (4 bytes each). */
int kernel_create_task(const char *name, task_fn_t fn, void *arg,
                       uint32_t stack_words);

/* Block the current task for at least `ms` milliseconds. */
void kernel_delay_ms(uint32_t ms);

/* Give up the CPU voluntarily (context switch on next PendSV). */
void kernel_yield(void);

/* Milliseconds since boot (wraps every ~49 days at 1 kHz). */
uint32_t kernel_tick_ms(void);
uint32_t kernel_uptime_s(void);

/* Start the scheduler. Never returns (the idle task keeps the CPU
 * in WFI when nothing else is ready). */
void kernel_start(void);

/* Number of created tasks including idle. */
int kernel_task_count(void);

/* Fill `out` for task slot `index` (0 = idle). Returns 0 on success. */
int kernel_get_task_info(int index, task_info_t *out);

/* Index of the currently running task, or -1 before start. */
int kernel_current_task_index(void);

/* Bytes carved out of the static stack pool so far. */
uint32_t kernel_stack_pool_used_bytes(void);

#endif /* PILLOS_KERNEL_H */
