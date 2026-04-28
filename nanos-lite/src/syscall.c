#include <common.h>
#include <memory.h>
#include <fs.h>
#include "syscall.h"

static const char *syscall_names[] = {
  [SYS_exit]         = "exit",
  [SYS_yield]        = "yield",
  [SYS_open]         = "open",
  [SYS_read]         = "read",
  [SYS_write]        = "write",
  [SYS_kill]         = "kill",
  [SYS_getpid]       = "getpid",
  [SYS_close]        = "close",
  [SYS_lseek]        = "lseek",
  [SYS_brk]          = "brk",
  [SYS_fstat]        = "fstat",
  [SYS_time]         = "time",
  [SYS_signal]       = "signal",
  [SYS_execve]       = "execve",
  [SYS_fork]         = "fork",
  [SYS_link]         = "link",
  [SYS_unlink]       = "unlink",
  [SYS_wait]         = "wait",
  [SYS_times]        = "times",
  [SYS_gettimeofday] = "gettimeofday",
};

void do_syscall(Context *c) {
  uintptr_t a[4];
  a[0] = c->GPR1;
  a[1] = c->GPR2;
  a[2] = c->GPR3;
  a[3] = c->GPR4;

  if (a[0] < sizeof(syscall_names) / sizeof(syscall_names[0]) && syscall_names[a[0]] != NULL) {
    printf("[strace] %s(%d, %d, %d)", syscall_names[a[0]], a[1], a[2], a[3]);
  } else {
    printf("[strace] syscall_%d(%d, %d, %d)", a[0], a[1], a[2], a[3]);
  }

  switch (a[0]) {
    case SYS_yield: yield(); c->GPRx = 0; break;
    case SYS_exit:  printf(" -> exit(%d)\n", a[1]); halt(a[1]); break;
    case SYS_open:  c->GPRx = fs_open((const char *)a[1], a[2], a[3]); break;
    case SYS_read:  c->GPRx = fs_read(a[1], (void *)a[2], a[3]); break;
    case SYS_write: c->GPRx = fs_write(a[1], (const void *)a[2], a[3]); break;
    case SYS_close: c->GPRx = fs_close(a[1]); break;
    case SYS_lseek: c->GPRx = fs_lseek(a[1], a[2], a[3]); break;
    case SYS_brk: c->GPRx = mm_brk(a[1]); break;
    default: printf(" -> ???\n"); panic("Unhandled syscall ID = %d", a[0]);
  }

  printf(" = %d\n", c->GPRx);
}
