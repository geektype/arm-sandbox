#ifndef INTERRUPT_H
#define INTERRUPT_H

// Called from the IRQ vector (src/boot/vectors.s) on every IRQ. Runs in IRQ
// mode on the IRQ-mode stack set up in start.s.
void irq_dispatch(void);

// Called from the SVC vector on a `svc` instruction. Runs in SVC mode on the
// main stack.
void svc_dispatch(void);

#endif
