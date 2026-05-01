#include <common.h>
#include <proc.h>
#include "syscall.h"

extern void do_syscall(Context *c);

static Context* do_event(Event e, Context* c) {
  switch (e.event) {
    case EVENT_YIELD: Log("Event YIELD received"); return schedule(c);
    case EVENT_SYSCALL: do_syscall(c); break;
    case EVENT_IRQ_TIMER: Log("Event IRQ_TIMER received"); return schedule(c);
    default: panic("Unhandled event ID = %d", e.event);
  }

  return c;
}

void init_irq(void) {
  Log("Initializing interrupt/exception handler...");
  cte_init(do_event);
}
