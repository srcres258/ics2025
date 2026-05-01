#include <NDL.h>
#include <SDL.h>
#include <sys/time.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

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
  int16_t *dst_samples = (int16_t *)dst;
  int16_t *src_samples = (int16_t *)src;
  uint32_t num_samples = len / 2;

  for (uint32_t i = 0; i < num_samples; i++) {
    int sample = (int)dst_samples[i] + ((int)src_samples[i] * volume / SDL_MIX_MAXVOLUME);
    if (sample > 32767) sample = 32767;
    if (sample < -32768) sample = -32768;
    dst_samples[i] = (int16_t)sample;
  }
}

SDL_AudioSpec *SDL_LoadWAV(const char *file, SDL_AudioSpec *spec, uint8_t **audio_buf, uint32_t *audio_len) {
  FILE *fp = fopen(file, "rb");
  if (fp == NULL) {
    return NULL;
  }

  char riff_id[4];
  uint32_t riff_size;
  char wave_id[4];

  if (fread(riff_id, 1, 4, fp) != 4 || memcmp(riff_id, "RIFF", 4) != 0) {
    fclose(fp);
    return NULL;
  }
  if (fread(&riff_size, 4, 1, fp) != 1) {
    fclose(fp);
    return NULL;
  }
  if (fread(wave_id, 1, 4, fp) != 4 || memcmp(wave_id, "WAVE", 4) != 0) {
    fclose(fp);
    return NULL;
  }

  int found_fmt = 0, found_data = 0;
  while (!found_data) {
    char chunk_id[4];
    uint32_t chunk_size;

    if (fread(chunk_id, 1, 4, fp) != 4) break;
    if (fread(&chunk_size, 4, 1, fp) != 1) break;

    if (memcmp(chunk_id, "fmt ", 4) == 0) {
      uint16_t audio_format;
      uint16_t num_channels;
      uint32_t sample_rate;
      uint32_t byte_rate;
      uint16_t block_align;
      uint16_t bits_per_sample;

      if (fread(&audio_format, 2, 1, fp) != 1) break;
      if (fread(&num_channels, 2, 1, fp) != 1) break;
      if (fread(&sample_rate, 4, 1, fp) != 1) break;
      if (fread(&byte_rate, 4, 1, fp) != 1) break;
      if (fread(&block_align, 2, 1, fp) != 1) break;
      if (fread(&bits_per_sample, 2, 1, fp) != 1) break;

      if (chunk_size > 16) {
        fseek(fp, chunk_size - 16, SEEK_CUR);
      }

      if (audio_format != 1) {
        fclose(fp);
        return NULL;
      }

      spec->freq = (int)sample_rate;
      spec->format = (bits_per_sample == 16) ? AUDIO_S16 : AUDIO_U8;
      spec->channels = num_channels;
      spec->samples = 0;
      spec->size = 0;
      spec->callback = NULL;
      spec->userdata = NULL;

      found_fmt = 1;
    } else if (memcmp(chunk_id, "data", 4) == 0) {
      if (!found_fmt) {
        fclose(fp);
        return NULL;
      }

      *audio_len = chunk_size;
      *audio_buf = (uint8_t *)malloc(chunk_size);
      if (*audio_buf == NULL) {
        fclose(fp);
        return NULL;
      }

      if (fread(*audio_buf, 1, chunk_size, fp) != chunk_size) {
        free(*audio_buf);
        fclose(fp);
        return NULL;
      }

      int sample_size = (spec->format == AUDIO_S16) ? 2 : 1;
      spec->samples = chunk_size / (spec->channels * sample_size);

      found_data = 1;
    } else {
      fseek(fp, chunk_size, SEEK_CUR);
    }
  }

  fclose(fp);

  if (!found_data) {
    return NULL;
  }

  return spec;
}

void SDL_FreeWAV(uint8_t *audio_buf) {
  free(audio_buf);
}

void SDL_LockAudio() {
}

void SDL_UnlockAudio() {
}
