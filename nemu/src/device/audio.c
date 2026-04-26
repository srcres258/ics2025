/***************************************************************************************
* Copyright (c) 2014-2024 Zihao Yu, Nanjing University
*
* NEMU is licensed under Mulan PSL v2.
* You can use this software according to the terms and conditions of the Mulan PSL v2.
* You may obtain a copy of Mulan PSL v2 at:
*          http://license.coscl.org.cn/MulanPSL2
*
* THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND,
* EITHER EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT,
* MERCHANTABILITY OR FIT FOR A PARTICULAR PURPOSE.
*
* See the Mulan PSL v2 for more details.
***************************************************************************************/

#include <common.h>
#include <device/map.h>
#include <SDL2/SDL.h>

enum {
  reg_freq,
  reg_channels,
  reg_samples,
  reg_sbuf_size,
  reg_init,
  reg_count,
  nr_reg
};

static uint8_t *sbuf = NULL;
static uint32_t *audio_base = NULL;

// Stream buffer management
// The sbuf is a linear buffer of CONFIG_SB_SIZE bytes.
// sbuf[0 .. count-1] contains valid audio data waiting to be played.
// Guest appends data at sbuf[count] and updates count via the count register.
// The SDL callback reads from sbuf[0], then shifts remaining data to front.
static volatile int count = 0;

static void audio_callback(void *userdata, uint8_t *stream, int len) {
  int nread = len;
  if (count < len) nread = count;

  // Copy available audio data from stream buffer to SDL output
  if (nread > 0) {
    memcpy(stream, sbuf, nread);
  }

  // Zero-fill the remainder to avoid noise
  if (len > nread) {
    memset(stream + nread, 0, len - nread);
  }

  // Shift unconsumed data to the front of the buffer
  if (count > nread) {
    memmove(sbuf, sbuf + nread, count - nread);
  }
  count -= nread;
}

static void audio_io_handler(uint32_t offset, int len, bool is_write) {
  if (is_write) {
    switch (offset) {
      case reg_init * 4: {
        // Initialize SDL audio subsystem with stored parameters
        int freq = audio_base[reg_freq];
        int channels = audio_base[reg_channels];
        int samples = audio_base[reg_samples];

        SDL_AudioSpec s = {};
        s.freq = freq;
        s.format = AUDIO_S16SYS;
        s.channels = channels;
        s.samples = samples;
        s.callback = audio_callback;
        s.userdata = NULL;

        SDL_InitSubSystem(SDL_INIT_AUDIO);
        SDL_OpenAudio(&s, NULL);
        SDL_PauseAudio(0);
        break;
      }
      case reg_count * 4:
        // Guest tells us how many bytes were just appended to the stream buffer
        count += audio_base[reg_count];
        break;
    }
  } else {
    switch (offset) {
      case reg_sbuf_size * 4:
        audio_base[reg_sbuf_size] = CONFIG_SB_SIZE;
        break;
      case reg_count * 4:
        audio_base[reg_count] = count;
        break;
    }
  }
}

void init_audio() {
  uint32_t space_size = sizeof(uint32_t) * nr_reg;
  audio_base = (uint32_t *)new_space(space_size);
#ifdef CONFIG_HAS_PORT_IO
  add_pio_map ("audio", CONFIG_AUDIO_CTL_PORT, audio_base, space_size, audio_io_handler);
#else
  add_mmio_map("audio", CONFIG_AUDIO_CTL_MMIO, audio_base, space_size, audio_io_handler);
#endif

  sbuf = (uint8_t *)new_space(CONFIG_SB_SIZE);
  add_mmio_map("audio-sbuf", CONFIG_SB_ADDR, sbuf, CONFIG_SB_SIZE, NULL);
}
