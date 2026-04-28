#include <NDL.h>
#include <stdio.h>

int main() {
  NDL_Init(0);

  uint32_t start_tick = NDL_GetTicks();
  printf("Timer test started at %u ms\n", start_tick);

  for (int i = 1; i <= 10; i++) {
    uint32_t iter_start = NDL_GetTicks();

    while (1) {
      uint32_t now = NDL_GetTicks();
      if (now - iter_start >= 500) break;
    }

    uint32_t tick = NDL_GetTicks();
    printf("Tick %d: %u ms (elapsed %u ms)\n", i, tick, tick - start_tick);
  }

  printf("Timer test PASSED!\n");
  NDL_Quit();
  return 0;
}
