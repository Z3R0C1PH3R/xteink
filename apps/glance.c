/* Today: the time, the weather and the month on one screen. It can be the
   reader's home screen, so its menu also leads to the library and the rest. */
#include "weather.h"
#include "assets/icons_medium.h"
#include "assets/font_num.h"
#include "assets/font_time.h"

/* The time with the date under it, 178 tall. */
static void draw_time(int x, int y, int w) {
  dsn_clock_t c;
  char t[40], *p;
  int n;
  if (!ui_now(&c)) {
    cv_text(HEAD, x, y + 80, CV_LEFT, 1, "The clock isn't set");
    cv_text_fit(BODY, x, y + 118, w, CV_LEFT, 1, "Set the time in Settings first");
    return;
  }
  ui_put_time(t, c.hour, c.minute, 0);
  n = cv_text(&font_time, x - 6, y + font_time.cap, CV_LEFT, 1, t);
  cv_text(BOLD, x + n + 4, y + font_time.cap, CV_LEFT, 1, c.hour < 12 ? "AM" : "PM");
  p = ui_puts(t, UI_DAYS[c.weekday]);
  p = ui_puts(p, ", ");
  ui_put_date(p, c.month, c.day);
  cv_text_fit(BOLD, x, y + font_time.cap + 46, w, CV_LEFT, 1, t);
}

/* The weather in an outlined card, 148 tall. */
static void draw_weather(int x, int y, int w) {
  int first = wx_first_day(), in = x + 132, room = w - 132 - 18;
  char t[96], *p;
  cv_ring(x, y, w, 148, 16, 2, CV_BLACK);
  if (!wx.have_place || first >= wx.days) {
    wx_draw_icon(x + 14, y + 22, ICON_MEDIUM_PX, icons_medium, WX_PARTLY_DAY);
    cv_text_fit(BOLD, in, y + 62, room, CV_LEFT, 1, wx.have_place ? wx.place.name : "Add your place");
    cv_text_fit(SMALL, in, y + 92, room, CV_LEFT, 1,
                wx.note[0] ? wx.note : wx.have_place ? "Menu, then Refresh weather" : "Menu, then Set place");
    return;
  }
  wx_draw_icon(x + 14, y + 22, ICON_MEDIUM_PX, icons_medium, wx_icon(wx.code, wx.night));
  wx_put_degrees(t, wx.temp);
  cv_text(&font_num, in, y + 70, CV_LEFT, 1, t);
  p = wx_put_degrees(t, wx.day[first].hi);
  cv_text(BOLD, x + w - 20, y + 42, CV_RIGHT, 1, t);
  wx_put_degrees(p = t, wx.day[first].lo);
  cv_text(BODY, x + w - 20, y + 72, CV_RIGHT, 1, t);
  cv_text_fit(BOLD, in, y + 104, room, CV_LEFT, 1, wx.place.name);
  if (wx.note[0]) {
    ui_puts(t, wx.note);
  } else {
    p = ui_puts(t, wx_words(wx.code));
    if (wx.at.month) wx_put_age(ui_puts(p, ", "));
  }
  cv_text_fit(SMALL, in, y + 130, room, CV_LEFT, 1, t);
}

static void draw_month(int x, int y, int w, int h) {
  dsn_clock_t c;
  if (!ui_now(&c)) return;
  ui_month(x, y, w, h, c.year, c.month, c.day, 0);
}

static void draw(void) {
  int bottom;
  ui_begin();
  bottom = cv_h - ui_foot() - 8;
  if (cv_w < cv_h) {
    int w = cv_w - 2 * GUTTER;
    ui_battery(cv_w - GUTTER, 38);
    draw_time(GUTTER, 60, w);
    draw_weather(GUTTER, 238, w);
    draw_month(GUTTER, 414, w, bottom - 414);
  } else {
    int left = 398, x = GUTTER + left + 28;
    draw_time(GUTTER, 34, left);
    draw_weather(GUTTER, bottom - 158, left);
    ui_battery(cv_w - GUTTER, 38);
    draw_month(x, 72, cv_w - x - GUTTER, bottom - 72);
  }
}

static void show(void) {
  static const ui_keys keys = {"Back", "Menu", "", "Update", "Update"};
  draw();
  ui_show(&keys);
}

int main(void) {
  ui_load_turn();
  wx_load();
  show();
  for (;;) {
    int e = dsn_wait_event(), t = DSN_EV_TYPE(e);
    if (t == DSN_EV_BACK) return 0;
    if (t == DSN_EV_CONFIRM) {
      const char *items[] = {"Refresh weather", wx.have_place ? "Change place" : "Set place", ui_turn_label(),
                             "Library", "Files", "Plugins", "Settings"};
      int skip = !wx.have_place, pick = ui_menu("Today", items + skip, 7 - skip);
      if (pick >= 0) pick += skip;
      if (pick == 0) wx_refresh(draw);
      else if (pick == 1) wx_ask_place(draw);
      else if (pick == 2) ui_apply_turn();
      else if (pick == 3) dsn_open_home(DSN_HOME_LIBRARY);
      else if (pick == 4) dsn_open_home(DSN_HOME_FILES);
      else if (pick == 5) dsn_open_home(DSN_HOME_PLUGINS);
      else if (pick == 6) dsn_open_home(DSN_HOME_SETTINGS);
    } else if (!ui_step(e)) {
      continue;
    }
    show();
  }
}
