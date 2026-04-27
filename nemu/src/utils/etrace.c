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
#include <etrace.h>
#include <isa.h>

#ifdef CONFIG_ETRACE

#define MAX_EXC_STR 32

static const char *excp_name(word_t NO) {
  switch (NO) {
    case  0: return "Instruction address misaligned";
    case  1: return "Instruction access fault";
    case  2: return "Illegal instruction";
    case  3: return "Breakpoint";
    case  4: return "Load address misaligned";
    case  5: return "Load access fault";
    case  6: return "Store/AMO address misaligned";
    case  7: return "Store/AMO access fault";
    case  8: return "Environment call from U-mode";
    case  9: return "Environment call from S-mode";
    case 11: return "Environment call from M-mode";
    case 12: return "Instruction page fault";
    case 13: return "Load page fault";
    case 15: return "Store/AMO page fault";
    default: return "Unknown";
  }
}

void etrace_raise(word_t NO, vaddr_t epc) {
  log_write(FMT_WORD ": excp #%d (%s), mepc=" FMT_WORD ", mtvec=" FMT_WORD "\n",
      epc, NO, excp_name(NO), cpu.mepc, cpu.mtvec);
}

void etrace_ret(vaddr_t pc) {
  log_write(FMT_WORD ": mret -> " FMT_WORD "\n", pc, cpu.mepc);
}

#endif
