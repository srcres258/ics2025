#include <NDL.h>
#include <SDL.h>
#include <sdl-audio.h>
#include <string.h>
#include <stdio.h>

#define keyname(k) #k,

static const char *keyname[] = {
  "NONE",
  _KEYS(keyname)
};

static int find_keycode(const char *name) {
  for (int i = 0; i < (int)(sizeof(keyname) / sizeof(keyname[0])); i++) {
    if (keyname[i] && strcmp(keyname[i], name) == 0) return i;
  }
  return -1;
}

int SDL_PushEvent(SDL_Event *ev) {
  return 0;
}

int SDL_PollEvent(SDL_Event *ev) {
  SDL_CallbackHelper();
  char buf[64];
  if (!NDL_PollEvent(buf, sizeof(buf))) return 0;

  char type_str[4], key_str[32];
  if (sscanf(buf, "%3s %31s", type_str, key_str) != 2) return 0;

  int code = find_keycode(key_str);
  if (code < 0) return 0;

  if (strcmp(type_str, "kd") == 0)
    ev->type = SDL_KEYDOWN;
  else if (strcmp(type_str, "ku") == 0)
    ev->type = SDL_KEYUP;
  else
    return 0;

  ev->key.keysym.sym = (uint8_t)code;
  return 1;
}

int SDL_WaitEvent(SDL_Event *event) {
  while (1) {
    if (SDL_PollEvent(event)) return 1;
  }
}

int SDL_PeepEvents(SDL_Event *ev, int numevents, int action, uint32_t mask) {
  return 0;
}

uint8_t* SDL_GetKeyState(int *numkeys) {
  return NULL;
}
