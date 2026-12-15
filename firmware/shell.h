/*
 * PillOS interactive shell (runs as a kernel task on USART1 console)
 *
 * Line editing with backspace, Tab completion of command names,
 * up/down arrow history, and a small built-in command set:
 * help about version info tasks led uptime mem echo calc clear
 * oled reboot
 */
#ifndef PILLOS_SHELL_H
#define PILLOS_SHELL_H

/* Task entry point; create with kernel_create_task() (see main.c). */
void shell_task_fn(void *arg);

#endif /* PILLOS_SHELL_H */
