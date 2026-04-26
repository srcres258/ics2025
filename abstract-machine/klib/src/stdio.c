#include <am.h>
#include <klib.h>
#include <klib-macros.h>
#include <stdarg.h>

#if !defined(__ISA_NATIVE__) || defined(__NATIVE_USE_KLIB__)

static int vsnprintf_impl(char *out, size_t n, const char *fmt, va_list ap) {
  char *p = out;
  size_t count = 0;
  char buf[12];

  while (*fmt) {
    if (count >= n) break;

    if (*fmt != '%') {
      if (out) *p++ = *fmt;
      fmt++;
      count++;
      continue;
    }

    fmt++;
    switch (*fmt) {
      case 's': {
        const char *s = va_arg(ap, const char *);
        if (!s) s = "(null)";
        while (*s && count < n) {
          if (out) *p++ = *s;
          s++;
          count++;
        }
        break;
      }
      case 'd': {
        int val = va_arg(ap, int);
        unsigned int uval;
        char *bp = buf + sizeof(buf);
        *--bp = '\0';

        if (val < 0) {
          uval = (unsigned int)(-val);
        } else {
          uval = (unsigned int)val;
        }

        do {
          *--bp = '0' + (uval % 10);
          uval /= 10;
        } while (uval > 0);

        if (val < 0) *--bp = '-';

        while (*bp && count < n) {
          if (out) *p++ = *bp;
          bp++;
          count++;
        }
        break;
      }
      case '%': {
        if (count < n) {
          if (out) *p++ = '%';
          count++;
        }
        break;
      }
      default: {
        if (count < n) {
          if (out) *p++ = '%';
          count++;
        }
        if (count < n) {
          if (out) *p++ = *fmt;
          count++;
        }
        break;
      }
    }
    fmt++;
  }

  if (out && count < n) *p = '\0';
  else if (out && n > 0) out[n-1] = '\0';
  return count;
}

int printf(const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);

  va_list ap_size;
  va_copy(ap_size, ap);
  int ret = vsnprintf_impl(NULL, (size_t)-1, fmt, ap_size);
  va_end(ap_size);

  if (ret > 0) {
    char stack_buf[256];
    char *buf = stack_buf;
    int heap_used = 0;

    if ((size_t)ret >= sizeof(stack_buf)) {
      buf = (char *)malloc(ret + 1);
      if (buf == NULL) {
        va_end(ap);
        return -1;
      }
      heap_used = 1;
    }

    vsnprintf_impl(buf, ret + 1, fmt, ap);

    for (int i = 0; i < ret; i++) putch(buf[i]);

    if (heap_used) free(buf);
  }

  va_end(ap);
  return ret;
}

int vsprintf(char *out, const char *fmt, va_list ap) {
  return vsnprintf_impl(out, (size_t)-1, fmt, ap);
}

int sprintf(char *out, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int ret = vsnprintf_impl(out, (size_t)-1, fmt, ap);
  va_end(ap);
  return ret;
}

int snprintf(char *out, size_t n, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int ret = vsnprintf_impl(out, n, fmt, ap);
  va_end(ap);
  return ret;
}

int vsnprintf(char *out, size_t n, const char *fmt, va_list ap) {
  return vsnprintf_impl(out, n, fmt, ap);
}

#endif
