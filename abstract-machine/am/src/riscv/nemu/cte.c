#include <am.h>
#include <riscv/riscv.h>
#include <klib.h>

static Context* (*user_handler)(Event, Context*) = NULL;

// Global variables used by trap.S for kernel stack switching
// np_global: next privilege (0=KERNEL, 1=USER), set in __am_asm_trap
// saved_sp_global: temporary storage for old sp during context restore
uintptr_t np_global = 0;
uintptr_t saved_sp_global = 0;

void __am_get_cur_as(Context *c);
void __am_switch(Context *c);

Context* __am_irq_handle(Context *c) {
  __am_get_cur_as(c);
  if (user_handler) {
    Event ev = {0};
    switch (c->mcause) {
      case 11: // Machine environment call (ecall)
        if (c->GPR1 == (uintptr_t)-1) {
          ev.event = EVENT_YIELD;
        } else {
          ev.event = EVENT_SYSCALL;
        }
        c->mepc += 4; // skip the ecall instruction on return
        break;
      case 0x80000007: // Machine timer interrupt
        ev.event = EVENT_IRQ_TIMER;
        break;
      default: ev.event = EVENT_ERROR; break;
    }

    c = user_handler(ev, c);
    assert(c != NULL);
  }
  __am_switch(c);

  return c;
}

extern void __am_asm_trap(void);

bool cte_init(Context*(*handler)(Event, Context*)) {
  // Initialize mscratch = 0 (we are currently in kernel mode)
  asm volatile("csrw mscratch, zero");

  // initialize exception entry
  asm volatile("csrw mtvec, %0" : : "r"(__am_asm_trap));

  // register event handler
  user_handler = handler;

  return true;
}

Context *kcontext(Area kstack, void (*entry)(void *), void *arg) {
  Context *cp = (Context*)((uintptr_t)kstack.end - sizeof(Context));
  *cp = (Context){0};
  cp->mepc = (uintptr_t)entry;
  cp->mstatus = 0x1888;  // MPP=M-mode, MIE=1, MPIE=1 (interrupts enabled)
  cp->np = 0;             // KERNEL thread
  cp->gpr[2] = (uintptr_t)kstack.end;  // initial sp = kernel stack top
  return cp;
}

void yield() {
#ifdef __riscv_e
  asm volatile("li a5, -1; ecall");
#else
  asm volatile("li a7, -1; ecall");
#endif
}

bool ienabled() {
  return false;
}

void iset(bool enable) {
}
