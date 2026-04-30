include $(NAVY_HOME)/scripts/riscv/common.mk
CFLAGS  += -march=rv32im_zicsr_zifencei -mabi=ilp32  #overwrite (no F/D/C: NEMU RV32IM only)
LDFLAGS += -melf32lriscv
