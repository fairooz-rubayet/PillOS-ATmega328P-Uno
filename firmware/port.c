/*
 * PillOS AVR port (ATmega328P) - tick + context-switch mechanism
 *
 * Timer0 in CTC mode fires TIMER0_COMPA every 1 ms (16 MHz / 64 /
 * 250). The naked ISR:
 *   1. pushes r0-r31 + SREG on the current task stack
 *   2. stores SP into the current TCB (skipped on the first switch)
 *   3. calls kernel_on_tick(); on quantum expiry kernel_pick_next()
 *   4. loads the (new) current task's SP, pops SREG + r31-r0, RETIs
 * Frame layout on each task stack (low -> high):
 *   [SREG][r31]...[r0][PCH][PCL]   (HW pushes PCH then PCL on entry;
 *   RETI pops them in that order - pops here must mirror pushes.)
 * yield/delay trigger the same ISR immediately via TIFR0 OCF0A.
 */
#include "port.h"
#include "config.h"

#include <avr/interrupt.h>
#include <avr/io.h>

void port_tick_init(void)
{
    TCCR0A = (1u << WGM01);                    /* CTC mode            */
    TCCR0B = (1u << CS01) | (1u << CS00);      /* prescaler 64        */
    OCR0A = 249u;                              /* 250*64 = 16000 cyc  */
    TIFR0 = (1u << OCF0A);                     /* clear pending match */
    TIMSK0 = (1u << OCIE0A);                   /* compare-A interrupt */
}

void port_pend_switch(void)
{
    TIFR0 |= (1u << OCF0A); /* write-1-to-set: fires COMPA ISR now */
}

uint8_t port_irq_lock(void)
{
    uint8_t sreg;
    __asm__ volatile("in %0, __SREG__" : "=r"(sreg));
    __asm__ volatile("cli");
    return sreg;
}

void port_irq_unlock(uint8_t sreg)
{
    __asm__ volatile("out __SREG__, %0" :: "r"(sreg));
}

ISR(TIMER0_COMPA_vect, ISR_NAKED)
{
    __asm__ volatile(
        /* save all GPRs (r0 first = highest address), then SREG */
        "push r0\n"
        "push r1\n"
        "push r2\n"
        "push r3\n"
        "push r4\n"
        "push r5\n"
        "push r6\n"
        "push r7\n"
        "push r8\n"
        "push r9\n"
        "push r10\n"
        "push r11\n"
        "push r12\n"
        "push r13\n"
        "push r14\n"
        "push r15\n"
        "push r16\n"
        "push r17\n"
        "push r18\n"
        "push r19\n"
        "push r20\n"
        "push r21\n"
        "push r22\n"
        "push r23\n"
        "push r24\n"
        "push r25\n"
        "push r26\n"
        "push r27\n"
        "push r28\n"
        "push r29\n"
        "push r30\n"
        "push r31\n"
        "in r16, __SREG__\n"
        "push r16\n"

        /* first switch? skip storing the boot stack, just pick */
        "lds r16, g_first_switch\n"
        "ori r16, 0\n"                   /* set Z if flag == 0 (no TST on AVR) */
        "breq .L_avr_normal\n"
        "clr r16\n"
        "sts g_first_switch, r16\n"
        "rjmp .L_avr_pick\n"

        ".L_avr_normal:\n"
        /* current->sp = SP (SPL at TCB+0, SPH at TCB+1) */
        "lds r28, g_kernel_current\n"
        "lds r29, g_kernel_current+1\n"
        "in r16, __SP_L__\n"
        "std Z+0, r16\n"
        "in r16, __SP_H__\n"
        "std Z+1, r16\n"
        "call kernel_on_tick\n"
        "ori r24, 0\n"                   /* Z set if no switch needed */
        "breq .L_avr_restore\n"

        ".L_avr_pick:\n"
        "call kernel_pick_next\n"

        ".L_avr_restore:\n"
        /* SP = current->sp */
        "lds r28, g_kernel_current\n"
        "lds r29, g_kernel_current+1\n"
        "ldd r16, Z+0\n"
        "ldd r17, Z+1\n"
        "out __SP_L__, r16\n"
        "out __SP_H__, r17\n"
        /* restore SREG, then r31..r0 (r16 via its real slot) */
        "pop r16\n"
        "out __SREG__, r16\n"
        "pop r31\n"
        "pop r30\n"
        "pop r29\n"
        "pop r28\n"
        "pop r27\n"
        "pop r26\n"
        "pop r25\n"
        "pop r24\n"
        "pop r23\n"
        "pop r22\n"
        "pop r21\n"
        "pop r20\n"
        "pop r19\n"
        "pop r18\n"
        "pop r17\n"
        "pop r16\n"
        "pop r15\n"
        "pop r14\n"
        "pop r13\n"
        "pop r12\n"
        "pop r11\n"
        "pop r10\n"
        "pop r9\n"
        "pop r8\n"
        "pop r7\n"
        "pop r6\n"
        "pop r5\n"
        "pop r4\n"
        "pop r3\n"
        "pop r2\n"
        "pop r1\n"
        "pop r0\n"
        "reti\n"
        :
        :
        : "memory");
}
