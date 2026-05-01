#include <common.h>
#include <memory.h>
#include <fs.h>
#include <proc.h>
#include "syscall.h"

struct timeval {
  long tv_sec;
  long tv_usec;
};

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

static const char *whence_name(int whence) {
  static const char *names[] = {
    [SEEK_SET] = "SEEK_SET",
    [SEEK_CUR] = "SEEK_CUR",
    [SEEK_END] = "SEEK_END",
  };
  if (whence >= 0 && whence < 3) return names[whence];
  return "???";
}

void do_syscall(Context *c) {
  uintptr_t a[4];
  a[0] = c->GPR1;
  a[1] = c->GPR2;
  a[2] = c->GPR3;
  a[3] = c->GPR4;

  const char *name = (a[0] < sizeof(syscall_names) / sizeof(syscall_names[0])
                      && syscall_names[a[0]] != NULL)
                     ? syscall_names[a[0]] : NULL;

  switch (a[0]) {
    case SYS_open:
      printf("[strace] %s(\"%s\", %d, %d)",
             name, (const char *)a[1], (int)a[2], (int)a[3]);
      break;
    case SYS_read:
    case SYS_write:
      printf("[strace] %s(%s, %p, %d)",
             name, fd_name((int)a[1]), (void *)a[2], (int)a[3]);
      break;
    case SYS_close:
      printf("[strace] %s(%s)",
             name, fd_name((int)a[1]));
      break;
    case SYS_lseek:
      printf("[strace] %s(%s, %d, %s)",
             name, fd_name((int)a[1]), (int)a[2],
             whence_name((int)a[3]));
      break;
    case SYS_brk:
      printf("[strace] %s(%p)", name, (void *)a[1]);
      break;
    case SYS_exit:
      printf("[strace] %s(%d)", name, (int)a[1]);
      break;
    case SYS_yield:
      printf("[strace] %s()", name);
      break;
    case SYS_gettimeofday:
      printf("[strace] %s(%p, %p)", name, (void *)a[1], (void *)a[2]);
      break;
    case SYS_execve:
      printf("[strace] %s(\"%s\", %p, %p)", name, (const char *)a[1], (void *)a[2], (void *)a[3]);
      break;
    default:
      if (name) {
        printf("[strace] %s(%d, %d, %d)",
               name, (int)a[1], (int)a[2], (int)a[3]);
      } else {
        printf("[strace] syscall_%d(%d, %d, %d)",
               (int)a[0], (int)a[1], (int)a[2], (int)a[3]);
      }
      break;
  }

  switch (a[0]) {
    case SYS_yield: yield(); c->GPRx = 0; break;
    case SYS_exit: {
      printf(" -> exit(%d)\n", (int)a[1]);
      a[1] = (uintptr_t)"/bin/nterm";
      a[2] = 0;
      a[3] = 0;
    } // fall through to SYS_execve
    case SYS_execve: {
      int fd = fs_open((const char *)a[1], 0, 0);
      if (fd < 0) {
        c->GPRx = -2;
        break;
      }
      fs_close(fd);
      context_uload(current, (const char *)a[1], (char *const *)a[2], (char *const *)a[3]);
      c->mepc = current->cp->mepc;
      c->mstatus = current->cp->mstatus;
      c->GPRx = current->cp->GPRx;
      break;
    }
    case SYS_open:  c->GPRx = fs_open((const char *)a[1], (int)a[2], (int)a[3]); break;
    case SYS_read:  c->GPRx = fs_read((int)a[1], (void *)a[2], (int)a[3]); break;
    case SYS_write: c->GPRx = fs_write((int)a[1], (const void *)a[2], (int)a[3]); break;
    case SYS_close: c->GPRx = fs_close((int)a[1]); break;
    case SYS_lseek: c->GPRx = fs_lseek((int)a[1], (int)a[2], (int)a[3]); break;
    case SYS_brk: c->GPRx = mm_brk((int)a[1]); break;
    case SYS_gettimeofday: {
      uint64_t us = io_read(AM_TIMER_UPTIME).us;

      if (a[1] != 0) {
        struct timeval *tv = (struct timeval *)a[1];
        tv->tv_sec  = us / 1000000;
        tv->tv_usec = us % 1000000;
      }
      c->GPRx = 0;
      break;
    }
    default: printf(" -> ???\n"); panic("Unhandled syscall ID = %d", (int)a[0]);
  }

  switch (a[0]) {
    case SYS_open:
      printf(" = %s(%d)\n", fd_name((int)c->GPRx), (int)c->GPRx);
      break;
    case SYS_yield:
      break;
    default:
      printf(" = %d\n", (int)c->GPRx);
      break;
  }
}
