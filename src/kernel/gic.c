#include "gic.h"
#include "uart.h"
#include <stdint.h>

static volatile uint32_t *gicd_base = 0;
static volatile uint32_t *gicc_base = 0;

void gic_init(uint32_t _gicd_base, uint32_t _gicc_base) {
  gicd_base = (volatile uint32_t *)_gicd_base;
  gicc_base = (volatile uint32_t *)_gicc_base;

  // Disable distributor while configuring
  gicd_base[GICD_CTLR_OFFSET / 4] = 0;

  // Set priority threshold to lowest (allow all interrupts)
  gicc_base[GICC_PMR_OFFSET / 4] = GICC_PMR_PRIORITY_LOW;
  // Enable CPU interface
  gicc_base[GICC_CTLR_OFFSET / 4] = 1;

  // Enable distributor
  gicd_base[GICD_CTLR_OFFSET / 4] = 1;

  uart_puts("GIC Initialised");
}
