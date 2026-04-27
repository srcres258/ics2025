#include <common.h>
#include <ftrace.h>
#include <elf.h>
#include <string.h>

#ifdef CONFIG_FTRACE

#define MAX_ELF_FILES 8
#define MAX_SYMBOLS 4096
#define MAX_CALL_DEPTH 256

typedef struct {
  vaddr_t addr;
  size_t size;
  const char *name;
} FuncSymbol;

static FuncSymbol funcs[MAX_SYMBOLS];
static int func_cnt = 0;

static char *strtab_bufs[MAX_ELF_FILES];
static int strtab_buf_cnt = 0;

static vaddr_t call_stack[MAX_CALL_DEPTH];
static int call_depth = 0;

static int func_cmp(const void *a, const void *b) {
  vaddr_t addr_a = ((const FuncSymbol *)a)->addr;
  vaddr_t addr_b = ((const FuncSymbol *)b)->addr;
  if (addr_a < addr_b) return -1;
  if (addr_a > addr_b) return 1;
  return 0;
}

static const char *find_func_name(vaddr_t addr) {
  int l = 0, r = func_cnt - 1;
  while (l <= r) {
    int m = (l + r) / 2;
    if (addr < funcs[m].addr) {
      r = m - 1;
    } else if (addr >= funcs[m].addr + funcs[m].size) {
      l = m + 1;
    } else {
      return funcs[m].name;
    }
  }
  return NULL;
}

void init_ftrace(const char *elf_file) {
  if (elf_file == NULL) {
    Log("ftrace: no ELF file specified, disabled");
    return;
  }

  FILE *fp = fopen(elf_file, "rb");
  if (fp == NULL) {
    Log("ftrace: cannot open '%s', disabled", elf_file);
    return;
  }

  /* Read ELF header */
  Elf32_Ehdr ehdr;
  if (fread(&ehdr, sizeof(ehdr), 1, fp) != 1) {
    Log("ftrace: failed to read ELF header");
    fclose(fp);
    return;
  }

  if (memcmp(ehdr.e_ident, ELFMAG, SELFMAG) != 0) {
    Log("ftrace: not a valid ELF file");
    fclose(fp);
    return;
  }

  /* Read section headers */
  size_t shoff = ehdr.e_shoff;
  int shnum = ehdr.e_shnum;
  int shentsize = ehdr.e_shentsize;

  Elf32_Shdr *shdr = (Elf32_Shdr *)malloc(shnum * shentsize);
  if (shdr == NULL) {
    Log("ftrace: malloc failed for section headers");
    fclose(fp);
    return;
  }

  fseek(fp, shoff, SEEK_SET);
  if (fread(shdr, shentsize, shnum, fp) != (size_t)shnum) {
    Log("ftrace: failed to read section headers");
    free(shdr);
    fclose(fp);
    return;
  }

  /* Find .symtab and its linked .strtab */
  Elf32_Sym *symtab = NULL;
  int symtab_cnt = 0;
  char *sym_strtab = NULL;

  for (int i = 0; i < shnum; i++) {
    if (shdr[i].sh_type == SHT_SYMTAB) {
      /* .symtab section */
      size_t sym_size = shdr[i].sh_size;
      symtab_cnt = sym_size / shdr[i].sh_entsize;

      symtab = (Elf32_Sym *)malloc(sym_size);
      if (symtab == NULL) {
        Log("ftrace: malloc failed for symtab");
        free(shdr);
        fclose(fp);
        return;
      }

      fseek(fp, shdr[i].sh_offset, SEEK_SET);
      if (fread(symtab, sym_size, 1, fp) != 1) {
        Log("ftrace: failed to read symtab");
        free(symtab);
        free(shdr);
        fclose(fp);
        return;
      }

      /* .strtab section is linked via sh_link */
      int strtab_idx = shdr[i].sh_link;
      if (strtab_idx < shnum) {
        size_t strtab_sz = shdr[strtab_idx].sh_size;
        char *new_strtab = (char *)malloc(strtab_sz);
        if (new_strtab != NULL) {
          fseek(fp, shdr[strtab_idx].sh_offset, SEEK_SET);
          fread(new_strtab, strtab_sz, 1, fp);
          sym_strtab = new_strtab;
          /* Keep the strtab buffer alive (symbols' name pointers reference it) */
          if (strtab_buf_cnt < MAX_ELF_FILES) {
            strtab_bufs[strtab_buf_cnt++] = new_strtab;
          }
        }
      }
      break;
    }
  }

  if (symtab == NULL || sym_strtab == NULL) {
    Log("ftrace: no symbol table found in '%s'", elf_file);
    free(symtab);
    if (sym_strtab != NULL) free(sym_strtab);
    free(shdr);
    fclose(fp);
    return;
  }

  /* Collect FUNC symbols and append to the global list */
  int prev_cnt = func_cnt;
  int added = 0;
  for (int i = 0; i < symtab_cnt && prev_cnt + added < MAX_SYMBOLS; i++) {
    if (ELF32_ST_TYPE(symtab[i].st_info) == STT_FUNC &&
        symtab[i].st_value != 0 &&
        symtab[i].st_size != 0) {
      funcs[prev_cnt + added].addr = symtab[i].st_value;
      funcs[prev_cnt + added].size = symtab[i].st_size;
      funcs[prev_cnt + added].name = sym_strtab + symtab[i].st_name;
      added++;
    }
  }
  func_cnt = prev_cnt + added;

  /* Sort merged table by address for binary search */
  qsort(funcs, func_cnt, sizeof(FuncSymbol), func_cmp);

  Log("ftrace: loaded %d function symbols from '%s' (total: %d)", added, elf_file, func_cnt);

  free(symtab);
  free(shdr);
  fclose(fp);

  /* Print function list for debugging */
  IFDEF(CONFIG_FTRACE, 
    for (int i = 0; i < func_cnt; i++) {
      Log("ftrace:   " FMT_WORD " - " FMT_WORD "  %s",
          funcs[i].addr, (vaddr_t)(funcs[i].addr + funcs[i].size - 1), funcs[i].name);
    }
  );
}

static void ftrace_log_call(vaddr_t pc, vaddr_t target) {
  const char *caller_name = find_func_name(pc);
  const char *callee_name = find_func_name(target);

  if (caller_name == NULL) caller_name = "???";
  if (callee_name == NULL) callee_name = "???";

  /* Output with indentation */
  for (int i = 0; i < call_depth; i++) {
    log_write("  ");
  }
  log_write(FMT_WORD ": call [%s@" FMT_WORD "]\n", pc, callee_name, target);

  /* Push return address to call stack */
  if (call_depth < MAX_CALL_DEPTH) {
    call_stack[call_depth++] = pc;
  }
}

static void ftrace_log_ret(vaddr_t pc) {
  const char *func_name = find_func_name(pc);

  if (func_name == NULL) func_name = "???";

  /* Pop from call stack (decrease depth before output so indentation matches) */
  if (call_depth > 0) {
    call_depth--;
  }

  /* Output with indentation */
  for (int i = 0; i < call_depth; i++) {
    log_write("  ");
  }
  log_write(FMT_WORD ": ret  [%s]\n", pc, func_name);
}

void ftrace_check(vaddr_t pc, vaddr_t dnpc, uint32_t inst) {
  uint32_t opcode = inst & 0x7f;
  int rd = (inst >> 7) & 0x1f;

  if (opcode == 0x6f) {
    /* JAL: jump and link */
    if (rd != 0) {
      /* Call (return address saved to rd) */
      ftrace_log_call(pc, dnpc);
    }
  } else if (opcode == 0x67) {
    /* JALR: jump and link register */
    int funct3 = (inst >> 12) & 0x7;
    if (funct3 == 0) {
      if (rd != 0) {
        /* Indirect call (return address saved to rd) */
        ftrace_log_call(pc, dnpc);
      } else {
        /* rd = x0: no return address saved.
         * Need to distinguish:
         *   - jalr x0, x1, imm : canonical ret (return to ra)
         *   - jalr x0, rs, imm (rs != x1) : tail call / register jump
         */
        int rs1 = (inst >> 15) & 0x1f;
        if (rs1 == 1) {
          /* ret: jalr x0, x1, imm */
          ftrace_log_ret(pc);
        } else {
          /* Tail call: leaving current function, entering new one.
           * Log as ret then call to keep depth tracking correct.
           */
          ftrace_log_ret(pc);
          ftrace_log_call(pc, dnpc);
        }
      }
    }
  }
}

#endif
