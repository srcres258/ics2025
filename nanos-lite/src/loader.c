#include <proc.h>
#include <elf.h>
#include <fs.h>
#include <klib.h>

#ifdef __LP64__
# define Elf_Ehdr Elf64_Ehdr
# define Elf_Phdr Elf64_Phdr
#else
# define Elf_Ehdr Elf32_Ehdr
# define Elf_Phdr Elf32_Phdr
#endif

static uintptr_t loader(PCB *pcb, const char *filename) {
  int fd = fs_open(filename, 0, 0);
  assert(fd >= 0);

  Elf_Ehdr ehdr;
  fs_read(fd, &ehdr, sizeof(Elf_Ehdr));
  assert(memcmp(ehdr.e_ident, ELFMAG, SELFMAG) == 0);

  for (int i = 0; i < ehdr.e_phnum; i++) {
    Elf_Phdr phdr;
    fs_lseek(fd, ehdr.e_phoff + i * ehdr.e_phentsize, SEEK_SET);
    fs_read(fd, &phdr, sizeof(Elf_Phdr));

    if (phdr.p_type == PT_LOAD) {
      uintptr_t seg_va_start = phdr.p_vaddr;
      uintptr_t seg_va_end = seg_va_start + phdr.p_memsz;
      uintptr_t seg_file_end = seg_va_start + phdr.p_filesz;

      for (uintptr_t page_va = ROUNDDOWN(seg_va_start, PGSIZE);
           page_va < ROUNDUP(seg_va_end, PGSIZE);
           page_va += PGSIZE) {
        void *pa = new_page(1);
        memset(pa, 0, PGSIZE);
        map(&pcb->as, (void *)page_va, pa, MMAP_READ | MMAP_WRITE);

        if (page_va < seg_file_end) {
          uintptr_t copy_start = (page_va > seg_va_start) ? page_va : seg_va_start;
          uintptr_t copy_end = (page_va + PGSIZE < seg_file_end) ? (page_va + PGSIZE) : seg_file_end;
          size_t copy_size = copy_end - copy_start;
          size_t pa_offset = copy_start - page_va;
          size_t file_offset = phdr.p_offset + (copy_start - seg_va_start);
          fs_lseek(fd, file_offset, SEEK_SET);
          fs_read(fd, (void *)((uintptr_t)pa + pa_offset), copy_size);
        }
      }
    }
  }

  fs_close(fd);
  return ehdr.e_entry;
}

void context_uload(PCB *pcb, const char *filename, char *const argv[], char *const envp[]) {
  protect(&pcb->as);

  uintptr_t ustack_top = (uintptr_t)pcb->as.area.end;
  const size_t USTACK_SZ = 32 * 1024;
  const size_t USTACK_PAGES = USTACK_SZ / PGSIZE;
  uintptr_t ustack_bottom = ustack_top - USTACK_SZ;

  void *ustack_pa = new_page(USTACK_PAGES);
  memset(ustack_pa, 0, USTACK_PAGES * PGSIZE);
  for (size_t i = 0; i < USTACK_PAGES; i++) {
    map(&pcb->as, (void *)(ustack_bottom + i * PGSIZE),
        (void *)((uintptr_t)ustack_pa + i * PGSIZE), MMAP_READ | MMAP_WRITE);
  }

  uintptr_t entry = loader(pcb, filename);

  int argc = 0, envc = 0;
  if (argv) while (argv[argc]) argc++;
  if (envp) while (envp[envc]) envc++;

  uintptr_t sp = (uintptr_t)ustack_pa + USTACK_SZ;

  uintptr_t str_phys[argc + envc];
  for (int i = argc - 1; i >= 0; i--) {
    size_t len = strlen(argv[i]) + 1;
    sp -= ROUNDUP(len, 4);
    memcpy((void *)sp, argv[i], len);
    str_phys[i] = sp;
  }
  for (int i = envc - 1; i >= 0; i--) {
    size_t len = strlen(envp[i]) + 1;
    sp -= ROUNDUP(len, 4);
    memcpy((void *)sp, envp[i], len);
    str_phys[argc + i] = sp;
  }

  uintptr_t base = sp - sizeof(int) - (argc + 1) * sizeof(char *) - (envc + 1) * sizeof(char *);

  int *pargc = (int *)base;
  *pargc = argc;

  char **pargv = (char **)(base + sizeof(int));
  for (int i = 0; i < argc; i++) {
    pargv[i] = (char *)(ustack_bottom + (str_phys[i] - (uintptr_t)ustack_pa));
  }
  pargv[argc] = NULL;

  char **penvp = (char **)(base + sizeof(int) + (argc + 1) * sizeof(char *));
  for (int i = 0; i < envc; i++) {
    penvp[i] = (char *)(ustack_bottom + (str_phys[argc + i] - (uintptr_t)ustack_pa));
  }
  penvp[envc] = NULL;

  uintptr_t argc_user_va = ustack_bottom + (base - (uintptr_t)ustack_pa);

  Area kstack = RANGE(pcb->stack, pcb->stack + STACK_SIZE);
  pcb->cp = ucontext(&pcb->as, kstack, (void *)entry);
  pcb->cp->GPRx = argc_user_va;
  pcb->cp->gpr[2] = argc_user_va;  // initial user stack pointer

  Log("context_uload: entry=%p, ustack_start=%p, argc=%d, argc@%p",
      entry, (void *)ustack_bottom, argc, (void *)argc_user_va);
}
