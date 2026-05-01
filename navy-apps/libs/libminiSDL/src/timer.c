#include <NDL.h>
#include <sdl-timer.h>
#include <sdl-audio.h>
#include <stdio.h>
#include <sys/time.h>

SDL_TimerID SDL_AddTimer(uint32_t interval, SDL_NewTimerCallback callback, void *param) {
  return NULL;
}

int SDL_RemoveTimer(SDL_TimerID id) {
  return 1;
}

uint32_t SDL_GetTicks() {
  SDL_CallbackHelper();
  static uint64_t boot_time_us = 0;
  struct timeval tv;
  gettimeofday(&tv, NULL);
  uint64_t now_us = (uint64_t)tv.tv_sec * 1000000ull + tv.tv_usec;
  if (boot_time_us == 0) boot_time_us = now_us;
  return (uint32_t)((now_us - boot_time_us) / 1000);
}

void SDL_Delay(uint32_t ms) {
  SDL_CallbackHelper();
}
