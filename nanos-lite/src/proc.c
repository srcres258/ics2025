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

void init_proc() {
  char *argv[] = {"/bin/nterm", NULL};
  char *envp[] = {"PATH=/bin:/usr/bin", NULL};
  context_uload(&pcb[0], "/bin/nterm", argv, envp);

  char *hello_argv[] = {"/bin/hello", NULL};
  context_uload(&pcb[1], "/bin/hello", hello_argv, envp);

  switch_boot_pcb();

  Log("Initializing processes...");
}

Context* schedule(Context *prev) {
  current->cp = prev;
  current = (current == &pcb[0] ? &pcb[1] : &pcb[0]);
  return current->cp;
}
