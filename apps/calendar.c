/* Calendar: month grid. Prev/Next change month, Confirm jumps to today. */
#include "ui.h"

static int W, H, HINT;
static dsn_clock_t TODAY;
static int HAVE_TODAY;
static int year, month, sel_day;

static void clamp_sel(void) {
  int dim = ui_month_days(year, month);
  if (sel_day < 1) sel_day = 1;
  if (sel_day > dim) sel_day = dim;
}

static void go_month(int delta) {
  month += delta;
  while (month < 1) {
    month += 12;
    year--;
  }
  while (month > 12) {
    month -= 12;
    year++;
  }
  clamp_sel();
}

static void draw(void) {
  char title[32], detail[24], foot[48];
  int bh = ui_bar_height();
  int top = 8 + bh + 12;
  int small = dsn_line_height(DSN_FONT_SMALL);
  int body = dsn_line_height(DSN_FONT_BODY);
  int grid_top, cell_w, cell_h, rows = 6;
  int first, dim, i;
  char *p;

  dsn_clear();
  p = title;
  p = ui_puts(p, ui_month_long(month));
  *p++ = ' ';
  p = ui_putn(p, year);
  *p = 0;
  ui_format_battery(detail);
  ui_bar(W, title, detail);

  cell_w = (W - 2 * UI_GUTTER) / 7;
  grid_top = top + small + 8;
  cell_h = body + 10;
  if (grid_top + rows * cell_h > H - HINT - small - 28)
    cell_h = (H - HINT - small - 28 - grid_top) / rows;
  if (cell_h < body) cell_h = body;

  for (i = 0; i < 7; i++) {
    ui_text(UI_GUTTER + i * cell_w, top, cell_w, DSN_FONT_SMALL, DSN_ALIGN_CENTER, DSN_TEXT_BOLD, ui_wday_short(i));
  }

  first = ui_weekday(year, month, 1);
  dim = ui_month_days(year, month);
  for (i = 0; i < dim; i++) {
    int day = i + 1;
    int slot = first + i;
    int col = slot % 7, row = slot / 7;
    int x = UI_GUTTER + col * cell_w;
    int y = grid_top + row * cell_h;
    char num[4], *np = num;
    int today = HAVE_TODAY && year == TODAY.year && month == TODAY.month && day == TODAY.day;
    np = ui_putn(np, day);
    *np = 0;
    if (day == sel_day) dsn_fill_round(x + 2, y, cell_w - 4, cell_h - 2, DSN_LIGHT_GRAY, 6, DSN_CORNERS_ALL);
    if (today) dsn_stroke(x + 2, y, cell_w - 4, cell_h - 2, DSN_BLACK, 2, 6, DSN_CORNERS_ALL);
    ui_text(x, y + (cell_h - body) / 2, cell_w, DSN_FONT_BODY, DSN_ALIGN_CENTER, today ? DSN_TEXT_BOLD : 0, num);
  }

  p = foot;
  p = ui_puts(p, ui_wday_long(ui_weekday(year, month, sel_day)));
  p = ui_puts(p, "  ");
  p = ui_putn(p, sel_day);
  *p++ = ' ';
  p = ui_puts(p, ui_month_short(month));
  *p = 0;
  ui_hint_line(W, H, HINT, "Prev/Next month. Confirm today. Back leaves.");
  ui_text(UI_GUTTER, H - HINT - small - body - 16, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0, foot);
  dsn_button_hints("Back\nToday\nPrev\nNext", 20);
  dsn_refresh();
}

int main(void) {
  W = dsn_screen_width();
  H = dsn_screen_height();
  HINT = ui_hint_height();
  HAVE_TODAY = ui_read_clock(&TODAY);
  if (HAVE_TODAY) {
    year = TODAY.year;
    month = TODAY.month;
    sel_day = TODAY.day;
  } else {
    year = 2026;
    month = 12;
    sel_day = 1;
  }
  draw();
  for (;;) {
    int e = dsn_wait_event(), t = DSN_EV_TYPE(e);
    if (t == DSN_EV_BACK) return 0;
    if (t == DSN_EV_PREV) {
      go_month(-1);
    } else if (t == DSN_EV_NEXT) {
      go_month(1);
    } else if (t == DSN_EV_CONFIRM) {
      HAVE_TODAY = ui_read_clock(&TODAY);
      if (HAVE_TODAY) {
        year = TODAY.year;
        month = TODAY.month;
        sel_day = TODAY.day;
      }
    } else if (t == DSN_EV_TAP) {
      int x = DSN_EV_X(e) - UI_GUTTER;
      int y = DSN_EV_Y(e);
      int bh = ui_bar_height();
      int small = dsn_line_height(DSN_FONT_SMALL);
      int body = dsn_line_height(DSN_FONT_BODY);
      int top = 8 + bh + 12;
      int grid_top = top + small + 8;
      int cell_w = (W - 2 * UI_GUTTER) / 7;
      int cell_h = body + 10;
      int first = ui_weekday(year, month, 1);
      int dim = ui_month_days(year, month);
      if (x >= 0 && y >= grid_top) {
        int col = x / cell_w, row = (y - grid_top) / cell_h;
        int day = row * 7 + col - first + 1;
        if (col >= 0 && col < 7 && day >= 1 && day <= dim) sel_day = day;
        else continue;
      } else {
        continue;
      }
    } else {
      continue;
    }
    draw();
  }
}
