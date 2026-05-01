#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static int evtdev = -1;
static int fbdev = -1;
static int screen_w = 0, screen_h = 0;
static uint64_t boot_time_us = 0;
static int sb_fd = -1;
static int sbctl_fd = -1;

uint32_t NDL_GetTicks() {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  uint64_t now_us = (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
  return (uint32_t)((now_us - boot_time_us) / 1000);
}

int NDL_PollEvent(char *buf, int len) {
  if (evtdev < 0) return 0;
  int nread = read(evtdev, buf, len);
  return nread > 0 ? 1 : 0;
}

void NDL_OpenCanvas(int *w, int *h) {
  if (getenv("NWM_APP")) {
    int fbctl = 4;
    fbdev = 5;
    screen_w = *w; screen_h = *h;
    char buf[64];
    int len = sprintf(buf, "%d %d", screen_w, screen_h);
    // let NWM resize the window and create the frame buffer
    write(fbctl, buf, len);
    while (1) {
      int nread = read(evtdev, buf, sizeof(buf) - 1);
      if (nread <= 0) continue;
      buf[nread] = '\0';
      if (strcmp(buf, "mmap ok") == 0) break;
    }
    close(fbctl);
  } else {
    if (screen_w == 0) {
      char buf[64];
      int fd = open("/proc/dispinfo", O_RDONLY);
      int nread = read(fd, buf, sizeof(buf) - 1);
      close(fd);
      buf[nread] = '\0';
      sscanf(buf, "WIDTH : %d\nHEIGHT : %d", &screen_w, &screen_h);
      printf("screen: %d x %d\n", screen_w, screen_h);
    }
    if (*w == 0) *w = screen_w;
    if (*h == 0) *h = screen_h;
    if (*w > screen_w) *w = screen_w;
    if (*h > screen_h) *h = screen_h;
  }
}

void NDL_DrawRect(uint32_t *pixels, int x, int y, int w, int h) {
  if (fbdev < 0) {
    fbdev = open("/dev/fb", O_WRONLY);
  }
  for (int row = 0; row < h; row++) {
    lseek(fbdev, (y + row) * screen_w * 4 + x * 4, SEEK_SET);
    write(fbdev, pixels + row * w, w * sizeof(uint32_t));
  }
}

void NDL_OpenAudio(int freq, int channels, int samples) {
  sbctl_fd = open("/dev/sbctl", O_RDWR);
  int buf[3] = {freq, channels, samples};
  write(sbctl_fd, buf, sizeof(buf));
  sb_fd = open("/dev/sb", O_WRONLY);
}

void NDL_CloseAudio() {
  if (sb_fd >= 0) {
    close(sb_fd);
    sb_fd = -1;
  }
  if (sbctl_fd >= 0) {
    close(sbctl_fd);
    sbctl_fd = -1;
  }
}

int NDL_PlayAudio(void *buf, int len) {
  if (sb_fd < 0) return 0;
  return write(sb_fd, buf, len);
}

int NDL_QueryAudio() {
  if (sbctl_fd < 0) return 0;
  int free_bytes;
  if (read(sbctl_fd, &free_bytes, sizeof(int)) == sizeof(int))
    return free_bytes;
  return 0;
}

int NDL_Init(uint32_t flags) {
  if (getenv("NWM_APP")) {
    evtdev = 3;
  } else {
    evtdev = open("/dev/events", O_RDONLY);
  }
  struct timeval tv;
  gettimeofday(&tv, NULL);
  boot_time_us = (uint64_t)tv.tv_sec * 1000000 + tv.tv_usec;
  return 0;
}

void NDL_Quit() {
  if (evtdev >= 0 && !getenv("NWM_APP")) {
    close(evtdev);
  }
}
