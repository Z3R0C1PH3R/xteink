/* What the X4C apps share: strings, dates, keys, the menu, and the setting that
   turns the screen. Freestanding: no libc. */
#pragma once
#include "canvas.h"

#include "assets/font_small.h"
#include "assets/font_body.h"
#include "assets/font_bold.h"
#include "assets/font_head.h"

#define GUTTER 24
#define SMALL (&font_small)
#define BODY (&font_body)
#define BOLD (&font_bold)
#define HEAD (&font_head)

/* ---- strings ---- */

static int ui_len(const char *s) { return dsn__len(s); }

static char *ui_puts(char *p, const char *s) {
  while (*s) *p++ = *s++;
  *p = 0;
  return p;
}

static char *ui_putn(char *p, int v) {
  char tmp[12];
  int i = 0;
  unsigned n = v < 0 ? 0u - (unsigned)v : (unsigned)v;
  if (v < 0) *p++ = '-';
  do tmp[i++] = (char)('0' + n % 10);
  while (n /= 10);
  while (i) *p++ = tmp[--i];
  *p = 0;
  return p;
}

static char *ui_put2(char *p, int v) {
  *p++ = (char)('0' + v / 10 % 10);
  *p++ = (char)('0' + v % 10);
  *p = 0;
  return p;
}

static void ui_copy(char *dst, int cap, const char *src) {
  int i = 0;
  while (src[i] && i + 1 < cap) dst[i] = src[i], i++;
  while (i && src[i] && (src[i] & 0xc0) == 0x80) i--; /* not half a character */
  dst[i] = 0;
}

static int ui_eq(const char *a, const char *b) {
  while (*a && *a == *b) a++, b++;
  return *a == *b;
}

/* What follows the first `key` in s, or 0. */
static const char *ui_find(const char *s, const char *key) {
  for (; *s; s++) {
    int i = 0;
    while (key[i] && s[i] == key[i]) i++;
    if (!key[i]) return s + i;
  }
  return 0;
}

static int ui_parse_int(const char *s, int *out) {
  int neg, v = 0, n = 0;
  if (!s) return 0;
  while (*s == ' ' || *s == '"') s++;
  neg = *s == '-';
  if (neg) s++;
  for (; *s >= '0' && *s <= '9' && n < 9; s++, n++) v = v * 10 + (*s - '0');
  if (!n) return 0;
  *out = neg ? -v : v;
  return 1;
}

/* A decimal number in tenths, so 24.7 is 247 and -0.4 is -4. */
static int ui_parse_tenths(const char *s, int *out) {
  int neg, v = 0, n = 0;
  if (!s) return 0;
  while (*s == ' ' || *s == '"') s++;
  neg = *s == '-';
  if (neg) s++;
  for (; *s >= '0' && *s <= '9' && n < 8; s++, n++) v = v * 10 + (*s - '0');
  if (!n) return 0;
  v *= 10;
  if (*s == '.' && s[1] >= '0' && s[1] <= '9') v += s[1] - '0';
  *out = neg ? -v : v;
  return 1;
}

/* ---- files ---- */

/* The plugins folder, which holds every app's own folder. What the apps share
   (the screen's turn, the weather place and forecast) is kept there, since each
   app's own folder is its own. */
static int ui_shared_path(const char *name, char *out, int cap) {
  int n = dsn_fs_app_dir(out, cap), i = 0;
  if (n < 0) return n;
  while (n > 0 && out[n - 1] != '/') n--;
  if (n == 0) out[n++] = '/';
  while (name[i]) {
    if (n + 1 >= cap) return DSN_ERR_TOO_BIG;
    out[n++] = name[i++];
  }
  out[n] = 0;
  return n;
}

/* Reads a whole text file, NUL-terminated. Its length, or 0. */
static int ui_read_file(const char *path, char *buf, int cap) {
  int n = dsn_fs_read(path, ui_len(path), buf, cap - 1);
  if (n < 0) n = 0;
  buf[n] = 0;
  return n;
}

/* Ends the line at *p and moves past it. */
static char *ui_take_line(char **p) {
  char *line = *p, *q = line;
  while (*q && *q != '\n') q++;
  if (*q) *q++ = 0;
  *p = q;
  return line;
}

/* ---- dates ---- */

static const char *const UI_DAYS[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const char *const UI_DAY3[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *const UI_MONTHS[] = {"January", "February", "March",     "April",   "May",      "June",
                                        "July",    "August",   "September", "October", "November", "December"};

static int ui_leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

static int ui_month_days(int y, int m) {
  static const unsigned char d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return m == 2 && ui_leap(y) ? 29 : d[m - 1];
}

/* Days since 1970-01-01. */
static int ui_day_number(int y, int m, int d) {
  int era, yoe, doy;
  if (m <= 2) y--;
  era = y / 400;
  yoe = y - era * 400;
  doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

/* 0 = Sunday. */
static int ui_weekday(int y, int m, int d) { return (ui_day_number(y, m, d) + 4) % 7; }

static int ui_year_day(int y, int m, int d) { return ui_day_number(y, m, d) - ui_day_number(y, 1, 1) + 1; }

/* The ISO 8601 week: weeks start on Monday, and week 1 holds 4 January. */
static int ui_iso_week(int y, int m, int d) {
  int day = ui_day_number(y, m, d), thursday = day - (day + 3) % 7 + 3, year = y;
  if (thursday < ui_day_number(y, 1, 1)) year--;
  else if (thursday >= ui_day_number(y + 1, 1, 1)) year++;
  return (thursday - ui_day_number(year, 1, 1)) / 7 + 1;
}

/* The clock, or 0 when it was never set. */
static int ui_now(dsn_clock_t *c) {
  return dsn_clock(c, sizeof *c) == 0 && c->month >= 1 && c->month <= 12 && c->day >= 1 && c->weekday < 7;
}

/* "9:05", or "09:05" with pad. */
static char *ui_put_time(char *p, int hour, int minute, int pad) {
  int h = hour % 12 ? hour % 12 : 12;
  p = pad ? ui_put2(p, h) : ui_putn(p, h);
  *p++ = ':';
  return ui_put2(p, minute);
}

/* "23 December" */
static char *ui_put_date(char *p, int m, int d) {
  p = ui_putn(p, d);
  *p++ = ' ';
  return ui_puts(p, UI_MONTHS[m - 1]);
}

/* ---- turning the screen ---- */

static int ui_turn;

static void ui_load_turn(void) {
  char path[128], v[8];
  ui_turn = CV_UPRIGHT;
  if (ui_shared_path("x4c-screen.txt", path, sizeof path) > 0 && ui_read_file(path, v, sizeof v))
    ui_turn = v[0] == '1' ? CV_KEYS_RIGHT : v[0] == '3' ? CV_KEYS_LEFT : CV_UPRIGHT;
}

static int ui_next_turn(void) {
  return ui_turn == CV_UPRIGHT ? CV_KEYS_RIGHT : ui_turn == CV_KEYS_RIGHT ? CV_KEYS_LEFT : CV_UPRIGHT;
}

/* The menu entry says where it leads. */
static const char *ui_turn_label(void) {
  int next = ui_next_turn();
  return next == CV_KEYS_RIGHT ? "Landscape, keys right" : next == CV_KEYS_LEFT ? "Landscape, keys left" : "Portrait";
}

static void ui_apply_turn(void) {
  char path[128], v[1];
  ui_turn = ui_next_turn();
  v[0] = (char)('0' + ui_turn);
  if (ui_shared_path("x4c-screen.txt", path, sizeof path) > 0) dsn_fs_write(path, ui_len(path), v, 1);
}

/* ---- keys ---- */

enum { UI_NONE, UI_UP, UI_RIGHT, UI_DOWN, UI_LEFT };

/* The way a key or swipe points on the screen as the reader is holding it. The
   side keys are up and down and the front pair left and right when upright;
   turning the device turns them with it. */
static int ui_direction(int e) {
  int t = DSN_EV_TYPE(e), side = e & DSN_EV_SIDEWAYS, d;
  if (t == DSN_EV_PREV) d = side ? UI_LEFT : UI_UP;
  else if (t == DSN_EV_NEXT) d = side ? UI_RIGHT : UI_DOWN;
  else if (t == DSN_EV_SWIPE_UP) d = UI_UP;
  else if (t == DSN_EV_SWIPE_DOWN) d = UI_DOWN;
  else if (t == DSN_EV_SWIPE_LEFT) d = UI_LEFT;
  else if (t == DSN_EV_SWIPE_RIGHT) d = UI_RIGHT;
  else return UI_NONE;
  if (ui_turn == CV_KEYS_RIGHT) d = d == UI_UP ? UI_LEFT : d - 1; /* a quarter back */
  if (ui_turn == CV_KEYS_LEFT) d = d == UI_LEFT ? UI_UP : d + 1;  /* a quarter on */
  return d;
}

/* -1 for back or up, 1 for on or down, 0 for any other event. */
static int ui_step(int e) {
  int d = ui_direction(e);
  return d == UI_NONE ? 0 : d == UI_UP || d == UI_LEFT ? -1 : 1;
}

/* What the keys do here. prev and next are the host's two labels; pair names
   them together where the app draws the guidance itself. */
typedef struct {
  const char *back, *confirm, *prev, *next, *pair;
} ui_keys;

static int ui_host_hints(void) {
  dsn_device_info d;
  if (ui_turn != CV_UPRIGHT) return 0; /* the host draws them upright only */
  dsn_device(&d, sizeof d);
  return d.hint_height;
}

static void ui_begin(void) {
  cv_begin(ui_turn);
  cv_report("card", "frame", 0, 0, cv_w, cv_h);
}

/* The band at the bottom that content stays out of. */
static int ui_foot(void) {
  int h = ui_host_hints();
  return h ? h : 48;
}

/* A key's name in a small outlined cap, then what it does. */
static int ui_keycap(int x, int y, const char *key, const char *does) {
  int w = (key ? cv_width(SMALL, key) : 34) + 20, h = 28;
  cv_ring(x, y, w, h, 8, 2, CV_BLACK);
  if (key) {
    cv_text(SMALL, x + 10, y + 21, CV_LEFT, 1, key);
  } else {
    cv_arrow(x + 12, y + 8, 9, 12, -1, CV_BLACK);
    cv_arrow(x + w - 21, y + 8, 9, 12, 1, CV_BLACK);
  }
  x += w + 8;
  return x + cv_text(SMALL, x, y + 21, CV_LEFT, 1, does) + (cv_w < cv_h ? 14 : 26);
}

/* Shows the frame, with the keys' names under it. */
static void ui_show(const ui_keys *k) {
  int foot = ui_foot(), hints = ui_host_hints();
  cv_fill(0, cv_h - foot, cv_w, foot, CV_WHITE);
  if (hints) {
    char s[4 * DSN_HINT_LABEL_MAX], *p = s;
    p = ui_puts(p, k->back);
    *p++ = '\n';
    p = ui_puts(p, k->confirm);
    *p++ = '\n';
    p = ui_puts(p, k->prev);
    *p++ = '\n';
    p = ui_puts(p, k->next);
    cv_present();
    dsn_button_hints(s, (int)(p - s));
  } else {
    int x = GUTTER, y = cv_h - 40;
    cv_report("card", "keys", 0, cv_h - foot, cv_w, foot);
    if (*k->confirm) x = ui_keycap(x, y, "Confirm", k->confirm);
    if (*k->pair) x = ui_keycap(x, y, 0, k->pair);
    if (*k->back) ui_keycap(x, y, "Back", ui_eq(k->back, "Back") ? "Exit" : k->back);
    cv_present();
  }
  dsn_refresh();
}

/* ---- the menu ---- */

static void ui_card(int x, int y, int w, int h) {
  cv_round(x - 6, y - 6, w + 12, h + 12, 20, CV_WHITE);
  cv_ring(x, y, w, h, 16, 3, CV_BLACK);
  cv_report("card", "card", x - 6, y - 6, w + 12, h + 12);
}

#define UI_MENU_MAX 7

/* A card over the frame on the canvas. The entry chosen, or -1. */
static int ui_menu(const char *title, const char *const *items, int n) {
  static const ui_keys keys = {"Close", "Select", "Up", "Down", "Move"};
  const int head = 66, pad = 14;
  int i, w, h, x, y, at = 0, row = (cv_h - ui_foot() - 24 - head - pad) / n;
  if (row > 50) row = 50;
  w = cv_width(HEAD, title);
  for (i = 0; i < n; i++)
    if (cv_width(BOLD, items[i]) > w) w = cv_width(BOLD, items[i]);
  w += 2 * pad + 40;
  if (w < 340) w = 340;
  if (w > cv_w - 2 * GUTTER) w = cv_w - 2 * GUTTER;
  h = head + n * row + pad;
  x = (cv_w - w) / 2;
  y = (cv_h - ui_foot() - h) / 2;
  for (;;) {
    int e, step;
    ui_card(x, y, w, h);
    cv_text_fit(HEAD, x + pad + 16, y + 48, w - 2 * pad - 32, CV_LEFT, 1, title);
    for (i = 0; i < n; i++) {
      int ry = y + head + i * row;
      cv_round(x + pad, ry, w - 2 * pad, row, 10, i == at ? CV_BLACK : CV_WHITE);
      cv_text_fit(i == at ? BOLD : BODY, x + pad + 16, ry + (row + BODY->cap) / 2, w - 2 * pad - 32, CV_LEFT, i != at, items[i]);
    }
    ui_show(&keys);
    do {
      e = dsn_wait_event();
      if (DSN_EV_TYPE(e) == DSN_EV_CONFIRM) return at;
      if (DSN_EV_TYPE(e) == DSN_EV_BACK) return -1;
      step = ui_step(e);
    } while (!step);
    at = (at + step + n) % n;
  }
}

/* A card that says what the app is waiting for, shown before a blocking call. */
static void ui_busy(const char *what) {
  static const ui_keys none = {"", "", "", "", ""};
  int w = cv_width(BOLD, what) + 72, h = 92;
  int x = (cv_w - w) / 2, y = (cv_h - ui_foot() - h) / 2;
  ui_card(x, y, w, h);
  cv_text(BOLD, cv_w / 2, y + 55, CV_CENTER, 1, what);
  ui_show(&none);
}

/* ---- small shared pieces ---- */

/* The battery, its right edge at x and its text on the baseline. */
static void ui_battery(int x, int base) {
  char s[8];
  int b = dsn_battery(), pct = b & 0xff, y = base - 16;
  if (b < 0 || pct > 100) return;
  cv_fill(x - 4, y + 5, 4, 7, CV_BLACK);
  cv_ring(x - 38, y, 34, 17, 4, 2, CV_BLACK);
  cv_fill(x - 34, y + 4, (26 * pct + 50) / 100, 9, CV_BLACK);
  ui_puts(ui_putn(s, pct), "%");
  cv_text(SMALL, x - 46, base, CV_RIGHT, 1, s);
}

/* A month's weeks in the box; a day given as `today` is marked. Rows share the
   height, so five and six week months both fill it. */
static void ui_month(int x, int y, int w, int h, int year, int month, int today, int large) {
  int first = ui_weekday(year, month, 1), days = ui_month_days(year, month), i;
  int rows = (first + days + 6) / 7, head = large ? 40 : 30, row = (h - head) / rows, cap = BODY->cap;
  for (i = 0; i < 7; i++) {
    char one[2] = {UI_DAY3[i][0], 0};
    cv_text(SMALL, x + (2 * i + 1) * w / 14, y + SMALL->cap, CV_CENTER, 1, large ? UI_DAY3[i] : one);
  }
  if (large) cv_fill(x, y + 28, w, 2, CV_BLACK);
  for (i = 1; i <= days; i++) {
    char n[4];
    int at = first + i - 1, cx = x + (2 * (at % 7) + 1) * w / 14, cy = y + head + at / 7 * row + row / 2;
    int side = row - 4 < w / 7 - 4 ? row - 4 : w / 7 - 4;
    if (side > 54) side = 54;
    ui_putn(n, i);
    if (i == today) cv_round(cx - side / 2, cy - side / 2, side, side, side / 4, CV_BLACK);
    cv_text(i == today ? BOLD : BODY, cx, cy + cap / 2, CV_CENTER, i != today, n);
  }
}
