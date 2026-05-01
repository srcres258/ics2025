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

#include "sdb.h"
#include <cpu/cpu.h>
#include <isa.h>
#include <stdio.h>

#define NR_WP 32

static WP wp_pool[NR_WP] = {};
static WP *head = NULL, *free_ = NULL;

void init_wp_pool() {
  int i;
  for (i = 0; i < NR_WP; i ++) {
    wp_pool[i].NO = i;
    wp_pool[i].next = (i == NR_WP - 1 ? NULL : &wp_pool[i + 1]);
  }

  head = NULL;
  free_ = wp_pool;
}

WP* wp_alloc() {
  if (free_ == NULL) {
    return NULL;
  }

  WP *wp = free_;
  free_ = free_->next;

  wp->used = true;
  wp->expr_str[0] = '\0';
  wp->old_value = 0;

  wp->next = head;
  head = wp;

  return wp;
}

void wp_free(WP *wp) {
  if (wp == NULL) {
    return;
  }

  WP *prev = NULL;
  WP *curr = head;
  while (curr != NULL) {
    if (curr == wp) {
      if (prev == NULL) {
        head = curr->next;
      } else {
        prev->next = curr->next;
      }
      break;
    }
    prev = curr;
    curr = curr->next;
  }

  wp->next = free_;
  wp->used = false;
  free_ = wp;
}

void wp_display() {
  if (head == NULL) {
    printf("No watchpoints set.\n");
    return;
  }

  WP *wp = head;
  while (wp != NULL) {
    printf("Watchpoint %d: %s = " FMT_WORD "\n", wp->NO, wp->expr_str, wp->old_value);
    wp = wp->next;
  }
}

WP* wp_find(int NO) {
  WP *wp = head;
  while (wp != NULL) {
    if (wp->NO == NO) {
      return wp;
    }
    wp = wp->next;
  }
  return NULL;
}

void wp_check_all() {
  WP *wp = head;
  while (wp != NULL) {
    bool success = true;
    word_t new_val = expr(wp->expr_str, &success);
    if (success) {
      if (new_val != wp->old_value) {
        printf("Watchpoint %d: %s old=" FMT_WORD " new=" FMT_WORD "\n",
            wp->NO, wp->expr_str, wp->old_value, new_val);
        wp->old_value = new_val;
        set_nemu_state(NEMU_STOP, cpu.pc, 0);
      }
    }
    wp = wp->next;
  }
}

void wp_save(FILE *fp) {
  fwrite(wp_pool, sizeof(wp_pool), 1, fp);
  fwrite(&head, sizeof(head), 1, fp);
  fwrite(&free_, sizeof(free_), 1, fp);
}

void wp_load(FILE *fp) {
  fread(wp_pool, sizeof(wp_pool), 1, fp);
  fread(&head, sizeof(head), 1, fp);
  fread(&free_, sizeof(free_), 1, fp);
}
