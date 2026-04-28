#include <stdio.h>
#include <sys/time.h>
#include <unistd.h>

int main() {
  struct timeval tv;

  gettimeofday(&tv, NULL);
  printf("Timer test started at %ld.%06ld\n", tv.tv_sec, tv.tv_usec);

  for (int i = 1; i <= 10; i++) {
    struct timeval start, now;
    gettimeofday(&start, NULL);

    // busy-wait for 0.5 seconds (500000 us)
    while (1) {
      gettimeofday(&now, NULL);
      long elapsed = (now.tv_sec - start.tv_sec) * 1000000
                   + (now.tv_usec - start.tv_usec);
      if (elapsed >= 500000) break;
    }

    gettimeofday(&tv, NULL);
    printf("Tick %d: %ld.%06ld\n", i, tv.tv_sec, tv.tv_usec);
  }

  printf("Timer test PASSED!\n");
  return 0;
}
