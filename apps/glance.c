/* Glance: clock, calendar and weather on one screen. Optional home launcher. */
#include "weather.h"

static int W, H, HINT;
static dsn_clock_t CLK;
static int HAVE_CLK;
static wx_state WX;
static int sel; /* 0 Library, 1 Plugins, 2 Files, 3 Weather, 4 Location */

static const char *const ACTIONS[] = {"Library", "Plugins", "Files", "Weather", "Place"};
#define NACT 5

static void draw_calendar(int x, int y, int w, int h) {
  int small = dsn_line_height(DSN_FONT_SMALL);
  int cell_w = w / 7;
  int cell_h = small + 4;
  int first, dim, i, year, month, today;
  if (!HAVE_CLK) {
    ui_text(x, y, w, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0, "Clock is not set");
    return;
  }
  year = CLK.year;
  month = CLK.month;
  today = CLK.day;
  for (i = 0; i < 7; i++)
    ui_text(x + i * cell_w, y, cell_w, DSN_FONT_SMALL, DSN_ALIGN_CENTER, DSN_TEXT_BOLD, ui_wday_short(i));
  first = ui_weekday(year, month, 1);
  dim = ui_month_days(year, month);
  for (i = 0; i < dim; i++) {
    int day = i + 1;
    int slot = first + i;
    int col = slot % 7, row = slot / 7;
    int cx = x + col * cell_w;
    int cy = y + small + 6 + row * cell_h;
    char num[4], *np = num;
    if (cy + cell_h > y + h) break;
    np = ui_putn(np, day);
    *np = 0;
    if (day == today) dsn_fill_round(cx + 1, cy, cell_w - 2, cell_h - 1, DSN_BLACK, 4, DSN_CORNERS_ALL);
    ui_text(cx, cy, cell_w, DSN_FONT_SMALL, DSN_ALIGN_CENTER, day == today ? DSN_TEXT_INVERTED : 0, num);
  }
}

static void draw(void) {
  char time[16], date[48], batt[24], temp[16], line[64];
  int bh = ui_bar_height();
  int y = 8 + bh + 10;
  int title = dsn_line_height(DSN_FONT_TITLE);
  int body = dsn_line_height(DSN_FONT_BODY);
  int small = dsn_line_height(DSN_FONT_SMALL);
  int landscape = W > H;
  int i;
  char *p;

  dsn_clear();
  ui_format_battery(batt);
  ui_bar(W, "Today", batt);

  if (HAVE_CLK) {
    ui_format_time(time, &CLK, 0);
    ui_format_date(date, &CLK);
  } else {
    ui_copy(time, sizeof time, "--:--");
    ui_copy(date, sizeof date, "Clock is not set");
  }

  if (landscape) {
    ui_text(UI_GUTTER, y, W / 2 - UI_GUTTER, DSN_FONT_TITLE, DSN_ALIGN_LEFT, DSN_TEXT_BOLD, time);
    ui_text(UI_GUTTER, y + title + 4, W / 2 - UI_GUTTER, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0, date);
    draw_calendar(W / 2, y, W / 2 - UI_GUTTER, H / 2);
    y += title + small + 20;
  } else {
    ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_TITLE, DSN_ALIGN_CENTER, DSN_TEXT_BOLD, time);
    y += title + 4;
    ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_CENTER, 0, date);
    y += body + 12;
    draw_calendar(UI_GUTTER, y, W - 2 * UI_GUTTER, small * 8);
    y += small * 8 + 8;
  }

  dsn_line(UI_GUTTER, y, W - UI_GUTTER, y, 1, DSN_LIGHT_GRAY);
  y += 10;

  if (WX.have_forecast) {
    wx_format_temp(temp, WX.temp_t);
    p = line;
    p = ui_puts(p, WX.place);
    p = ui_puts(p, "  ");
    p = ui_puts(p, temp);
    p = ui_puts(p, "  ");
    p = ui_puts(p, wx_code_label(WX.code));
    *p = 0;
    ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0, line);
    y += body + 6;
    if (WX.day_label[0][0]) {
      char maxs[12], mins[12];
      wx_format_temp(maxs, WX.day_max_t[0]);
      wx_format_temp(mins, WX.day_min_t[0]);
      p = line;
      p = ui_puts(p, "Today ");
      p = ui_puts(p, mins);
      p = ui_puts(p, " / ");
      p = ui_puts(p, maxs);
      *p = 0;
      ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0, line);
      y += small + 10;
    }
  } else {
    ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0,
            WX.have_place ? (WX.status[0] ? WX.status : "Weather not loaded") : "Choose Place and enter a city or lat,lon");
    y += body + 10;
  }

  {
    int row_h = bh;
    int top = H - HINT - small - 16 - row_h;
    if (top < y) top = y;
    for (i = 0; i < NACT; i++) {
      int x = UI_GUTTER + i * ((W - 2 * UI_GUTTER) / NACT);
      int cw = (W - 2 * UI_GUTTER) / NACT - 6;
      if (i == sel) dsn_fill_round(x, top, cw, row_h, DSN_BLACK, 8, DSN_CORNERS_ALL);
      else dsn_stroke(x, top, cw, row_h, DSN_BLACK, 1, 8, DSN_CORNERS_ALL);
      ui_text(x, top + (row_h - body) / 2, cw, DSN_FONT_SMALL, DSN_ALIGN_CENTER,
              i == sel ? DSN_TEXT_INVERTED : 0, ACTIONS[i]);
    }
  }

  ui_hint_line(W, H, HINT, "Prev/Next choose. Confirm opens. Place sets the weather location.");
  dsn_button_hints("Back\nOpen\nPrev\nNext", 19);
  dsn_refresh();
}

static void refresh_weather(void) {
  dsn_clear();
  ui_bar(W, "Today", "Weather");
  ui_text(UI_GUTTER, H / 2, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_CENTER, 0, "Fetching forecast...");
  dsn_refresh();
  if (!WX.have_place) wx_ask_location(&WX);
  else wx_refresh(&WX);
}

static void set_location(void) {
  dsn_clear();
  ui_bar(W, "Today", "Place");
  ui_text(UI_GUTTER, H / 2, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_CENTER, 0, "Enter city or lat,lon");
  dsn_refresh();
  wx_ask_location(&WX);
}

static void activate(void) {
  if (sel == 0) dsn_open_home(DSN_HOME_LIBRARY);
  else if (sel == 1) dsn_open_home(DSN_HOME_PLUGINS);
  else if (sel == 2) dsn_open_home(DSN_HOME_FILES);
  else if (sel == 3) refresh_weather();
  else set_location();
}

int main(void) {
  W = dsn_screen_width();
  H = dsn_screen_height();
  HINT = ui_hint_height();
  HAVE_CLK = ui_read_clock(&CLK);
  wx_boot(&WX);
  sel = 0;
  draw();
  for (;;) {
    int e = dsn_wait_event(), t = DSN_EV_TYPE(e);
    if (t == DSN_EV_BACK) return 0;
    if (t == DSN_EV_PREV) sel = (sel + NACT - 1) % NACT;
    else if (t == DSN_EV_NEXT) sel = (sel + 1) % NACT;
    else if (t == DSN_EV_CONFIRM && (e & DSN_EV_HELD)) set_location();
    else if (t == DSN_EV_CONFIRM) activate();
    else if (t == DSN_EV_TAP) {
      /* Tap Refresh area by selecting Refresh when tapping the lower third. */
      if (DSN_EV_Y(e) > H * 2 / 3) sel = 3, activate();
      else continue;
    } else continue;
    HAVE_CLK = ui_read_clock(&CLK);
    draw();
  }
}
