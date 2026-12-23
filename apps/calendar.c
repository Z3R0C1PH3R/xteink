/* Calendar: a month at a time, with today beside it. */
#include "ui.h"
#include "assets/font_temp.h"

static int year, month;

/* "Week 52, day 357 of 365" over a bar of the year so far. */
static void draw_year(int x, int base, int w, const dsn_clock_t *c) {
  int day = ui_year_day(c->year, c->month, c->day), all = ui_leap(c->year) ? 366 : 365;
  char t[48], *p = ui_puts(t, "Week ");
  p = ui_putn(p, ui_iso_week(c->year, c->month, c->day));
  p = ui_puts(p, ", day ");
  p = ui_putn(p, day);
  p = ui_puts(p, " of ");
  ui_putn(p, all);
  cv_text_fit(SMALL, x, base, w, CV_LEFT, 1, t);
  cv_ring(x, base + 14, w, 12, 6, 2, CV_BLACK);
  cv_round(x, base + 14, w * day / all < 12 ? 12 : w * day / all, 12, 6, CV_BLACK);
}

static void draw(void) {
  dsn_clock_t c;
  int set = ui_now(&c), today = set && c.year == year && c.month == month ? c.day : 0;
  int bottom, w;
  char t[40], *p;
  ui_begin();
  bottom = cv_h - ui_foot() - 8;
  w = cv_w - 2 * GUTTER;
  if (cv_w < cv_h) {
    int foot = set ? 126 : 0;
    cv_text(HEAD, GUTTER, 52, CV_LEFT, 1, UI_MONTHS[month - 1]);
    ui_putn(t, year);
    cv_text(HEAD, cv_w - GUTTER, 52, CV_RIGHT, 1, t);
    ui_month(GUTTER, 88, w, bottom - foot - 88 - 12, year, month, today, 1);
    if (set) {
      int y = bottom - foot;
      cv_fill(GUTTER, y, w, 2, CV_BLACK);
      p = ui_puts(t, UI_DAYS[c.weekday]);
      p = ui_puts(p, ", ");
      ui_put_date(p, c.month, c.day);
      cv_text(BOLD, GUTTER, y + 40, CV_LEFT, 1, t);
      draw_year(GUTTER, y + 76, w, &c);
    }
  } else {
    int side = 236, x = GUTTER + side + 32;
    if (set) {
      cv_text(BOLD, GUTTER, 54, CV_LEFT, 1, UI_DAYS[c.weekday]);
      ui_putn(t, c.day);
      cv_text(&font_temp, GUTTER - 6, 176, CV_LEFT, 1, t);
      cv_text(HEAD, GUTTER, 238, CV_LEFT, 1, UI_MONTHS[c.month - 1]);
      ui_putn(t, c.year);
      cv_text(BODY, GUTTER, 274, CV_LEFT, 1, t);
      draw_year(GUTTER, bottom - 34, side, &c);
    } else {
      cv_text(BOLD, GUTTER, 54, CV_LEFT, 1, "Clock not set");
    }
    cv_fill(x - 16, 24, 1, bottom - 24, CV_BLACK);
    p = ui_puts(t, UI_MONTHS[month - 1]);
    *p++ = ' ';
    ui_putn(p, year);
    cv_text(HEAD, x + 14, 54, CV_LEFT, 1, t);
    ui_month(x, 84, cv_w - x - GUTTER, bottom - 84, year, month, today, 1);
  }
}

static void show(void) {
  static const ui_keys keys = {"Back", "Menu", "Earlier", "Later", "Month"};
  draw();
  ui_show(&keys);
}

static void go_today(void) {
  dsn_clock_t c;
  if (ui_now(&c)) year = c.year, month = c.month;
  else year = 2026, month = 1;
}

int main(void) {
  ui_load_turn();
  go_today();
  show();
  for (;;) {
    int e = dsn_wait_event(), t = DSN_EV_TYPE(e), step = ui_step(e);
    if (t == DSN_EV_BACK) return 0;
    if (t == DSN_EV_CONFIRM) {
      const char *items[] = {"Go to today", "A year earlier", "A year later", ui_turn_label()};
      int pick = ui_menu("Calendar", items, 4);
      if (pick == 0) go_today();
      else if (pick == 1 && year > 1970) year--;
      else if (pick == 2 && year < 2199) year++;
      else if (pick == 3) ui_apply_turn();
    } else if (step) {
      int m = year * 12 + month - 1 + step;
      if (m < 1970 * 12 || m >= 2200 * 12) continue;
      year = m / 12, month = m % 12 + 1;
    } else {
      continue;
    }
    show();
  }
}
