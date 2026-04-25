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
#include <memory/paddr.h>

/* We use the POSIX regex functions to process regular expressions.
 * Type 'man regex' for more information about POSIX regex functions.
 */
#include <regex.h>

enum {
  TK_NOTYPE = 256, TK_EQ,
  TK_NEQ, TK_AND, TK_OR,
  TK_LE, TK_GE, TK_SHL, TK_SHR,
  TK_NUM, TK_REG, TK_DEREF,

  /* TODO: Add more token types */

};

static struct rule {
  const char *regex;
  int token_type;
} rules[] = {

  /* TODO: Add more rules.
   * Pay attention to the precedence level of different rules.
   */

  {" +", TK_NOTYPE},                   // spaces
  {"==", TK_EQ},                       // equal
  {"!=", TK_NEQ},                      // not equal
  {"&&", TK_AND},                      // logical and
  {"\\|\\|", TK_OR},                  // logical or
  {"<=", TK_LE},                       // less equal
  {">=", TK_GE},                       // greater equal
  {"<<", TK_SHL},                      // shift left
  {">>", TK_SHR},                      // shift right
  {"0[xX][0-9a-fA-F]+", TK_NUM},       // hex number
  {"[0-9]+", TK_NUM},                  // decimal number
  {"\\$[a-zA-Z_][a-zA-Z0-9_]*", TK_REG}, // register
  {"\\+", '+'},                        // plus
  {"-", '-'},                          // minus
  {"\\*", '*'},                        // multiply / dereference
  {"/", '/'},                          // divide
  {"%", '%'},                          // modulo
  {"\\(", '('},                        // left parenthesis
  {"\\)", ')'},                        // right parenthesis
  {"<", '<'},                          // less than
  {">", '>'},                          // greater than
  {"&", '&'},                          // bitwise and
  {"\\|", '|'},                        // bitwise or
  {"\\^", '^'},                        // bitwise xor
  {"~", '~'},                          // bitwise not
  {"!", '!'},                          // logical not
};

#define NR_REGEX ARRLEN(rules)

static regex_t re[NR_REGEX] = {};

/* Rules are used for many times.
 * Therefore we compile them only once before any usage.
 */
void init_regex() {
  int i;
  char error_msg[128];
  int ret;

  for (i = 0; i < NR_REGEX; i ++) {
    ret = regcomp(&re[i], rules[i].regex, REG_EXTENDED);
    if (ret != 0) {
      regerror(ret, &re[i], error_msg, 128);
      panic("regex compilation failed: %s\n%s", error_msg, rules[i].regex);
    }
  }
}

typedef struct token {
  int type;
  char str[32];
} Token;

static Token tokens[1024] __attribute__((used)) = {};
static int nr_token __attribute__((used))  = 0;

static bool make_token(char *e) {
  int position = 0;
  int i;
  regmatch_t pmatch;

  nr_token = 0;

  while (e[position] != '\0') {
    /* Try all rules one by one. */
    for (i = 0; i < NR_REGEX; i ++) {
      if (regexec(&re[i], e + position, 1, &pmatch, 0) == 0 && pmatch.rm_so == 0) {
        char *substr_start = e + position;
        int substr_len = pmatch.rm_eo;

        Log("match rules[%d] = \"%s\" at position %d with len %d: %.*s",
            i, rules[i].regex, position, substr_len, substr_len, substr_start);

        position += substr_len;

        /* TODO: Now a new token is recognized with rules[i]. Add codes
         * to record the token in the array `tokens'. For certain types
         * of tokens, some extra actions should be performed.
         */

        switch (rules[i].token_type) {
          case TK_NOTYPE: break;
          default: {
            Assert(nr_token < ARRLEN(tokens), "too many tokens");
            tokens[nr_token].type = rules[i].token_type;
            int copy_len = substr_len < (int)sizeof(tokens[nr_token].str) - 1
              ? substr_len
              : (int)sizeof(tokens[nr_token].str) - 1;
            strncpy(tokens[nr_token].str, substr_start, copy_len);
            tokens[nr_token].str[copy_len] = '\0';
            nr_token ++;
            break;
          }
        }

        break;
      }
    }

    if (i == NR_REGEX) {
      printf("no match at position %d\n%s\n%*.s^\n", position, e, position, "");
      return false;
    }
  }

  return true;
}

static bool check_parentheses(int p, int q) {
  if (p > q || tokens[p].type != '(' || tokens[q].type != ')') {
    return false;
  }

  int paren_depth = 0;
  for (int i = p; i <= q; i++) {
    if (tokens[i].type == '(') {
      paren_depth++;
    }
    else if (tokens[i].type == ')') {
      paren_depth--;
      if (paren_depth < 0) {
        return false;
      }
      if (paren_depth == 0 && i < q) {
        return false;
      }
    }
  }

  return paren_depth == 0;
}

static bool is_unary_op(int p, int q, int op_idx) {
  (void)q;
  int type = tokens[op_idx].type;

  if (type == '!' || type == '~' || type == TK_DEREF) {
    return true;
  }

  if (type != '+' && type != '-' && type != '*') {
    return false;
  }

  if (op_idx == p) {
    return true;
  }

  int prev = tokens[op_idx - 1].type;
  switch (prev) {
    case '+': case '-': case '*': case '/': case '%':
    case '<': case '>':
    case '&': case '|': case '^':
    case '!': case '~':
    case TK_EQ: case TK_NEQ:
    case TK_AND: case TK_OR:
    case TK_LE: case TK_GE:
    case TK_SHL: case TK_SHR:
      return true;
    default:
      return prev == '(';
  }
}

static int precedence_of(int p, int q, int idx) {
  int type = tokens[idx].type;
  if (is_unary_op(p, q, idx)) {
    if (type == '+' || type == '-' || type == '*' || type == '!' || type == '~' || type == TK_DEREF) {
      return 1;
    }
  }

  switch (type) {
    case '*': case '/': case '%': return 2;
    case '+': case '-': return 3;
    case TK_SHL: case TK_SHR: return 4;
    case '<': case '>': case TK_LE: case TK_GE: return 5;
    case TK_EQ: case TK_NEQ: return 6;
    case '&': return 7;
    case '^': return 8;
    case '|': return 9;
    case TK_AND: return 10;
    case TK_OR: return 11;
    default: return -1;
  }
}

static int find_main_operator(int p, int q) {
  int paren_depth = 0;
  int best_idx = -1;
  int best_prec = -1;

  for (int i = p; i <= q; i++) {
    int type = tokens[i].type;

    if (type == '(') {
      paren_depth++;
      continue;
    }
    if (type == ')') {
      paren_depth--;
      continue;
    }
    if (paren_depth > 0) {
      continue;
    }

    int prec = precedence_of(p, q, i);
    if (prec < 0) {
      continue;
    }

    if (prec > best_prec || (prec == best_prec && i > best_idx)) {
      best_prec = prec;
      best_idx = i;
    }
  }

  return best_idx;
}

static word_t eval(int p, int q, bool *success) {
  if (!*success) {
    return 0;
  }

  if (p > q) {
    *success = false;
    return 0;
  }

  if (p == q) {
    if (tokens[p].type == TK_NUM) {
      return strtoul(tokens[p].str, NULL, 0);
    }
    if (tokens[p].type == TK_REG) {
      return isa_reg_str2val(tokens[p].str, success);
    }
    *success = false;
    return 0;
  }

  if (check_parentheses(p, q)) {
    return eval(p + 1, q - 1, success);
  }

  int op = find_main_operator(p, q);
  if (op == -1) {
    *success = false;
    return 0;
  }

  if (is_unary_op(p, q, op)) {
    word_t val = eval(op + 1, q, success);
    if (!*success) {
      return 0;
    }

    switch (tokens[op].type) {
      case '-': return -val;
      case '+': return val;
      case '~': return ~val;
      case '!': return !val;
      case '*': case TK_DEREF: return paddr_read(val, sizeof(word_t));
      default:
        *success = false;
        return 0;
    }
  }

  word_t val1 = eval(p, op - 1, success);
  if (!*success) {
    return 0;
  }
  word_t val2 = eval(op + 1, q, success);
  if (!*success) {
    return 0;
  }

  switch (tokens[op].type) {
    case '+': return val1 + val2;
    case '-': return val1 - val2;
    case '*': return val1 * val2;
    case '/':
      if (val2 == 0) {
        *success = false;
        return 0;
      }
      return val1 / val2;
    case '%':
      if (val2 == 0) {
        *success = false;
        return 0;
      }
      return val1 % val2;
    case TK_EQ: return val1 == val2;
    case TK_NEQ: return val1 != val2;
    case TK_AND: return val1 && val2;
    case TK_OR: return val1 || val2;
    case '<': return val1 < val2;
    case '>': return val1 > val2;
    case TK_LE: return val1 <= val2;
    case TK_GE: return val1 >= val2;
    case TK_SHL: return val1 << val2;
    case TK_SHR: return val1 >> val2;
    case '&': return val1 & val2;
    case '|': return val1 | val2;
    case '^': return val1 ^ val2;
    default:
      *success = false;
      return 0;
  }
}


word_t expr(char *e, bool *success) {
  if (!make_token(e)) {
    *success = false;
    return 0;
  }

  /* Convert unary '*' (dereference) to TK_DEREF.
   * '*' is dereference when it appears at the start of the expression,
   * or when the previous token is NOT a value (number, register, or ')'),
   * i.e. when the previous token is an operator or '('.
   */
  for (int i = 0; i < nr_token; i++) {
    if (tokens[i].type == '*' &&
        (i == 0 ||
         (tokens[i - 1].type != TK_NUM &&
          tokens[i - 1].type != TK_REG &&
          tokens[i - 1].type != ')'))) {
      tokens[i].type = TK_DEREF;
    }
  }

  return eval(0, nr_token - 1, success);
}
