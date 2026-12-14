# IRQ Roadmap — ARM bare-metal on QEMU virt (32-bit)

## What's already done

- `src/boot/vectors.s` — 8-entry ARMv7-A vector table, pinned at `0x40200000` via linker rule.
  - `_irq_handler` is a real handler: `sub lr,#4` / `push {r0-r3,r12,lr}` / `bl irq_dispatch` / `pop` / `movs pc,lr`
  - `_svc_handler` is the same shape (no `sub lr` — SVC needs no offset). Proven working via `svc #0` smoke test.
  - All other stubs are `b .` (infinite loop).
- `src/boot/start.s` — sets VBAR to `_vectors`, initialises IRQ-mode banked `sp` to `irq_stack_top`.
- `src/link.ld` — `.vectors` section first at `0x40200000`, 64 KiB IRQ stack (`irq_stack_top`), ~1 MiB SVC stack (`stack_top`).
- `src/kernel/interrupt.c` / `interrupt.h` — `irq_dispatch()` and `svc_dispatch()` stub bodies (just `uart_puts`).
- `src/kernel/gic.c` / `gic.h` — exists but currently placeholder stubs (no implementation).
- `src/kernel/main.c` — parses FDT, inits UART, extracts `gicd_base = 0x08000000` and `gicc_base = 0x08010000` from the `intc@8000000` node. GIC init not called yet.

---

## What still needs doing (in order)

### 1. BSS zeroing (`src/boot/start.s`)
There is a `//TODO: Zero out BSS` in `start.s` before `bl main`. Any zero-initialised global (e.g. a tick counter) will be garbage until this is done. The linker script exposes `__bss_start` and `__bss_end` — loop over them zeroing 4 bytes at a time.

Add to `link.ld` to expose the symbols if they're not there yet:
```
.bss : {
    __bss_start = .;
    *(.bss) *(.bss.*) *(COMMON)
    __bss_end = .;
}
```
Then in `start.s` before `bl main`:
```asm
ldr r0, =__bss_start
ldr r1, =__bss_end
mov r2, #0
1: cmp r0, r1
   strlt r2, [r0], #4
   blt 1b
```

---

### 2. GIC bring-up (`src/kernel/gic.c`)

MMIO access pattern — same as `uart.c`: cast base to `volatile uint32_t *`, plain 32-bit reads/writes. No `swap_endian` — GIC is native little-endian, unlike FDT.

**Registers (all offsets from `gicd_base` or `gicc_base`):**

| Register | Base | Offset | Width | Purpose |
|----------|------|--------|-------|---------|
| `GICD_CTLR` | gicd | `0x000` | 32-bit | Distributor enable (0=off, 1=on) |
| `GICD_ISENABLER` | gicd | `0x100 + (id/32)*4` | 32-bit | Set bit `id%32` to enable that interrupt |
| `GICD_IPRIORITYR` | gicd | `0x400 + id` | **8-bit** | Priority byte per interrupt. Must be < GICC_PMR |
| `GICD_ITARGETSR` | gicd | `0x800 + id` | **8-bit** | CPU targets byte (write `0x01` = CPU0). **SPIs only** (id >= 32); PPIs are read-only here |
| `GICC_CTLR` | gicc | `0x000` | 32-bit | CPU interface enable (1=on) |
| `GICC_PMR` | gicc | `0x004` | 32-bit | Priority mask. Write `0xFF` = let everything through. **Resets to 0 (blocks all) — this is the classic footgun.** |
| `GICC_IAR` | gicc | `0x00C` | 32-bit | Acknowledge — read to get firing interrupt ID |
| `GICC_EOIR` | gicc | `0x010` | 32-bit | End-of-interrupt — write ID back when done |

**Bring-up sequence:**
```c
void gic_init(uint32_t gicd_base, uint32_t gicc_base) {
    volatile uint32_t *gicd = (volatile uint32_t *)gicd_base;
    volatile uint32_t *gicc = (volatile uint32_t *)gicc_base;

    gicd[0x000/4] = 0;      // GICD_CTLR: disable distributor while configuring
    gicc[0x004/4] = 0xFF;   // GICC_PMR:  open priority mask (THE footgun — don't skip)
    gicc[0x000/4] = 1;      // GICC_CTLR: enable CPU interface
    gicd[0x000/4] = 1;      // GICD_CTLR: re-enable distributor
}
```

**Per-interrupt enable:**
```c
void gic_enable_interrupt(uint32_t id) {
    volatile uint32_t *gicd = (volatile uint32_t *)gicd_base;
    volatile uint8_t  *gicd8 = (volatile uint8_t *)gicd_base;

    gicd8[0x400 + id] = 0xA0;          // GICD_IPRIORITYR: priority < 0xFF
    if (id >= 32)
        gicd8[0x800 + id] = 0x01;      // GICD_ITARGETSR: route to CPU0 (SPIs only)
    gicd[0x100/4 + id/32] |= (1 << (id % 32));  // GICD_ISENABLER: enable it
}
```

Call `gic_init(gicd_base, gicc_base)` from `main.c` after extracting the bases. Call `gic_enable_interrupt(id)` once you know the timer's interrupt ID (step 3).

---

### 3. Generic timer setup

The ARM architected timer is configured through **CP15 coprocessor registers** (not MMIO). It fires as a **PPI** (per-CPU interrupt). The QEMU virt machine uses **interrupt ID 30** for the non-secure physical timer — confirm in the FDT if you want to be sure (look at the `timer` node, `interrupts` property, second cell of the first entry).

**Timer CP15 registers (all via `mrc`/`mcr p15, 0, rd, c14, ...`):**

| Register | Encoding | Purpose |
|----------|----------|---------|
| `CNTFRQ` | `mrc p15,0,rd,c14,c0,0` | Read timer frequency (Hz) |
| `CNTP_TVAL` | `mcr p15,0,rd,c14,c2,0` | Write countdown value (fires when it hits 0) |
| `CNTP_CTL` | `mrc/mcr p15,0,rd,c14,c2,1` | Control: bit0=enable, bit1=mask IRQ |

**Bring-up sequence (in C using `__asm__ volatile`):**
```c
void timer_init(uint32_t interval_ms) {
    uint32_t freq;
    __asm__ volatile("mrc p15, 0, %0, c14, c0, 0" : "=r"(freq));
    uint32_t tval = (freq / 1000) * interval_ms;
    __asm__ volatile("mcr p15, 0, %0, c14, c2, 0" :: "r"(tval));  // set countdown
    __asm__ volatile("mcr p15, 0, %0, c14, c2, 1" :: "r"(1));     // enable, unmasked
}
```

Then call `gic_enable_interrupt(30)` to wire the PPI into the GIC.

---

### 4. Update `irq_dispatch` for the real acknowledge/EOI cycle

Currently `irq_dispatch()` just calls `uart_puts("IRQ!\n")`. With a live GIC it **must** do this or the GIC will never deliver a second interrupt:

```c
void irq_dispatch(void) {
    uint32_t id = gic_acknowledge();   // read GICC_IAR — acknowledges the interrupt

    if (id == 30) {                    // non-secure physical timer PPI
        uart_puts("tick\n");
        timer_reload(/* same interval */);  // reprogram CNTP_TVAL or it re-asserts instantly
    }

    gic_end_interrupt(id);             // write GICC_EOIR — re-arms the GIC
}
```

`gic_acknowledge()` reads `GICC_IAR` (gicc offset `0x00C`).  
`gic_end_interrupt(id)` writes `id` to `GICC_EOIR` (gicc offset `0x010`).

**If you skip the reload:** the timer re-asserts before you even return from the handler and you're in an infinite interrupt storm (you'll know because `tick` will spam so hard QEMU seizes).

---

### 5. Unmask IRQs on the CPU

The last gate. The `I` bit in CPSR has been set (masked) since reset. One instruction, called once everything above is configured:

```c
__asm__ volatile("cpsie i");
```

Put this in `main.c` after `gic_init`, `gic_enable_interrupt(30)`, and `timer_init(...)`. After this, the timer's first countdown will expire and `irq_dispatch` will fire.

---

## Suggested call order in `main.c`

```c
gic_init(gicd_base, gicc_base);
gic_enable_interrupt(30);       // timer PPI
timer_init(1000);               // 1-second tick
__asm__ volatile("cpsie i");    // unmask IRQs — must be last
```

Then an infinite loop so the kernel doesn't return:
```c
while (1) { /* idle — IRQs fire in the background */ }
```

---

## Project layout

```
src/
  boot/
    start.s        — boot, VBAR, per-mode stacks
    vectors.s      — exception vector table
  kernel/
    main.c         — FDT parse, UART init, GIC base extraction
    gic.c / gic.h  — GIC driver (stubs — implement here)
    interrupt.c    — irq_dispatch, svc_dispatch
    uart.c / uart.h
    fdt.c / fdt.h
  lib/...
  link.ld          — .vectors at 0x40200000, IRQ stack, SVC stack
```

## Build & run
```bash
make build       # compile + link → build/main.elf
make run         # build + QEMU (no GDB)
make run-debug   # QEMU frozen, GDB server on :1234
make debug       # attach GDB (run alongside run-debug)
```
