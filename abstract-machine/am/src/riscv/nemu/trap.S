#define concat_temp(x, y) x ## y
#define concat(x, y) concat_temp(x, y)
#define MAP(c, f) c(f)

#if __riscv_xlen == 32
#define LOAD  lw
#define STORE sw
#define XLEN  4
#else
#define LOAD  ld
#define STORE sd
#define XLEN  8
#endif

#define REGS_LO16(f) \
      f( 1)       f( 3) f( 4) f( 5) f( 6) f( 7) f( 8) f( 9) \
f(10) f(11) f(12) f(13) f(14) f(15)
#ifndef __riscv_e
#define REGS_HI16(f) \
                                    f(16) f(17) f(18) f(19) \
f(20) f(21) f(22) f(23) f(24) f(25) f(26) f(27) f(28) f(29) \
f(30) f(31)
#define NR_REGS 32
#else
#define REGS_HI16(f)
#define NR_REGS 16
#endif

#define REGS(f) REGS_LO16(f) REGS_HI16(f)

#define PUSH(n) STORE concat(x, n), (n * XLEN)(sp);
#define POP(n)  LOAD  concat(x, n), (n * XLEN)(sp);

#define CONTEXT_SIZE  ((NR_REGS + 4) * XLEN)
#define OFFSET_SP     ( 2 * XLEN)
#define OFFSET_CAUSE  ((NR_REGS + 0) * XLEN)
#define OFFSET_STATUS ((NR_REGS + 1) * XLEN)
#define OFFSET_NP     ((NR_REGS + 2) * XLEN)
#define OFFSET_EPC    ((NR_REGS + 3) * XLEN)

.align 3
.globl __am_asm_trap
__am_asm_trap:
  csrrw sp, mscratch, sp       // (1) atomically exchange sp and mscratch
                               //     sp = old mscratch (ksp or 0)
                               //     mscratch = old sp
  bnez sp, from_user           // (2) if old mscratch (ksp) != 0, trapped from user

  // Trapped from kernel (ksp was 0, now sp=0, mscratch=old_kernel_sp):
  csrr sp, mscratch             // (3) restore original kernel sp from mscratch
  la t0, np_global
  sw zero, 0(t0)                // np_global = KERNEL (0)
  j do_save

from_user:
  // Trapped from user (ksp != 0, sp already = kernel stack pointer):
  la t0, np_global
  li t1, 1
  sw t1, 0(t0)                  // np_global = USER (1)

do_save:
  addi sp, sp, -CONTEXT_SIZE

  MAP(REGS, PUSH)

  // Save old sp from mscratch into context
  csrr t0, mscratch
  STORE t0, OFFSET_SP(sp)

  // Save np from global into context
  la t0, np_global
  LOAD t1, 0(t0)
  STORE t1, OFFSET_NP(sp)

  // Set mscratch = 0 to support CTE re-entry
  csrw mscratch, zero

  // Save mcause, mstatus, mepc
  csrr t0, mcause
  csrr t1, mstatus
  csrr t2, mepc

  STORE t0, OFFSET_CAUSE(sp)
  STORE t1, OFFSET_STATUS(sp)
  STORE t2, OFFSET_EPC(sp)

  // Set mstatus.MPRV to pass difftest
  li a0, (1 << 17)
  or t1, t1, a0
  csrw mstatus, t1

  mv a0, sp
  call __am_irq_handle

  mv sp, a0

  // Restore path
  LOAD t1, OFFSET_STATUS(sp)
  LOAD t2, OFFSET_EPC(sp)

  // Handle mscratch based on np
  LOAD t0, OFFSET_NP(sp)        // load np
  bnez t0, return_to_user        // if np == USER (1)

  // Return to kernel: keep mscratch = 0
  // Store old sp into a global for later restoration
  LOAD t0, OFFSET_SP(sp)
  la t3, saved_sp_global
  STORE t0, 0(t3)
  j finish_restore

return_to_user:
  // Save kernel stack pointer (ksp) for next trap from user
  // sp currently points to context. After POP and addi, sp = context base.
  // ksp = sp + CONTEXT_SIZE = kernel stack top
  addi t0, sp, CONTEXT_SIZE
  csrw mscratch, t0              // mscratch = ksp

  // Store old sp into global for later restoration
  LOAD t0, OFFSET_SP(sp)
  la t3, saved_sp_global
  STORE t0, 0(t3)

finish_restore:
  csrw mstatus, t1
  csrw mepc, t2

  MAP(REGS, POP)

  // Restore sp from the saved value (in global)
  la t0, saved_sp_global
  LOAD sp, 0(t0)

  mret
