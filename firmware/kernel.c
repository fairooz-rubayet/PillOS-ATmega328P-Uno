/*
 * PillOS kernel - ATmega328P (AVR) implementation of kernel.h
 *
 * Same policy as the Cortex-M ports (round-robin, 10 ms slices,
 * tick-based delays, static TCBs + painted stack pool), different
 * mechanism and stack frames:
 *
 *   - Timer0 CTC fires every 1 ms; its naked ISR (port.c) saves
 *     r0-r31 + SREG on the current task stack, stores SP in the TCB,
 *     calls kernel_on_tick()/kernel_pick_next() here, then restores
 *     the next task's stack and RETIs into it.
 *   - Frame layout (low -> high): [SREG][r31]...[r0][PCH][PCL]
 *     (35 bytes), matching that save/restore order. New tasks get a
 *     pre-built frame with PC = entry (word address), r24/r25 = arg,
 *     r0 = 0 (AVR zero register), SREG = 0x80 (interrupts enabled).
 *   - Stack sizes in the API are in 4-byte "words" for compatibility
 *     with the other ports; internally the pool is a byte array.
 *     2 KiB of RAM total: paint-based high-water marks still apply.
 */
#include "kernel.h"
#include "port.h"
#include "config.h"

#include <stddef.h>
#include <string.h>

#define STACK_PAINT 0xA5u

/* Saved stack pointer MUST be the first member (port.c stores SP
 * at TCB+0/+1). On AVR a pointer is 16 bits: SPL low, SPH high. */
struct tcb {
    uint8_t *sp;
    task_fn_t entry;
    void *arg;
    const char *name;
    uint8_t *stack_base;
    uint16_t stack_bytes;
    task_state_t state;
    uint32_t wake_tick;
    uint32_t timeslice_left;
};

static tcb_t tasks[CONFIG_MAX_TASKS];
static int task_count;
static volatile uint32_t tick_ms_count;

/* Byte pool (CONFIG_STACK_POOL_WORDS x 4 bytes; see config.h). */
#define POOL_BYTES (CONFIG_STACK_POOL_WORDS * 4u)
static uint8_t stack_pool[POOL_BYTES];
static uint16_t stack_pool_used_bytes;

tcb_t *volatile g_kernel_current;
volatile uint8_t g_first_switch;

/* ------------------------------------------------------------------ */
/* Idle + exit trampoline                                              */
/* ------------------------------------------------------------------ */
static void idle_fn(void *arg)
{
    (void)arg;
    for (;;) {
        __asm__ volatile("sleep"); /* SMCR.SE set in board_init */
    }
}

static void task_exit_trampoline(void)
{
    (void)kernel_delay_ms(0xFFFFFFFFu);
    for (;;) {
        __asm__ volatile("sleep");
    }
}

/* Initial PC of every task frame. Runs on the task stack with
 * g_kernel_current == this task, so it can fetch entry+arg from the
 * TCB. A task function that returns lands back here and parks. */
static void task_start(void)
{
    task_fn_t fn = g_kernel_current->entry;
    void *arg = g_kernel_current->arg;
    fn(arg);
    task_exit_trampoline();
    for (;;) {
        __asm__ volatile("sleep");
    }
}

/* Build the initial 35-byte frame at the top of a carved stack.
 * Frame (ascending addresses): [SREG][r31..r0][PCH][PCL]. */
static uint8_t *build_initial_stack(uint8_t *base, uint16_t bytes,
                                    task_fn_t fn, void *arg)
{
    (void)fn;  /* entry+arg are fetched by task_start from the TCB */
    (void)arg;
    uint16_t entry_word = (uint16_t)((uintptr_t)(void *)task_start >> 1);
    uint8_t *sp = base + bytes - 35u;

    sp[0] = 0x80u;                    /* SREG: I-bit set (ints on)   */
    for (int i = 1; i <= 32; i++) {   /* r31..r0 (r0 = zero reg = 0) */
        sp[i] = 0u;
    }
    sp[33] = (uint8_t)(entry_word >> 8);      /* PCH                 */
    sp[34] = (uint8_t)(entry_word & 0xFFu);   /* PCL                 */
    return sp;
}

static uint16_t stack_used_bytes(const tcb_t *t)
{
    uint16_t unused = 0;
    while (unused < t->stack_bytes &&
           t->stack_base[unused] == STACK_PAINT) {
        unused++;
    }
    return (uint16_t)(t->stack_bytes - unused);
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */
void kernel_init(void)
{
    memset(tasks, 0, sizeof(tasks));
    task_count = 0;
    tick_ms_count = 0;
    stack_pool_used_bytes = 0;
    g_kernel_current = NULL;
    g_first_switch = 0;

    if (kernel_create_task("idle", idle_fn, NULL, CONFIG_IDLE_STACK_WORDS) != 0) {
        for (;;) { __asm__ volatile("sleep"); }
    }
    g_kernel_current = &tasks[0];
}

int kernel_create_task(const char *name, task_fn_t fn, void *arg,
                       uint32_t stack_words)
{
    if (fn == NULL || stack_words < 16u) {
        return -1;
    }
    uint16_t bytes = (uint16_t)(stack_words * 4u);

    uint8_t lock = port_irq_lock();

    int slot = -1;
    for (int i = 0; i < CONFIG_MAX_TASKS; i++) {
        if (tasks[i].state == TASK_UNUSED) {
            slot = i;
            break;
        }
    }
    if (slot < 0 || stack_pool_used_bytes + bytes > POOL_BYTES) {
        port_irq_unlock(lock);
        return -1;
    }
    if ((stack_pool_used_bytes & 1u) != 0u) {
        stack_pool_used_bytes++; /* keep carves 2-byte aligned */
    }

    uint8_t *base = &stack_pool[stack_pool_used_bytes];
    memset(base, STACK_PAINT, bytes);
    stack_pool_used_bytes = (uint16_t)(stack_pool_used_bytes + bytes);

    tcb_t *t = &tasks[slot];
    t->name = name;
    t->entry = fn;
    t->arg = arg;
    t->stack_base = base;
    t->stack_bytes = bytes;
    t->wake_tick = 0;
    t->timeslice_left = CONFIG_TIME_SLICE_MS;
    t->state = TASK_READY;
    t->sp = build_initial_stack(base, bytes, fn, arg);

    task_count++;
    port_irq_unlock(lock);
    return 0;
}

void kernel_delay_ms(uint32_t ms)
{
    if (g_kernel_current == NULL) {
        return; /* before scheduler start */
    }
    uint8_t lock = port_irq_lock();
    tcb_t *cur = g_kernel_current;
    if (ms == 0u) {
        cur->timeslice_left = 0;
    } else {
        cur->wake_tick = tick_ms_count + ms;
        cur->state = TASK_BLOCKED;
    }
    port_irq_unlock(lock);
    port_pend_switch(); /* tick ISR runs next: switches away */
}

void kernel_yield(void)
{
    kernel_delay_ms(0);
}

uint32_t kernel_tick_ms(void)
{
    return tick_ms_count;
}

uint32_t kernel_uptime_s(void)
{
    return tick_ms_count / 1000u;
}

void kernel_start(void)
{
    port_tick_init();

    /* First tick ISR must not save the boot stack (flag checked in
     * port.c). pick_next() scans from slot 0 (idle), so the first
     * created user task runs first - same as the ARM ports. */
    g_first_switch = 1;
    __asm__ volatile("sei");
    port_pend_switch();

    for (;;) {
        __asm__ volatile("sleep");
    }
}

int kernel_task_count(void)
{
    return task_count;
}

int kernel_get_task_info(int index, task_info_t *out)
{
    if (out == NULL || index < 0 || index >= CONFIG_MAX_TASKS) {
        return -1;
    }
    const tcb_t *t = &tasks[index];
    if (t->state == TASK_UNUSED) {
        return -1;
    }
    out->name = t->name;
    out->stack_words = t->stack_bytes / 4u;
    out->stack_used_words = (uint32_t)stack_used_bytes(t) / 4u;
    if (t == g_kernel_current) {
        out->state = TASK_RUNNING;
    } else {
        out->state = t->state;
    }
    return 0;
}

int kernel_current_task_index(void)
{
    if (g_kernel_current == NULL) {
        return -1;
    }
    return (int)(g_kernel_current - tasks);
}

uint32_t kernel_stack_pool_used_bytes(void)
{
    return stack_pool_used_bytes;
}

/* ------------------------------------------------------------------ */
/* Scheduler core (called from the tick ISR in port.c)                 */
/* ------------------------------------------------------------------ */
tcb_t *kernel_pick_next(void)
{
    int cur_idx = kernel_current_task_index();
    if (cur_idx < 0) {
        cur_idx = 0;
    }

    for (int n = 1; n <= CONFIG_MAX_TASKS; n++) {
        int idx = (cur_idx + n) % CONFIG_MAX_TASKS;
        tcb_t *cand = &tasks[idx];
        if (cand->state == TASK_READY || cand->state == TASK_RUNNING) {
            if (g_kernel_current != NULL &&
                g_kernel_current->state == TASK_RUNNING) {
                g_kernel_current->state = TASK_READY;
            }
            cand->state = TASK_RUNNING;
            cand->timeslice_left = CONFIG_TIME_SLICE_MS;
            g_kernel_current = cand;
            return cand;
        }
    }

    if (g_kernel_current != NULL) {
        g_kernel_current->state = TASK_RUNNING;
        return g_kernel_current;
    }
    g_kernel_current = &tasks[0];
    g_kernel_current->state = TASK_RUNNING;
    return g_kernel_current;
}

uint8_t kernel_on_tick(void)
{
    tick_ms_count++;

    for (int i = 0; i < CONFIG_MAX_TASKS; i++) {
        tcb_t *t = &tasks[i];
        if (t->state == TASK_BLOCKED &&
            (int32_t)(tick_ms_count - t->wake_tick) >= 0) {
            t->state = TASK_READY;
        }
    }

    if (g_kernel_current != NULL &&
        g_kernel_current->state == TASK_RUNNING) {
        if (g_kernel_current->timeslice_left > 0u) {
            g_kernel_current->timeslice_left--;
        }
        if (g_kernel_current->timeslice_left == 0u) {
            return 1; /* switch needed */
        }
    }
    return 0;
}
