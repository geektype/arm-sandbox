#include "interrupt.h"
#include "uart.h"

// Minimal IRQ dispatch. With no interrupt controller wired up yet, this won't
// fire on its own — it exists so the vector -> handler -> C path is complete
// and ready for a real source (GIC + timer).
void irq_dispatch(void) { uart_puts("IRQ!\n"); }

void svc_dispatch(void) { uart_puts("SVC!\n"); }
