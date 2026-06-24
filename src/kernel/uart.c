
#include <stdint.h>
static volatile uint32_t *uart = 0;

// Point the driver at the UART's MMIO base address.
void uart_init(uint32_t base) { uart = (volatile uint32_t *)base; }

// Write one char, spinning while the TX FIFO is full.
void uart_putc(char c) {
  while (uart[6] & (1 << 5)) {
  }
  *uart = c;
}

// Write a null-terminated string one char at a time.
void uart_puts(const char *s) {
  while (*s) {
    uart_putc(*s++);
  }
}
