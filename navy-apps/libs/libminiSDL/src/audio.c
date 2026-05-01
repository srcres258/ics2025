#include <NDL.h>
#include <SDL.h>
#include <sys/time.h>
#include <string.h>

static int audio_paused = 1;
static SDL_AudioSpec audio_spec;
static uint32_t last_callback_ms = 0;

static uint32_t GetCurTime_ms() {
  struct timeval tv;
  gettimeofday(&tv, NULL);
  uint64_t us = (uint64_t)tv.tv_sec * 1000000ull + tv.tv_usec;
  return (uint32_t)(us / 1000);
}

void SDL_CallbackHelper() {
  if (audio_paused) return;
  if (audio_spec.callback == NULL) return;

  uint32_t interval_ms = (uint32_t)audio_spec.samples * 1000 / audio_spec.freq;
  uint32_t now = GetCurTime_ms();
  if (now - last_callback_ms < interval_ms) return;

  int len = audio_spec.samples * audio_spec.channels * sizeof(int16_t);

  // Limit to available buffer space to avoid blocking in PlayAudio
  int free_bytes = NDL_QueryAudio();
  if (len > free_bytes) len = free_bytes;
  if (len <= 0) return;

  uint8_t stream[len];
  audio_spec.callback(audio_spec.userdata, stream, len);

  NDL_PlayAudio(stream, len);
  last_callback_ms = now;
}

int SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained) {
  NDL_OpenAudio(desired->freq, desired->channels, desired->samples);
  memcpy(&audio_spec, desired, sizeof(SDL_AudioSpec));
  if (obtained) {
    memcpy(obtained, desired, sizeof(SDL_AudioSpec));
  }
  audio_paused = 1;
  last_callback_ms = GetCurTime_ms();
  return 0;
}

void SDL_CloseAudio() {
  NDL_CloseAudio();
}

void SDL_PauseAudio(int pause_on) {
  audio_paused = pause_on;
  if (!pause_on) {
    last_callback_ms = GetCurTime_ms();
  }
}

void SDL_MixAudio(uint8_t *dst, uint8_t *src, uint32_t len, int volume) {
  for (uint32_t i = 0; i < len; i++) {
    int sample = (int)dst[i] + ((int)src[i] * volume / SDL_MIX_MAXVOLUME);
    if (sample > 255) sample = 255;
    if (sample < 0) sample = 0;
    dst[i] = (uint8_t)sample;
  }
}

SDL_AudioSpec *SDL_LoadWAV(const char *file, SDL_AudioSpec *spec, uint8_t **audio_buf, uint32_t *audio_len) {
  return NULL;
}

void SDL_FreeWAV(uint8_t *audio_buf) {
}

void SDL_LockAudio() {
}

void SDL_UnlockAudio() {
}
