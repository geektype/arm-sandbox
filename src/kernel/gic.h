#include <stdint.h>

#ifndef GIC_H
#define GIC_H

#define GICD_CTLR_OFFSET 0x0
#define GICC_CTLR_OFFSET 0x0
#define GICC_PMR_OFFSET 0x4

#define GICC_PMR_PRIORITY_LOW 0xFF

void gic_init(uint32_t gicd_base, uint32_t gicc_base);

#endif
