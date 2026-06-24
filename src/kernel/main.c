#include "common.h" // IWYU pragma: keep
#include "fdt.h"
#include "stdint.h"
#include "uart.h"

// Parse the FDT, resolve the serial0 UART base from the device tree, and
// bring up the UART to print a greeting.
int main(void) {
  struct fdt_header header;
  uint32_t *fdt_start = (uint32_t *)FDT_START;

  int h_res = parse_fdt_header(fdt_start, &header);

  if (h_res != FDT_SUCCESS)
    return h_res;

  char path[20] = {0};
  fdt_get_alias(&header, "serial0", path);

  const void *uart_reg;
  fdt_get_node_prop(&header, path + 1, "reg", &uart_reg);

  uint32_t uart_base = swap_endian(((uint32_t *)uart_reg)[1]);

  uart_init(uart_base);

  uart_puts("Hello, World!\n");

  return 0;
}
