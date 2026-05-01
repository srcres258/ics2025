#include <nterm.h>
#include <stdarg.h>
#include <stdlib.h>
#include <unistd.h>
#include <SDL.h>
#include <ctype.h>

char handle_key(SDL_Event *ev);

static void sh_printf(const char *format, ...) {
  static char buf[256] = {};
  va_list ap;
  va_start(ap, format);
  int len = vsnprintf(buf, 256, format, ap);
  va_end(ap);
  term->write(buf, len);
}

static void sh_banner() {
  sh_printf("Built-in Shell in NTerm (NJU Terminal)\n\n");
}

static void sh_prompt() {
  sh_printf("sh> ");
}

static void sh_handle_cmd(const char *cmd) {
  while (*cmd && isspace(*cmd)) cmd++;
  if (*cmd == '\0') return;

  // Copy to mutable buffer, strip trailing newline
  char buf[256];
  size_t len = strlen(cmd);
  if (len > 0 && cmd[len - 1] == '\n') len--;
  if (len >= sizeof(buf)) len = sizeof(buf) - 1;
  memcpy(buf, cmd, len);
  buf[len] = '\0';

  // Tokenize command line into argv array
  char *argv[64];
  int argc = 0;
  char *p = buf;
  while (*p && argc < 63) {
    // Skip whitespace
    while (*p && isspace(*p)) p++;
    if (*p == '\0') break;
    argv[argc++] = p;
    // Find end of token
    while (*p && !isspace(*p)) p++;
    if (*p) { *p = '\0'; p++; }
  }
  argv[argc] = NULL;

  if (argc == 0) return;
  execvp(argv[0], argv);
  sh_printf("execvp failed: %s\n", argv[0]);
}

void builtin_sh_run() {
  setenv("PATH", "/bin", 0);
  sh_banner();
  sh_prompt();

  while (1) {
    SDL_Event ev;
    if (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_KEYUP || ev.type == SDL_KEYDOWN) {
        const char *res = term->keypress(handle_key(&ev));
        if (res) {
          sh_handle_cmd(res);
          sh_prompt();
        }
      }
    }
    refresh_terminal();
  }
}
