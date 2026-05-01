/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <isa.h>
#include <cpu/cpu.h>
#include <cpu/difftest.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <memory/paddr.h>
#include "sdb.h"

static int is_batch_mode = false;

void init_regex();
void init_wp_pool();

/* We use the `readline' library to provide more flexibility to read from stdin. */
static char* rl_gets() {
  static char *line_read = NULL;

  if (line_read) {
    free(line_read);
    line_read = NULL;
  }

  line_read = readline("(nemu) ");

  if (line_read && *line_read) {
    add_history(line_read);
  }

  return line_read;
}

static int cmd_c(char *args) {
  cpu_exec(-1);
  return 0;
}

static int cmd_si(char *args) {
  int n = 1;
  if (args != NULL) {
    char *arg = strtok(args, " ");
    if (arg != NULL) {
      char *endptr;
      long val = strtol(arg, &endptr, 10);
      if (*endptr != '\0' || val < 0) {
        printf("Usage: si [N]\n");
        return 0;
      }
      n = (int)val;
    }
  }
  cpu_exec(n);
  return 0;
}

static int cmd_q(char *args) {
  nemu_state.state = NEMU_QUIT;
  return -1;
}

static int cmd_help(char *args);
static int cmd_si(char *args);
static int cmd_info(char *args);
static int cmd_p(char *args);
static int cmd_x(char *args);
static int cmd_w(char *args);
static int cmd_d(char *args);
static int cmd_attach(char *args);
static int cmd_detach(char *args);
static int cmd_save(char *args);
static int cmd_load(char *args);
extern void wp_display();

static struct {
  const char *name;
  const char *description;
  int (*handler) (char *);
} cmd_table [] = {
  { "help", "Display information about all supported commands", cmd_help },
  { "c", "Continue the execution of the program", cmd_c },
  { "si", "Execute N instructions stepwise", cmd_si },
  { "q", "Exit NEMU", cmd_q },
  { "info", "Print program state: r (registers), w (watchpoints)", cmd_info },
  { "p", "Evaluate expression and print result", cmd_p },
  { "x", "Scan memory starting from EXPR", cmd_x },
  { "w", "Set watchpoint on expression", cmd_w },
  { "d", "Delete watchpoint N", cmd_d },
  { "attach", "Attach to DiffTest (resume comparison with reference)", cmd_attach },
  { "detach", "Detach from DiffTest (pause comparison with reference)", cmd_detach },
  { "save", "Save snapshot to PATH", cmd_save },
  { "load", "Load snapshot from PATH", cmd_load },

};

#define NR_CMD ARRLEN(cmd_table)

static int cmd_help(char *args) {
  /* extract the first argument */
  char *arg = strtok(NULL, " ");
  int i;

  if (arg == NULL) {
    /* no argument given */
    for (i = 0; i < NR_CMD; i ++) {
      printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
    }
  }
  else {
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(arg, cmd_table[i].name) == 0) {
        printf("%s - %s\n", cmd_table[i].name, cmd_table[i].description);
        return 0;
      }
    }
    printf("Unknown command '%s'\n", arg);
  }
  return 0;
}

static int cmd_info(char *args) {
  if (args == NULL) {
    printf("Usage: info SUBCOMMAND\nSupported: r, w\n");
    return 0;
  }

  char *subcmd = strtok(args, " ");
  if (subcmd == NULL) {
    printf("Usage: info SUBCOMMAND\nSupported: r, w\n");
    return 0;
  }

  if (strcmp(subcmd, "r") == 0) {
    isa_reg_display();
  }
  else if (strcmp(subcmd, "w") == 0) {
    wp_display();
  }
  else {
    printf("Unknown info subcommand '%s'\n", subcmd);
  }

  return 0;
}

static int cmd_p(char *args) {
  if (args == NULL) {
    printf("Usage: p EXPR\n");
    return 0;
  }

  bool success = true;
  word_t val = expr(args, &success);
  if (success) {
    printf(FMT_WORD "\n", val);
  } else {
    printf("Invalid expression: %s\n", args);
  }

  return 0;
}

static int cmd_x(char *args) {
  if (args == NULL) {
    printf("Usage: x N EXPR\n");
    return 0;
  }

  char *n_str = strtok(args, " ");
  if (n_str == NULL) {
    printf("Usage: x N EXPR\n");
    return 0;
  }

  char *endptr = NULL;
  long n = strtol(n_str, &endptr, 10);
  if (*endptr != '\0' || n <= 0) {
    printf("Usage: x N EXPR\n");
    return 0;
  }

  char *expr_str = n_str + strlen(n_str) + 1;
  while (*expr_str == ' ') {
    expr_str++;
  }
  if (*expr_str == '\0') {
    printf("Usage: x N EXPR\n");
    return 0;
  }

  bool success = true;
  paddr_t addr = expr(expr_str, &success);
  if (!success) {
    printf("Invalid expression\n");
    return 0;
  }

  if (n > 64) {
    n = 64;
  }

  for (long i = 0; i < n; i++) {
    paddr_t cur = addr + (paddr_t)(i * 4);
    if (!in_pmem(cur)) {
      printf("out of bound at " FMT_PADDR "\n", cur);
      break;
    }

    if (i % 4 == 0) {
      printf(FMT_PADDR ":", cur);
    }

    word_t data = paddr_read(cur, 4);
    printf("  " FMT_WORD, data);

    if (i % 4 == 3 || i == n - 1) {
      printf("\n");
    }
  }

  return 0;
}

static int cmd_w(char *args) {
  if (args == NULL) {
    printf("Usage: w EXPR\n");
    return 0;
  }

  bool success = true;
  word_t val = expr(args, &success);
  if (!success) {
    printf("Invalid expression\n");
    return 0;
  }

  WP *wp = wp_alloc();
  if (wp == NULL) {
    printf("Watchpoint pool exhausted (max 32)\n");
    return 0;
  }

  strncpy(wp->expr_str, args, sizeof(wp->expr_str) - 1);
  wp->expr_str[sizeof(wp->expr_str) - 1] = '\0';
  wp->old_value = val;

  printf("Watchpoint %d: %s = " FMT_WORD "\n", wp->NO, wp->expr_str, wp->old_value);
  return 0;
}

static int cmd_d(char *args) {
  if (args == NULL) {
    printf("Usage: d N (delete watchpoint N)\n");
    return 0;
  }

  char *endptr = NULL;
  long no = strtol(args, &endptr, 10);
  while (*endptr == ' ') {
    endptr++;
  }
  if (endptr == args || *endptr != '\0') {
    printf("Usage: d N (delete watchpoint N)\n");
    return 0;
  }

  WP *wp = wp_find((int)no);
  if (wp == NULL) {
    printf("No watchpoint %d\n", (int)no);
    return 0;
  }

  wp_free(wp);
  printf("Watchpoint %d deleted\n", (int)no);
  return 0;
}

static int cmd_attach(char *args) {
  difftest_attach();
  return 0;
}

static int cmd_detach(char *args) {
  difftest_detach();
  return 0;
}

static int cmd_save(char *args) {
  if (args == NULL) {
    printf("Usage: save PATH\n");
    return 0;
  }

  char *path = strtok(args, " ");
  if (path == NULL) {
    printf("Usage: save PATH\n");
    return 0;
  }

  FILE *fp = fopen(path, "wb");
  if (fp == NULL) {
    printf("Failed to open file '%s' for writing\n", path);
    return 0;
  }

  fwrite(&nemu_state, sizeof(nemu_state), 1, fp);
  fwrite(&cpu, sizeof(cpu), 1, fp);
  fwrite(guest_to_host(PMEM_LEFT), CONFIG_MSIZE, 1, fp);
  wp_save(fp);
  extern uint64_t g_nr_guest_inst;
  fwrite(&g_nr_guest_inst, sizeof(g_nr_guest_inst), 1, fp);

  fclose(fp);
  printf("Snapshot saved to '%s'\n", path);
  return 0;
}

static int cmd_load(char *args) {
  if (args == NULL) {
    printf("Usage: load PATH\n");
    return 0;
  }

  char *path = strtok(args, " ");
  if (path == NULL) {
    printf("Usage: load PATH\n");
    return 0;
  }

  FILE *fp = fopen(path, "rb");
  if (fp == NULL) {
    printf("Failed to open file '%s' for reading\n", path);
    return 0;
  }

  fread(&nemu_state, sizeof(nemu_state), 1, fp);
  fread(&cpu, sizeof(cpu), 1, fp);
  fread(guest_to_host(PMEM_LEFT), CONFIG_MSIZE, 1, fp);
  wp_load(fp);
  extern uint64_t g_nr_guest_inst;
  fread(&g_nr_guest_inst, sizeof(g_nr_guest_inst), 1, fp);

  fclose(fp);
  printf("Snapshot loaded from '%s'\n", path);
  return 0;
}

void sdb_set_batch_mode() {
  is_batch_mode = true;
}

void sdb_mainloop() {
  if (is_batch_mode) {
    cmd_c(NULL);
    return;
  }

  for (char *str; (str = rl_gets()) != NULL; ) {
    char *str_end = str + strlen(str);

    /* extract the first token as the command */
    char *cmd = strtok(str, " ");
    if (cmd == NULL) { continue; }

    /* treat the remaining string as the arguments,
     * which may need further parsing
     */
    char *args = cmd + strlen(cmd) + 1;
    if (args >= str_end) {
      args = NULL;
    }

#ifdef CONFIG_DEVICE
    extern void sdl_clear_event_queue();
    sdl_clear_event_queue();
#endif

    int i;
    for (i = 0; i < NR_CMD; i ++) {
      if (strcmp(cmd, cmd_table[i].name) == 0) {
        if (cmd_table[i].handler(args) < 0) { return; }
        break;
      }
    }

    if (i == NR_CMD) { printf("Unknown command '%s'\n", cmd); }
  }
}

void init_sdb() {
  /* Compile the regular expressions. */
  init_regex();

  /* Initialize the watchpoint pool. */
  init_wp_pool();
}
