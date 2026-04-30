#include <am.h>
#include <NDL.h>
#include <string.h>
#include <stdio.h>

// Key name to AM_KEY_* mapping (names match /dev/events format)
#define AM_KEY_NAME_STR(key) #key,
static const char *am_keyname[] = {
  "NONE",
  AM_KEYS(AM_KEY_NAME_STR)
};

static int am_find_keycode(const char *name) {
  int n = sizeof(am_keyname) / sizeof(am_keyname[0]);
  for (int i = 0; i < n; i++) {
    if (am_keyname[i] && strcmp(am_keyname[i], name) == 0) return i;
  }
  return AM_KEY_NONE;
}

bool ioe_init() {
  NDL_Init(0);
  return true;
}

void ioe_read(int reg, void *buf) {
  switch (reg) {
    case AM_TIMER_CONFIG: {
      AM_TIMER_CONFIG_T *cfg = (AM_TIMER_CONFIG_T *)buf;
      cfg->present = true;
      cfg->has_rtc = false;
      break;
    }
    case AM_TIMER_UPTIME: {
      AM_TIMER_UPTIME_T *uptime = (AM_TIMER_UPTIME_T *)buf;
      // NDL_GetTicks returns ms since boot; convert to us
      uptime->us = (uint64_t)NDL_GetTicks() * 1000;
      break;
    }
    case AM_INPUT_CONFIG: {
      AM_INPUT_CONFIG_T *cfg = (AM_INPUT_CONFIG_T *)buf;
      cfg->present = true;
      break;
    }
    case AM_INPUT_KEYBRD: {
      AM_INPUT_KEYBRD_T *ev = (AM_INPUT_KEYBRD_T *)buf;
      ev->keydown = false;
      ev->keycode = AM_KEY_NONE;

      char evt_buf[64];
      if (NDL_PollEvent(evt_buf, sizeof(evt_buf))) {
        char type[4], key[32];
        if (sscanf(evt_buf, "%3s %31s", type, key) == 2) {
          if (strcmp(type, "kd") == 0)
            ev->keydown = true;
          else if (strcmp(type, "ku") == 0)
            ev->keydown = false;
          else
            break;
          ev->keycode = am_find_keycode(key);
        }
      }
      break;
    }
    case AM_GPU_CONFIG: {
      AM_GPU_CONFIG_T *cfg = (AM_GPU_CONFIG_T *)buf;
      int w = 0, h = 0;
      NDL_OpenCanvas(&w, &h);
      cfg->present = true;
      cfg->has_accel = false;
      cfg->width = w;
      cfg->height = h;
      cfg->vmemsz = 0;
      break;
    }
    default: break;
  }
}

void ioe_write(int reg, void *buf) {
  switch (reg) {
    case AM_GPU_FBDRAW: {
      AM_GPU_FBDRAW_T *ctl = (AM_GPU_FBDRAW_T *)buf;
      if (!ctl->sync && ctl->pixels) {
        NDL_DrawRect((uint32_t *)ctl->pixels, ctl->x, ctl->y, ctl->w, ctl->h);
      }
      // sync flag: no-op in Navy context (drawing is immediate via NDL_DrawRect)
      break;
    }
    default: break;
  }
}
