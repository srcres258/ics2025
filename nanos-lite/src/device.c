#include <common.h>

#if defined(MULTIPROGRAM) && !defined(TIME_SHARING)
# define MULTIPROGRAM_YIELD() yield()
#else
# define MULTIPROGRAM_YIELD()
#endif

#define NAME(key) \
  [AM_KEY_##key] = #key,

static const char *keyname[256] __attribute__((used)) = {
  [AM_KEY_NONE] = "NONE",
  AM_KEYS(NAME)
};

size_t serial_write(const void *buf, size_t offset, size_t len) {
  for (size_t i = 0; i < len; i++) {
    putch(((const char *)buf)[i]);
  }
  return len;
}

size_t events_read(void *buf, size_t offset, size_t len) {
  AM_INPUT_KEYBRD_T ev = io_read(AM_INPUT_KEYBRD);
  if (ev.keycode == AM_KEY_NONE) return 0;
  return snprintf(buf, len, "%s %s\n", ev.keydown ? "kd" : "ku", keyname[ev.keycode]);
}

size_t dispinfo_read(void *buf, size_t offset, size_t len) {
  AM_GPU_CONFIG_T cfg = io_read(AM_GPU_CONFIG);
  return snprintf(buf, len, "WIDTH : %d\nHEIGHT : %d\n", cfg.width, cfg.height);
}

size_t fb_write(const void *buf, size_t offset, size_t len) {
  AM_GPU_CONFIG_T cfg = io_read(AM_GPU_CONFIG);
  int screen_w = cfg.width;
  size_t pixel_count = len / sizeof(uint32_t);
  uint32_t *pixels = (uint32_t *)buf;
  
  size_t pixel_start = offset / sizeof(uint32_t);
  int x = pixel_start % screen_w;
  int y = pixel_start / screen_w;
  
  size_t drawn = 0;
  while (drawn < pixel_count) {
    int space_in_row = screen_w - x;
    int w = (pixel_count - drawn > (size_t)space_in_row) ? space_in_row : pixel_count - drawn;
    io_write(AM_GPU_FBDRAW, x, y, pixels + drawn, w, 1, false);
    drawn += w;
    x = 0;
    y++;
  }
  io_write(AM_GPU_FBDRAW, 0, 0, NULL, 0, 0, true);
  return len;
}

size_t sbctl_read(void *buf, size_t offset, size_t len) {
  AM_AUDIO_CONFIG_T cfg = io_read(AM_AUDIO_CONFIG);
  AM_AUDIO_STATUS_T stat = io_read(AM_AUDIO_STATUS);
  int free_bytes = cfg.bufsize - stat.count;
  if (len >= sizeof(int)) {
    *(int *)buf = free_bytes;
    return sizeof(int);
  }
  return 0;
}

size_t sbctl_write(const void *buf, size_t offset, size_t len) {
  if (len >= 12) {
    const int *args = (const int *)buf;
    io_write(AM_AUDIO_CTRL, args[0], args[1], args[2]);
    return 12;
  }
  return 0;
}

size_t sb_write(const void *buf, size_t offset, size_t len) {
  if (len > 0) {
    Area area = { .start = (void *)buf, .end = (void *)((uint8_t *)buf + len) };
    io_write(AM_AUDIO_PLAY, area);
    return len;
  }
  return 0;
}

void init_device() {
  Log("Initializing devices...");
  ioe_init();
}
