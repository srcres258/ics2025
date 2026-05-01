#include <am.h>
#include <nemu.h>
#include <klib.h>

static AddrSpace kas = {};
static void* (*pgalloc_usr)(int) = NULL;
static void (*pgfree_usr)(void*) = NULL;
static int vme_enable = 0;

static Area segments[] = {      // Kernel memory mappings
  NEMU_PADDR_SPACE
};

#define USER_SPACE RANGE(0x40000000, 0x80000000)

static inline void set_satp(void *pdir) {
  uintptr_t mode = 1ul << (__riscv_xlen - 1);
  asm volatile("csrw satp, %0" : : "r"(mode | ((uintptr_t)pdir >> 12)));
}

static inline uintptr_t get_satp() {
  uintptr_t satp;
  asm volatile("csrr %0, satp" : "=r"(satp));
  return satp << 12;
}

bool vme_init(void* (*pgalloc_f)(int), void (*pgfree_f)(void*)) {
  pgalloc_usr = pgalloc_f;
  pgfree_usr = pgfree_f;

  kas.ptr = pgalloc_f(PGSIZE);

  int i;
  for (i = 0; i < LENGTH(segments); i ++) {
    void *va = segments[i].start;
    for (; va < segments[i].end; va += PGSIZE) {
      map(&kas, va, va, 0);
    }
  }

  set_satp(kas.ptr);
  vme_enable = 1;

  return true;
}

void protect(AddrSpace *as) {
  PTE *updir = (PTE*)(pgalloc_usr(PGSIZE));
  as->ptr = updir;
  as->area = USER_SPACE;
  as->pgsize = PGSIZE;
  // map kernel space
  memcpy(updir, kas.ptr, PGSIZE);
}

void unprotect(AddrSpace *as) {
}

void __am_get_cur_as(Context *c) {
  c->pdir = (vme_enable ? (void *)get_satp() : NULL);
}

void __am_switch(Context *c) {
  if (vme_enable && c->pdir != NULL) {
    set_satp(c->pdir);
  }
}

void map(AddrSpace *as, void *va, void *pa, int prot) {
  PTE *pgdir = (PTE *)as->ptr;
  uintptr_t vpn1 = ((uintptr_t)va >> 22) & 0x3FF;
  uintptr_t vpn0 = ((uintptr_t)va >> 12) & 0x3FF;

  PTE *pde = &pgdir[vpn1];

  if (!(*pde & PTE_V)) {
    PTE *pt = (PTE *)pgalloc_usr(PGSIZE);
    memset(pt, 0, PGSIZE);
    *pde = (((uintptr_t)pt >> 12) << 10) | PTE_V;
  }

  PTE *pt = (PTE *)(((uintptr_t)(*pde >> 10)) << 12);

  uintptr_t flags = PTE_V | PTE_R | PTE_W | PTE_X;

  if (((uintptr_t)va >= (uintptr_t)USER_SPACE.start) &&
      ((uintptr_t)va < (uintptr_t)USER_SPACE.end)) {
    flags = PTE_V | PTE_U;
    if (prot & MMAP_READ)  flags |= PTE_R | PTE_X;
    if (prot & MMAP_WRITE) flags |= PTE_W;
  }

  pt[vpn0] = (((uintptr_t)pa >> 12) << 10) | flags;
}

Context *ucontext(AddrSpace *as, Area kstack, void *entry) {
  Context *cp = (Context *)((uintptr_t)kstack.end - sizeof(Context));
  *cp = (Context){0};
  cp->mepc = (uintptr_t)entry;
  cp->mstatus = 0x1888;  // MPP=M-mode, MIE=1, MPIE=1 (interrupts enabled)
  cp->np = 1;             // USER process
  cp->pdir = as->ptr;
  return cp;
}
