#ifndef UART_H
#define UART_H

#include "stdint.h"

// Point the driver at the UART's MMIO base address.
void uart_init(uint32_t base);

// Write one char, blocking until the TX FIFO has room.
void uart_putc(char c);

// Write a null-terminated string.
void uart_puts(const char *s);

#endif
