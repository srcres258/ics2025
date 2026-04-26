#include <am.h>
#include <klib.h>
#include <klib-macros.h>
#include <stdarg.h>

#if !defined(__ISA_NATIVE__) || defined(__NATIVE_USE_KLIB__)

/* -----------------------------------------------------------------
 *  Helper: emit a single character
 * ----------------------------------------------------------------- */
static inline void oc(char *out, size_t *pos, size_t *cnt, size_t n, char c) {
  if (*cnt >= n) return;
  if (out) out[*pos] = c;
  (*pos)++;
  (*cnt)++;
}

/* -----------------------------------------------------------------
 *  Helper: emit a repeated character
 * ----------------------------------------------------------------- */
static inline void or_(char *out, size_t *pos, size_t *cnt, size_t n,
                        char c, int len) {
  int i;
  for (i = 0; i < len; i++) {
    if (*cnt >= n) return;
    if (out) out[*pos] = c;
    (*pos)++;
    (*cnt)++;
  }
}

/* -----------------------------------------------------------------
 *  Helper: emit a fixed-length portion of a string
 * ----------------------------------------------------------------- */
static inline void os(char *out, size_t *pos, size_t *cnt, size_t n,
                       const char *s, int len) {
  int i;
  for (i = 0; i < len; i++) {
    if (*cnt >= n) return;
    if (out) out[*pos] = s[i];
    (*pos)++;
    (*cnt)++;
  }
}

/* -----------------------------------------------------------------
 *  Convert unsigned value to digit string (reverse order, LSB first).
 *  Returns number of digits placed in buf.
 * ----------------------------------------------------------------- */
static int ui2a(char *buf, unsigned long long val, int base) {
  static const char *digits = "0123456789abcdef";
  int len = 0;
  if (val == 0) {
    buf[len++] = '0';
    return len;
  }
  while (val > 0) {
    buf[len++] = digits[val % base];
    val /= base;
  }
  return len;
}

/* -----------------------------------------------------------------
 *  Format an unsigned value as <sign> [prefix] <digits>
 *  with width, precision, zero-padding, left-justify, and alternate-form
 *  support.  Called for d,i,u,o,x,X after the sign character and the
 *  "alternate prefix" (0x / 0X / 0) are known.
 *
 *  Parameters:
 *    out, pos, cnt, n  — output state
 *    sign              — 0 or '-'/'+'/' '
 *    prefix            — optional prefix string (e.g. "0x") or NULL
 *    prefix_len        — length of prefix
 *    buf               — digit string (LSB first, ui2a output)
 *    nd                — number of digits in buf
 *    conv              — 'u','o','x','X','d','i'
 *    width             — field width
 *    prec, has_prec    — precision
 *    fl_minus, fl_zero — flags
 * ----------------------------------------------------------------- */
static void fmt_int(char *out, size_t *pos, size_t *cnt, size_t n,
                    char sign, const char *prefix, int prefix_len,
                    char *buf, int nd,
                    char conv,
                    int width, int prec, int has_prec,
                    int fl_minus, int fl_zero, int fl_hash) {

  /* handle #o: force leading zero */
  if (fl_hash && conv == 'o') {
    if (nd == 0) {
      /* #o with %.0o and value 0 → must output "0" */
      buf[0] = '0';
      nd = 1;
      has_prec = 0;  /* let default precision handle it */
    } else if (nd > 0 && buf[nd - 1] != '0') {
      /* leading digit not '0' → increase precision by 1 to force it */
      int min_prec = nd + 1;
      if (!has_prec) {
        has_prec = 1;
        prec = (prec > min_prec) ? prec : min_prec;
      } else {
        prec = (prec > min_prec) ? prec : min_prec;
      }
    }
  }

  /* --- 1.  Determine digits after precision padding --- */
  int nd_prec;

  if (has_prec) {
    /* explicit precision: %.0d with zero → no digits
     * (unless #o is active) */
    if (!(fl_hash && conv == 'o') && prec == 0 && nd == 1 && buf[0] == '0')
      nd = 0;
    nd_prec = (prec > nd) ? prec : nd;
  } else {
    /* default precision for integer types is 1 */
    nd_prec = (nd > 1) ? nd : 1;
  }

  /* --- 2.  Sign and prefix length --- */
  int slen  = (sign != 0) ? 1 : 0;
  int plen  = (nd > 0) ? prefix_len : 0;
  int total = slen + plen + nd_prec;

  /* --- 3.  Zero-padding from '0' flag (ignored when precision present) --- */
  int zpad = 0;
  if (fl_zero && !fl_minus && !has_prec) {
    zpad = width - total;
    if (zpad < 0) zpad = 0;
  }

  /* --- 4.  Space padding --- */
  int spad = width - total - zpad;
  if (spad < 0) spad = 0;

  /* --- 5.  Precision padding zeros --- */
  int ppad = 0;
  if (has_prec && prec > nd) ppad = prec - nd;
  if (!has_prec && nd_prec > nd) ppad = nd_prec - nd;

  /* ----  Output  ---- */
  if (!fl_minus) or_(out, pos, cnt, n, ' ', spad);
  if (sign)       oc(out, pos, cnt, n, sign);
  if (zpad > 0)   or_(out, pos, cnt, n, '0', zpad);
  if (plen > 0)   os(out, pos, cnt, n, prefix, plen);
  if (ppad > 0)   or_(out, pos, cnt, n, '0', ppad);

  if (nd > 0) {
    int i;
    for (i = nd - 1; i >= 0; i--) {
      char c = buf[i];
      if (conv == 'X' && c >= 'a' && c <= 'f') c -= 32;
      oc(out, pos, cnt, n, c);
    }
  }

  if (fl_minus) or_(out, pos, cnt, n, ' ', spad);
}

static int vsnprintf_impl(char *out, size_t n, const char *fmt, va_list ap) {
  size_t pos = 0;
  size_t cnt = 0;

  while (*fmt) {
    if (cnt >= n) break;

    if (*fmt != '%') {
      oc(out, &pos, &cnt, n, *fmt);
      fmt++;
      continue;
    }

    fmt++;  /* skip '%' */

    /* ---- parse flags ---- */
    int fl_minus = 0, fl_zero = 0, fl_hash = 0, fl_plus = 0, fl_space = 0;
    for (;;) {
      switch (*fmt) {
        case '-': fl_minus = 1; fmt++; continue;
        case '0': fl_zero  = 1; fmt++; continue;
        case '#': fl_hash  = 1; fmt++; continue;
        case '+': fl_plus  = 1; fmt++; continue;
        case ' ': fl_space = 1; fmt++; continue;
      }
      break;
    }

    /* ---- parse width ---- */
    int width = 0;
    if (*fmt == '*') {
      width = va_arg(ap, int);
      if (width < 0) { width = -width; fl_minus = 1; }
      fmt++;
    } else {
      while (*fmt >= '0' && *fmt <= '9') {
        width = width * 10 + (*fmt - '0');
        fmt++;
      }
    }

    /* ---- parse precision ---- */
    int prec = -1, has_prec = 0;
    if (*fmt == '.') {
      has_prec = 1;
      fmt++;
      if (*fmt == '*') {
        prec = va_arg(ap, int);
        if (prec < 0) prec = -1;
        fmt++;
      } else {
        prec = 0;
        while (*fmt >= '0' && *fmt <= '9') {
          prec = prec * 10 + (*fmt - '0');
          fmt++;
        }
      }
    }

    /* ---- parse length modifier ---- */
    int is_long = 0, is_llong = 0;
    if (*fmt == 'l') {
      is_long = 1; fmt++;
      if (*fmt == 'l') { is_llong = 1; fmt++; }
    } else if (*fmt == 'h') {
      fmt++;
      if (*fmt == 'h') fmt++;
    } else if (*fmt == 'z') {
      fmt++;
    } else if (*fmt == 't') {
      fmt++;
    }

    char conv = *fmt;

    /* ================================================================ */
    /*  conversion                                                     */
    /* ================================================================ */
    switch (conv) {

      /* ---------- string ---------- */
      case 's': {
        const char *s = va_arg(ap, const char *);
        if (!s) s = "(null)";
        int slen = 0;
        while (s[slen]) slen++;
        if (has_prec && prec >= 0 && prec < slen) slen = prec;

        if (!fl_minus) or_(out, &pos, &cnt, n, ' ', width - slen);
        os(out, &pos, &cnt, n, s, slen);
        if (fl_minus)  or_(out, &pos, &cnt, n, ' ', width - slen);
        break;
      }

      /* ---------- character ---------- */
      case 'c': {
        unsigned char c = (unsigned char)va_arg(ap, int);

        if (!fl_minus) or_(out, &pos, &cnt, n, ' ', width - 1);
        oc(out, &pos, &cnt, n, c);
        if (fl_minus)  or_(out, &pos, &cnt, n, ' ', width - 1);
        break;
      }

      /* ---------- signed decimal ---------- */
      case 'd':
      case 'i': {
        long long val;
        if (is_llong)      val = va_arg(ap, long long);
        else if (is_long)  val = va_arg(ap, long);
        else               val = va_arg(ap, int);

        char sign = 0;
        if (val < 0) {
          sign = '-';
        } else {
          if (fl_plus)      sign = '+';
          else if (fl_space) sign = ' ';
        }

        unsigned long long uval;
        if (val < 0)
          uval = -(unsigned long long)val;
        else
          uval = (unsigned long long)val;

        char buf[24];
        int nd = ui2a(buf, uval, 10);

        fmt_int(out, &pos, &cnt, n,
                sign, NULL, 0, buf, nd, conv,
                width, prec, has_prec, fl_minus, fl_zero, fl_hash);
        break;
      }

      /* ---------- unsigned decimal / octal / hex ---------- */
      case 'u':
      case 'o':
      case 'x':
      case 'X': {
        unsigned long long uval;
        if (is_llong)      uval = va_arg(ap, unsigned long long);
        else if (is_long)  uval = va_arg(ap, unsigned long);
        else               uval = va_arg(ap, unsigned int);

        int base = (conv == 'o') ? 8 : (conv == 'u' ? 10 : 16);

        char buf[24];
        int nd = ui2a(buf, uval, base);

        const char *prefix = NULL;
        int prefix_len = 0;
        int is_zero = (nd == 1 && buf[0] == '0');
        if (fl_hash && nd > 0 && !is_zero) {
          if (conv == 'x') {
            prefix = "0x";
            prefix_len = 2;
          } else if (conv == 'X') {
            prefix = "0X";
            prefix_len = 2;
          }
        }

        fmt_int(out, &pos, &cnt, n,
                0, prefix, prefix_len, buf, nd, conv,
                width, prec, has_prec, fl_minus, fl_zero, fl_hash);
        break;
      }

      /* ---------- pointer ---------- */
      case 'p': {
        void *ptr = va_arg(ap, void *);
        unsigned long long uval = (unsigned long long)(uintptr_t)ptr;

        char buf[24];
        int nd = ui2a(buf, uval, 16);
        if (nd == 0) { buf[0] = '0'; nd = 1; }

        fmt_int(out, &pos, &cnt, n,
                0, "0x", 2, buf, nd, 'x',
                width, prec, has_prec, fl_minus, fl_zero, 0);
        break;
      }

      /* ---------- literal '%' ---------- */
      case '%': {
        oc(out, &pos, &cnt, n, '%');
        break;
      }

      /* ---------- unknown ---------- */
      default:
        oc(out, &pos, &cnt, n, '%');
        oc(out, &pos, &cnt, n, conv);
        break;
    }

    fmt++;  /* skip the conversion character */
  }

  /* ---- null-terminate ---- */
  if (out && cnt < n) out[pos] = '\0';
  else if (out && n > 0) out[n - 1] = '\0';
  return (int)cnt;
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
