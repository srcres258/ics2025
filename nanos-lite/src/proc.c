#include <proc.h>

#define MAX_NR_PROC 4

static PCB pcb[MAX_NR_PROC] __attribute__((used)) = {};
static PCB pcb_boot = {};
PCB *current = NULL;

void switch_boot_pcb() {
  current = &pcb_boot;
}

void context_kload(PCB *pcb, void (*entry)(void *), void *arg) {
  Area kstack = RANGE(pcb->stack, pcb->stack + STACK_SIZE);
  pcb->cp = kcontext(kstack, entry, arg);
}

void hello_fun(void *arg) {
  int j = 1;
  int id = (int)(uintptr_t)arg;
  while (1) {
    if (j % 1000 == 0) {
      Log("Hello World from Nanos-lite with id '%d' for the %dth time!", id, j);
    }
    j ++;
    yield();
  }
}

void init_proc() {
  char *argv[] = {"/bin/nterm", NULL};
  char *envp[] = {"PATH=/bin:/usr/bin", NULL};
  context_uload(&pcb[0], "/bin/nterm", argv, envp);
  context_kload(&pcb[1], hello_fun, (void *)1);
  switch_boot_pcb();

  Log("Initializing processes...");
}

Context* schedule(Context *prev) {
  current->cp = prev;
  current = (current == &pcb[0] ? &pcb[1] : &pcb[0]);
  return current->cp;
}
