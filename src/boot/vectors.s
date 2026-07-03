.section .vectors, "ax"
.global _vectors
.align 5                        // VBAR requires 32-byte alignment when wired up later

_vectors:
    ldr pc, =_reset_handler     // 0x00 Reset
    ldr pc, =_undef_handler     // 0x04 Undefined instruction
    ldr pc, =_svc_handler       // 0x08 Supervisor call (SVC/SWI)
    ldr pc, =_prefetch_handler  // 0x0C Prefetch abort
    ldr pc, =_data_handler      // 0x10 Data abort
    ldr pc, =_reserved_handler  // 0x14 Reserved
    ldr pc, =_irq_handler       // 0x18 IRQ
    ldr pc, =_fiq_handler       // 0x1C FIQ

_reset_handler:    b _start
_undef_handler:    b .
_svc_handler:
    push  {r0-r3, r12, lr}      // save caller-saved regs + return addr
    bl    svc_dispatch          // hand off to C (no LR offset for SVC)
    pop   {r0-r3, r12, lr}      // restore
    movs  pc, lr                // return: pc <- lr, cpsr <- spsr
_prefetch_handler: b .
_data_handler:     b .
_reserved_handler: b .
_irq_handler:
    sub   lr, lr, #4            // correct the IRQ return address
    push  {r0-r3, r12, lr}      // save caller-saved regs + return addr
    bl    irq_dispatch          // hand off to C
    pop   {r0-r3, r12, lr}      // restore
    movs  pc, lr                // return: pc <- lr, cpsr <- spsr
_fiq_handler:      b .
