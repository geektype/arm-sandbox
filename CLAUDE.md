# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this is

A bare-metal ARM kernel sandbox targeting the QEMU `virt` machine (32-bit ARM). No OS, no libc — freestanding C11 with a custom linker script. Parses the Flattened Device Tree blob passed by QEMU at boot, drives the PL011 UART, and is building out exception handling infrastructure (ARM exception vectors, IRQ/SVC dispatch, GIC stubs).

## Toolchain

Requires `arm-none-eabi-gcc`, `arm-none-eabi-as`, `arm-none-eabi-ld`, `arm-none-eabi-gdb`, and `qemu-system-arm`.

## Commands

```bash
make build        # compile and link → build/main.elf
make run          # build + launch QEMU, boots straight through
make run-debug    # build + launch QEMU frozen, GDB server on :1234
make debug        # attach GDB to a running run-debug instance
make clean        # wipe build/
make gen-commands # regenerate compile_commands.json for clangd
```

`make run-debug` starts QEMU with `-S -s` (frozen, GDB server on :1234). Run `make debug` in a second terminal to attach. The `.gdbinit` macro `a` connects to `localhost:1234`, opens the TUI, and jumps to `main.c:20`. Both run targets use `-nographic`; quit QEMU with `Ctrl-A` then `X`.

## Memory layout

| Region | Address |
|--------|---------|
| FDT blob (QEMU virt) | `0x40000000` |
| Kernel load address | `0x40200000` |
| `.vectors` (exception vector table) | `0x40200000` |
| `.text`, `.rodata`, `.data`, `.bss` | follows `.vectors` |
| IRQ-mode stack (64 KiB) | after BSS |
| SVC-mode (main) stack (~1 MiB) | after IRQ stack |

The IRQ stack grows down from `irq_stack_top`; the main stack grows down from `stack_top` (both defined in `link.ld`). BSS zeroing is not yet implemented (`start.s` has a TODO).

## Architecture

**Boot flow:** `src/boot/start.s` → forces SVC mode, sets `sp = stack_top`, writes `_vectors` address into VBAR (`c12`), switches to IRQ mode to set `sp = irq_stack_top`, returns to SVC mode, branches to `main()`. Infinite halt loop on return.

**Kernel entry:** `src/kernel/main.c` reads the FDT blob at `FDT_START`, calls `parse_fdt_header()`, resolves the `serial0` alias to a UART node, reads its `reg` base address, brings up the UART to print a greeting, then hard-codes `"intc@8000000"` to read the GIC's `reg` property and extract `gicd_base` / `gicc_base`. Has a TODO about capability-based device search instead of hard-coding.

**FDT layer** (`src/kernel/fdt.c` / `fdt.h`): no tree is built in memory — every query is a flat walk of the struct block, advancing a `uint32_t *` pointer and byte-swapping tokens (FDT is big-endian). Key functions:
- `parse_fdt_header` — validates magic, version (must be 17/16), fills `struct fdt_header`
- `fdt_get_alias` — flat walk of the `aliases` node, resolves a key to its value string
- `fdt_get_node_prop` — flat walk to find a property by node name + prop name, returns a pointer to the raw (big-endian) value
- `swap_endian` — 32-bit byte swap helper

**UART** (`src/kernel/uart.c` / `uart.h`): minimal PL011 MMIO driver — `uart_init` latches the base address, `uart_putc` spins on the TX-full flag, `uart_puts` writes a string.

**Interrupts / Exceptions:**
- `src/boot/vectors.s` — ARM exception vector table in its own `.vectors` section. Each slot is an `ldr pc, =handler` literal-pool load. Reset branches back to `_start`. Undef, Prefetch, Data, Reserved, FIQ all spin (`b .`). IRQ corrects LR by -4 and calls `irq_dispatch`. SVC calls `svc_dispatch`. Both save/restore caller-saved regs and use `movs pc, lr` to return.
- `src/kernel/interrupt.c` / `interrupt.h` — minimal C dispatch stubs: `irq_dispatch()` prints `"IRQ!\n"`, `svc_dispatch()` prints `"SVC!\n"`. Ready for real interrupt sources once the GIC is wired up.
- `src/kernel/gic.c` / `gic.h` — placeholder stubs for the Generic Interrupt Controller driver. No implementation yet.

**Lib** (`src/lib/`): freestanding replacements for stdlib — `stdint.h`, `stddef.h`, `common.h` (TRUE/FALSE), and `string.h` (`k_strlen`, `k_strcmp`, `k_strcpy`, `clear_string`). Angle-bracket includes resolve to these local headers because `.clangd` sets `-nostdinc` and the Makefile adds every header directory with `-I`.

The Makefile auto-discovers all `.c` and `.s` files under `src/` and adds every directory containing a `.h` file as an include path, so new files are picked up automatically.

## clangd / IDE

`.clangd` sets `-ffreestanding -nostdinc` and ignores system includes. Run `make gen-commands` after adding or moving source files to keep `compile_commands.json` in sync.
