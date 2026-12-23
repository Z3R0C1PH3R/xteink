/* Shared drawing and string helpers for the X4C dessen apps.
   Freestanding: no libc. Text boxes are always at least one line tall. */
#pragma once
#include "dessen.h"

#define UI_GUTTER 24

static int ui_len(const char *s) {
  int n = 0;
  while (s[n]) n++;
  return n;
}

static char *ui_puts(char *p, const char *s) {
  while (*s) *p++ = *s++;
  return p;
}

static char *ui_putn(char *p, int v) {
  char tmp[12];
  int i = 0;
  unsigned n;
  if (v < 0) {
    *p++ = '-';
    n = (unsigned)(-v);
  } else {
    n = (unsigned)v;
  }
  if (n == 0) {
    *p++ = '0';
    return p;
  }
  while (n && i < 12) {
    tmp[i++] = (char)('0' + n % 10);
    n /= 10;
  }
  while (i) *p++ = tmp[--i];
  return p;
}

static char *ui_put2(char *p, int v) {
  if (v < 0) v = 0;
  *p++ = (char)('0' + (v / 10) % 10);
  *p++ = (char)('0' + v % 10);
  return p;
}

static int ui_eq(const char *a, const char *b) {
  while (*a && *a == *b) {
    a++;
    b++;
  }
  return *a == *b;
}

static const char *ui_find(const char *s, const char *key) {
  int k = ui_len(key);
  for (; *s; s++) {
    int i = 0;
    while (i < k && s[i] == key[i]) i++;
    if (i == k) return s + k;
  }
  return 0;
}

static int ui_parse_int(const char *s, int *out) {
  int sign = 1, v = 0, n = 0;
  if (!s) return 0;
  while (*s == ' ' || *s == '\n' || *s == '\t' || *s == '"') s++;
  if (*s == '-') {
    sign = -1;
    s++;
  }
  while (*s >= '0' && *s <= '9') {
    v = v * 10 + (*s - '0');
    s++;
    n++;
  }
  if (!n) return 0;
  *out = sign * v;
  return 1;
}

/* Parse a JSON number into tenths, so 24.7 becomes 247 and -3 becomes -30. */
static int ui_parse_tenths(const char *s, int *out) {
  int sign = 1, v = 0, n = 0, tenth = 0;
  if (!s) return 0;
  while (*s == ' ' || *s == '\n' || *s == '\t' || *s == '"') s++;
  if (*s == '-') {
    sign = -1;
    s++;
  }
  while (*s >= '0' && *s <= '9') {
    v = v * 10 + (*s - '0');
    s++;
    n++;
  }
  if (*s == '.' && s[1] >= '0' && s[1] <= '9') tenth = s[1] - '0';
  if (!n) return 0;
  *out = sign * (v * 10 + tenth);
  return 1;
}

static void ui_copy(char *dst, int cap, const char *src) {
  int i = 0;
  if (cap <= 0) return;
  while (src[i] && i + 1 < cap) {
    dst[i] = src[i];
    i++;
  }
  dst[i] = 0;
}

static int ui_leap(int y) {
  return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

static int ui_month_days(int y, int m) {
  static const unsigned char d[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m < 1 || m > 12) return 30;
  if (m == 2 && ui_leap(y)) return 29;
  return d[m];
}

/* 0 = Sunday .. 6 = Saturday */
static int ui_weekday(int y, int m, int d) {
  static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) y -= 1;
  return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

static const char *ui_wday_short(int w) {
  static const char *n[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  if (w < 0 || w > 6) return "";
  return n[w];
}

static const char *ui_wday_long(int w) {
  static const char *n[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
  if (w < 0 || w > 6) return "";
  return n[w];
}

static const char *ui_month_short(int m) {
  static const char *n[] = {"", "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                            "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  if (m < 1 || m > 12) return "";
  return n[m];
}

static const char *ui_month_long(int m) {
  static const char *n[] = {"", "January", "February", "March", "April", "May", "June",
                            "July", "August", "September", "October", "November", "December"};
  if (m < 1 || m > 12) return "";
  return n[m];
}

static int ui_read_clock(dsn_clock_t *c) {
  if (dsn_clock(c, sizeof *c) != 0) {
    c->year = 0;
    c->month = 0;
    c->day = 0;
    c->hour = 0;
    c->minute = 0;
    c->second = 0;
    c->weekday = 0;
    return 0;
  }
  return 1;
}

static void ui_format_time(char *buf, const dsn_clock_t *c, int with_seconds) {
  char *p = buf;
  int h = c->hour % 12;
  if (h == 0) h = 12;
  p = ui_putn(p, h);
  *p++ = ':';
  p = ui_put2(p, c->minute);
  if (with_seconds) {
    *p++ = ':';
    p = ui_put2(p, c->second);
  }
  *p++ = ' ';
  *p++ = c->hour < 12 ? 'A' : 'P';
  *p++ = 'M';
  *p = 0;
}

static void ui_format_date(char *buf, const dsn_clock_t *c) {
  char *p = buf;
  p = ui_puts(p, ui_wday_long(c->weekday));
  p = ui_puts(p, ", ");
  p = ui_putn(p, c->day);
  *p++ = ' ';
  p = ui_puts(p, ui_month_long(c->month));
  *p++ = ' ';
  p = ui_putn(p, c->year);
  *p = 0;
}

static void ui_format_battery(char *buf) {
  int b = dsn_battery();
  char *p = buf;
  if (b < 0) {
    buf[0] = 0;
    return;
  }
  p = ui_putn(p, b & 0xff);
  *p++ = '%';
  if (((b >> 8) & 0xff) == DSN_PWR_CHARGING) p = ui_puts(p, " charging");
  *p = 0;
}

static int ui_bar_height(void) {
  return dsn_line_height(DSN_FONT_BODY) + 16;
}

static void ui_text(int x, int y, int w, int font, int align, int flags, const char *s) {
  int lh = dsn_line_height(font);
  dsn_text_box(x, y, w, lh, s, ui_len(s), font, align, 1, flags);
}

static void ui_bar(int w, const char *title, const char *detail) {
  int bh = ui_bar_height();
  int lh = dsn_line_height(DSN_FONT_BODY);
  int y = 8;
  ui_text(UI_GUTTER, y + (bh - lh) / 2, w - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_LEFT, DSN_TEXT_BOLD, title);
  if (detail && detail[0])
    ui_text(UI_GUTTER, y + (bh - lh) / 2, w - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_RIGHT, 0, detail);
  dsn_line(0, 8 + bh, w, 8 + bh, 1, DSN_LIGHT_GRAY);
}

static void ui_hint_line(int w, int h, int hint_h, const char *s) {
  int lh = dsn_line_height(DSN_FONT_SMALL);
  int y = h - hint_h - lh - 8;
  ui_text(UI_GUTTER, y, w - 2 * UI_GUTTER, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0, s);
}

static int ui_hint_height(void) {
  dsn_device_info info;
  dsn_device(&info, sizeof info);
  return info.hint_height;
}

/* Seven-segment digit, dw wide and 2*dw tall. */
static void ui_digit(int x, int y, int dw, int d) {
  static const unsigned char seg[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
  int t = dw / 5 < 3 ? 3 : dw / 5, half = dw, m = (d >= 0 && d <= 9) ? seg[d] : 0;
  if (m & 0x01) dsn_fill(x, y, dw, t, DSN_BLACK);
  if (m & 0x02) dsn_fill(x + dw - t, y, t, half, DSN_BLACK);
  if (m & 0x04) dsn_fill(x + dw - t, y + half, t, half, DSN_BLACK);
  if (m & 0x08) dsn_fill(x, y + 2 * half - t, dw, t, DSN_BLACK);
  if (m & 0x10) dsn_fill(x, y + half, t, half, DSN_BLACK);
  if (m & 0x20) dsn_fill(x, y, t, half, DSN_BLACK);
  if (m & 0x40) dsn_fill(x, y + half - t / 2, dw, t, DSN_BLACK);
}

static void ui_big_time(int x, int y, int dw, int hour, int minute) {
  int gap = dw / 4, colon = dw / 3;
  int h12 = hour % 12;
  if (h12 == 0) h12 = 12;
  if (h12 >= 10) {
    ui_digit(x, y, dw, 1);
    x += dw + gap;
  }
  ui_digit(x, y, dw, h12 % 10);
  x += dw + gap;
  dsn_fill(x, y + dw / 2, colon / 2, colon / 2, DSN_BLACK);
  dsn_fill(x, y + dw + dw / 2, colon / 2, colon / 2, DSN_BLACK);
  x += colon;
  ui_digit(x, y, dw, minute / 10);
  x += dw + gap;
  ui_digit(x, y, dw, minute % 10);
}

static int ui_big_time_width(int dw, int hour) {
  int gap = dw / 4, colon = dw / 3;
  int h12 = hour % 12;
  int digits = (h12 == 0 || h12 >= 10) ? 4 : 3;
  return digits * dw + (digits - 1) * gap + colon;
}
