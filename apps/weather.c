/* Weather: now, and the days ahead, for a place the reader enters. */
#include "weather.h"
#include "assets/icons_large.h"
#include "assets/icons_medium.h"
#include "assets/font_num.h"
#include "assets/font_temp.h"

/* A figure over its name, centred in its column. */
static void stat(int x, int w, int base, const char *value, const char *name) {
  cv_text(BOLD, x + w / 2, base, CV_CENTER, 1, value);
  cv_text(SMALL, x + w / 2, base + 27, CV_CENTER, 1, name);
}

static void draw_stats(int x, int w, int base) {
  const wx_day *d = &wx.day[wx_first_day()];
  char t[24];
  int i, col = w / 4;
  if (d->rain < 0) ui_puts(t, "\xe2\x80\x93");
  else ui_puts(ui_putn(t, d->rain), "%");
  stat(x, col, base, t, "Rain");
  if (wx.humidity < 0) ui_puts(t, "\xe2\x80\x93");
  else ui_puts(ui_putn(t, wx.humidity), "%");
  stat(x + col, col, base, t, "Humidity");
  if (wx.wind < 0) ui_puts(t, "\xe2\x80\x93");
  else ui_puts(ui_putn(t, wx.wind), " km/h");
  stat(x + 2 * col, col, base, t, "Wind");
  stat(x + 3 * col, col, base, d->sunset[0] ? d->sunset : "\xe2\x80\x93", "Sunset");
  for (i = 1; i < 4 && col > 100; i++) cv_fill(x + i * col, base - 20, 1, 48, CV_BLACK);
}

/* The place, its forecast's age, then the weather now, from y in w. `air` is
   extra space above and below the picture. */
static void draw_now(int x, int y, int w, int air) {
  const wx_day *d = &wx.day[wx_first_day()];
  char t[96], *p;
  int room, narrow = w < 400;
  cv_text_fit(HEAD, x, y + 28, w - 90, CV_LEFT, 1, wx.place.name);
  ui_battery(x + w, y + 26);
  wx_status(t);
  cv_text_fit(SMALL, x, y + 60, w, CV_LEFT, 1, t);
  y += air;
  /* A wide temperature, like -21, takes room from the picture. */
  wx_put_degrees(t, wx.temp);
  room = w - 12 - cv_width(&font_temp, t);
  if (room >= ICON_LARGE_PX) wx_draw_icon(x - 6, y + 80, ICON_LARGE_PX, icons_large, wx_icon(wx.code, wx.night));
  else wx_draw_icon(x - 4, y + 108, ICON_MEDIUM_PX, icons_medium, wx_icon(wx.code, wx.night));
  cv_text(room >= ICON_MEDIUM_PX ? &font_temp : &font_num, x + w, y + 208, CV_RIGHT, 1, t);
  y += air;
  cv_text(HEAD, x, y + 284, CV_LEFT, 1, wx_words(wx.code));
  p = ui_puts(t, "Feels like ");
  p = wx_put_degrees(p, wx.feels);
  if (narrow) {
    cv_text(BODY, x, y + 318, CV_LEFT, 1, t);
    p = ui_puts(t, "High ");
  } else {
    p = ui_puts(p, ", high ");
  }
  p = wx_put_degrees(p, d->hi);
  p = ui_puts(p, ", low ");
  wx_put_degrees(p, d->lo);
  cv_text_fit(BODY, x, y + (narrow ? 348 : 320), w, CV_LEFT, 1, t);
}

static void draw_empty(const char *title, const char *line, int icon) {
  int mid = cv_w / 2, y = (cv_h - ui_foot() - 290) / 2;
  wx_draw_icon(mid - ICON_LARGE_PX / 2, y, ICON_LARGE_PX, icons_large, icon);
  cv_text_fit(HEAD, mid, y + 210, cv_w - 2 * GUTTER, CV_CENTER, 1, title);
  cv_text_fit(BODY, mid, y + 252, cv_w - 2 * GUTTER, CV_CENTER, 1, line);
  if (wx.note[0]) cv_text_fit(SMALL, mid, y + 288, cv_w - 2 * GUTTER, CV_CENTER, 1, wx.note);
}

static int ready(void) { return wx.have_place && wx_first_day() < wx.days; }

static void draw(void) {
  ui_begin();
  if (!wx.have_place) {
    draw_empty("Where are you?", "Enter a city or coordinates", WX_PARTLY_DAY);
  } else if (!ready()) {
    draw_empty(wx.place.name, "No forecast saved yet", WX_CLOUD);
  } else if (cv_w < cv_h) {
    int w = cv_w - 2 * GUTTER, y = 372, bottom = cv_h - ui_foot() - 8, row;
    draw_now(GUTTER, 20, w, 0);
    cv_fill(GUTTER, y, w, 2, CV_BLACK);
    draw_stats(GUTTER, w, y + 38);
    y += 82;
    cv_fill(GUTTER, y, w, 2, CV_BLACK);
    row = (bottom - y) / 5;
    if (row > 62) row = 62;
    wx_draw_days(GUTTER, y + 2, w, row, 5);
  } else {
    int left = (cv_w - 3 * GUTTER) / 2, x = 2 * GUTTER + left, w = cv_w - x - GUTTER, top = 20;
    int bottom = cv_h - ui_foot() - 8;
    draw_now(GUTTER, 14, left - 8, 22);
    cv_fill(x - GUTTER / 2, top, 1, bottom - top, CV_BLACK);
    wx_draw_days(x + 8, top, w - 8, (bottom - 86 - top) / 5, 5);
    cv_fill(x + 8, bottom - 80, w - 8, 2, CV_BLACK);
    draw_stats(x + 8, w - 8, bottom - 38);
  }
}

static void show(void) {
  static const ui_keys empty = {"Back", "Enter", "", "", ""};
  static const ui_keys full = {"Back", "Menu", "", "Refresh", "Refresh"};
  draw();
  ui_show(wx.have_place ? &full : &empty);
}

int main(void) {
  ui_load_turn();
  wx_load();
  show();
  for (;;) {
    int e = dsn_wait_event(), t = DSN_EV_TYPE(e);
    if (t == DSN_EV_BACK) return 0;
    if (t == DSN_EV_CONFIRM && !wx.have_place) {
      wx_ask_place(draw);
    } else if (t == DSN_EV_CONFIRM) {
      const char *items[] = {"Refresh", "Change place", ui_turn_label()};
      int pick = ui_menu("Weather", items, 3);
      if (pick == 0) wx_refresh(draw);
      else if (pick == 1) wx_ask_place(draw);
      else if (pick == 2) ui_apply_turn();
    } else if (wx.have_place && ui_step(e)) {
      wx_refresh(draw);
    } else {
      continue;
    }
    show();
  }
}
