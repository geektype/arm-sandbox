#include "common.h" // IWYU pragma: keep
#include "fdt.h"
#include "gic.h"
#include "stdint.h"
#include "uart.h"

// Parse the FDT, resolve the serial0 UART base from the device tree, and
// bring up the UART to print a greeting.
int main(void) {
  struct fdt_header header;

  // INITIALISE FDT //
  // Parse FDT Header
  uint32_t *fdt_start = (uint32_t *)FDT_START;

  int h_res = parse_fdt_header(fdt_start, &header);

  if (h_res != FDT_SUCCESS)
    return h_res;

  // Get path for pl011 device from alias device
  char path[20] = {0};
  fdt_get_alias(&header, "serial0", path);

  // Get the value in the "reg" prop
  const void *uart_reg;
  fdt_get_node_prop(&header, path + 1, "reg", &uart_reg);
  uint32_t uart_base = swap_endian(((uint32_t *)uart_reg)[1]);

  // INITIALISE UART //
  uart_init(uart_base);
  uart_puts("UART Initialised\n");

  // INITIALISE GIC //
  // Get reg property of controller device
  const void *gic_reg;
  // TODO: Should not be hardcoding this. Need a way to search by capability...
  fdt_get_node_prop(&header, "intc@8000000", "reg", &gic_reg);

  // Extract Distributor base
  uint32_t gicd_base = swap_endian(((uint32_t *)gic_reg)[1]); // 0x08000000
  // Extract CPU interface base
  uint32_t gicc_base = swap_endian(((uint32_t *)gic_reg)[5]); // 0x08010000

  gic_init(gicd_base, gicc_base);

  return 0;
}
