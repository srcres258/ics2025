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
#include <memory/vaddr.h>
#include <memory/paddr.h>

#define PTE_V 0x01
#define PTE_R 0x02
#define PTE_W 0x04
#define PTE_X 0x08
#define PTE_U 0x10
#define PTE_A 0x40
#define PTE_D 0x80

/* Sv32 page table walk:
 * va[31:22] = VPN[1], va[21:12] = VPN[0], va[11:0] = offset
 * satp: bit[31] = mode (1 = Sv32), bits[21:0] = root PPN
 * PTE: bits[31:10] = PPN, bits[9:0] = flags
 */
paddr_t isa_mmu_translate(vaddr_t vaddr, int len, int type) {
  uint32_t satp_val = cpu.satp;
  uint32_t mode = satp_val >> 31;

  if (mode == 0) {
    // Paging not enabled: treat as direct (shouldn't reach here since isa_mmu_check gates this)
    return vaddr;
  }

  // Root page directory base = (satp.PPN) << 12
  paddr_t pgdir_base = (paddr_t)(satp_val & 0x3FFFFF) << 12;

  // Level 1: page directory
  uint32_t vpn1 = (vaddr >> 22) & 0x3FF;
  paddr_t pde_addr = pgdir_base + vpn1 * sizeof(uint32_t);
  uint32_t pde = paddr_read(pde_addr, sizeof(uint32_t));

  if (!(pde & PTE_V)) {
    return MEM_RET_FAIL;
  }

  // Level 2: page table
  // PPN stored in bits[31:10]; shift right by 10 to get PPN, then left by 12 for base address
  paddr_t pt_base = (paddr_t)(pde >> 10) << 12;
  uint32_t vpn0 = (vaddr >> 12) & 0x3FF;
  paddr_t pte_addr = pt_base + vpn0 * sizeof(uint32_t);
  uint32_t pte = paddr_read(pte_addr, sizeof(uint32_t));

  if (!(pte & PTE_V)) {
    return MEM_RET_FAIL;
  }

  bool need_writeback = false;
  if (!(pte & PTE_A)) {
    pte |= PTE_A;
    need_writeback = true;
  }
  if ((type == MEM_TYPE_WRITE) && !(pte & PTE_D)) {
    pte |= PTE_D;
    need_writeback = true;
  }
  if (need_writeback) {
    paddr_write(pte_addr, sizeof(uint32_t), pte);
  }

  // Physical address = (PTE.PPN << 12) | offset
  paddr_t pa = ((paddr_t)(pte >> 10) << 12) | (paddr_t)(vaddr & 0xFFF);

  // Kernel identity mapping: pa must equal va
  assert((paddr_t)vaddr == pa);

  return pa;
}
