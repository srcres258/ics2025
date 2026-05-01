include $(NAVY_HOME)/scripts/riscv/common.mk
CROSS_COMPILE := riscv32-linux-gnu-
CFLAGS  += -march=rv32im_zicsr_zifencei -mabi=ilp32  #overwrite (no F/D/C: NEMU RV32IM only)
LDFLAGS += -melf32lriscv
