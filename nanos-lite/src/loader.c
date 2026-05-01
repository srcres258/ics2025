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
      fs_lseek(fd, phdr.p_offset, SEEK_SET);
      fs_read(fd, (void *)(uintptr_t)phdr.p_vaddr, phdr.p_filesz);
      if (phdr.p_memsz > phdr.p_filesz) {
        memset((void *)(uintptr_t)(phdr.p_vaddr + phdr.p_filesz), 0,
               phdr.p_memsz - phdr.p_filesz);
      }
    }
  }

  fs_close(fd);
  return ehdr.e_entry;
}

/**
 * context_uload() - create a user process context with arguments.
 *
 * Allocates a user stack, copies argc/argv/envp strings and pointer arrays
 * onto it following the PA 4.1 layout convention, and creates a kernel
 * context whose a0 register points to argc on the user stack.
 */
void context_uload(PCB *pcb, const char *filename, char *const argv[], char *const envp[]) {
  uintptr_t entry = loader(pcb, filename);

  uint8_t *ustack = new_page(8);
  uintptr_t sp = (uintptr_t)ustack + 8 * PGSIZE;

  int argc = 0, envc = 0;
  if (argv) while (argv[argc]) argc++;
  if (envp) while (envp[envc]) envc++;

  // Place strings at the top of user stack, growing downward
  uintptr_t str_ptrs[argc + envc];
  for (int i = argc - 1; i >= 0; i--) {
    size_t len = strlen(argv[i]) + 1;
    sp -= ROUNDUP(len, 4);
    memcpy((void *)sp, argv[i], len);
    str_ptrs[i] = sp;
  }
  for (int i = envc - 1; i >= 0; i--) {
    size_t len = strlen(envp[i]) + 1;
    sp -= ROUNDUP(len, 4);
    memcpy((void *)sp, envp[i], len);
    str_ptrs[argc + i] = sp;
  }

  // Layout (low→high): argc | argv[0..argc-1] | NULL | envp[0..envc-1] | NULL
  uintptr_t base = sp - sizeof(int) - (argc + 1) * sizeof(char *) - (envc + 1) * sizeof(char *);

  int *pargc = (int *)base;
  *pargc = argc;

  char **pargv = (char **)(base + sizeof(int));
  for (int i = 0; i < argc; i++) pargv[i] = (char *)str_ptrs[i];
  pargv[argc] = NULL;

  char **penvp = (char **)(base + sizeof(int) + (argc + 1) * sizeof(char *));
  for (int i = 0; i < envc; i++) penvp[i] = (char *)str_ptrs[argc + i];
  penvp[envc] = NULL;

  Area kstack = RANGE(pcb->stack, pcb->stack + STACK_SIZE);
  pcb->cp = kcontext(kstack, (void (*)(void *))entry, NULL);
  pcb->cp->GPRx = (uintptr_t)pargc;

  Log("context_uload: entry=%p, ustack=%p, argc=%d, argc@%p", entry, ustack, argc, pargc);
}

