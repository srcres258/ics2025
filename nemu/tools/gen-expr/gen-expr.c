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

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <assert.h>
#include <string.h>

// this should be enough
static char buf[65536] = {};
static char code_buf[65536 + 128] = {}; // a little larger than `buf`
static char *code_format =
"#include <stdio.h>\n"
"int main() { "
"  unsigned result = %s; "
"  printf(\"%%u\", result); "
"  return 0; "
"}";

static int buf_pos;

static inline void gen_space() {
  if (rand() % 3 == 0) {
    int n = rand() % 3 + 1;
    for (int j = 0; j < n; j++) {
      buf[buf_pos++] = ' ';
    }
  }
}

static void gen_num() {
  /* use 'u' suffix to force unsigned arithmetic in the generated C code,
   * avoiding signed integer overflow undefined behaviour.
   * NEMU's expression test runner strips these 'u' suffixes before parsing. */
  uint32_t val = rand();
  if (rand() % 2) {
    buf_pos += sprintf(buf + buf_pos, "0x%xu", val);
  } else {
    buf_pos += sprintf(buf + buf_pos, "%uu", val);
  }
}

static void gen_rand_op() {
  static const char *ops[] = {
    "+", "-", "*", "/", "%",
    "==", "!=", "<", ">", "<=", ">=",
    "<<", ">>",
    "&", "|", "^",
    "&&", "||"
  };
  gen_space();
  buf_pos += sprintf(buf + buf_pos, "%s", ops[rand() % (sizeof(ops) / sizeof(ops[0]))]);
  gen_space();
}

#define MAX_DEPTH 10
static int depth = 0;

static void gen_rand_expr() {
  depth ++;

  if (depth > MAX_DEPTH) {
    gen_num();
    depth --;
    return;
  }

  switch (rand() % 3) {
    case 0: /* terminal: number */
      gen_num();
      break;
    case 1: /* parenthesized sub-expression */
      buf_pos += sprintf(buf + buf_pos, "(");
      gen_rand_expr();
      buf_pos += sprintf(buf + buf_pos, ")");
      break;
    default: /* binary operation */
      gen_rand_expr();
      gen_rand_op();
      gen_rand_expr();
      break;
  }

  depth --;
}

int main(int argc, char *argv[]) {
  int seed = time(0);
  srand(seed);
  int loop = 1;
  if (argc > 1) {
    sscanf(argv[1], "%d", &loop);
  }
  int i;
  for (i = 0; i < loop; i ++) {
    buf_pos = 0;
    buf[0] = '\0';
    gen_rand_expr();
    buf[buf_pos] = '\0';

    sprintf(code_buf, code_format, buf);

    FILE *fp = fopen("/tmp/.code.c", "w");
    assert(fp != NULL);
    fputs(code_buf, fp);
    fclose(fp);

    int ret = system("gcc /tmp/.code.c -o /tmp/.expr 2>/dev/null");
    if (ret != 0) continue;

    fp = popen("/tmp/.expr", "r");
    assert(fp != NULL);

    unsigned result;
    ret = fscanf(fp, "%u", &result);
    pclose(fp);

    /* skip expressions that caused runtime failure (e.g. division by zero) */
    if (ret != 1) continue;

    printf("%u %s\n", result, buf);
  }
  return 0;
}
