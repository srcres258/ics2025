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

#include <common.h>

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

void init_monitor(int, char *[]);
void am_init_monitor();
void engine_start();
int is_exit_status_bad();

const char *get_test_file();
word_t expr(char *e, bool *success);

#ifndef CONFIG_TARGET_AM
/* Strip 'u' suffixes from numbers (added by gen-expr to force unsigned
 * arithmetic in the generated C code). NEMU's tokenizer does not support
 * 'u' suffixes, so they must be removed before calling expr(). */
static void strip_u_suffix(char *s) {
  char *r = s, *w = s;
  while (*r) {
    if (*r == 'u' && r > s) {
      char c = *(r - 1);
      if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) {
        r++;
        continue;
      }
    }
    *w++ = *r++;
  }
  *w = '\0';
}

static void run_expr_test(const char *file) {
  FILE *fp = fopen(file, "r");
  if (fp == NULL) {
    printf("Cannot open test file '%s'\n", file);
    return;
  }

  char line[65536];
  int total = 0, pass = 0;

  while (fgets(line, sizeof(line), fp) != NULL) {
    /* find the space separating result and expression */
    char *space = strchr(line, ' ');
    if (space == NULL) continue;

    *space = '\0';
    unsigned expected = strtoul(line, NULL, 0);
    char *expr_str = space + 1;

    size_t len = strlen(expr_str);
    if (len > 0 && expr_str[len - 1] == '\n') {
      expr_str[len - 1] = '\0';
    }

    strip_u_suffix(expr_str);

    bool success = true;
    word_t result = expr(expr_str, &success);

    total++;
    if (success && result == (word_t)expected) {
      pass++;
    } else {
      printf("FAIL line %d: expected %u, got %s%u  (expr: %s)\n",
             total, expected, success ? "" : "error/", success ? (unsigned)result : 0, expr_str);
    }
  }

  fclose(fp);
  printf("\n%d / %d tests passed.\n", pass, total);
}
#endif

int main(int argc, char *argv[]) {
  /* Initialize the monitor. */
#ifdef CONFIG_TARGET_AM
  am_init_monitor();
#else
  init_monitor(argc, argv);

  const char *test_file = get_test_file();
  if (test_file != NULL) {
    run_expr_test(test_file);
    return 0;
  }
#endif

  /* Start engine. */
  engine_start();

  return is_exit_status_bad();
}
