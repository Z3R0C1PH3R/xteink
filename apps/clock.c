/* Clock: the time as large as the screen allows. Apps get no timer, so it shows
   the moment it was drawn, and says so; any direction key reads it again. */
#include "ui.h"
#include "assets/font_clock.h"

static void draw(void) {
  dsn_clock_t c;
  int set = ui_now(&c), mid = cv_w / 2, bottom, digits = font_clock.cap;
  char t[40], *p;
  ui_begin();
  mid = cv_w / 2;
  bottom = cv_h - ui_foot();
  if (!set) {
    cv_text(HEAD, mid, bottom / 2 - 10, CV_CENTER, 1, "The clock isn't set");
    cv_text_fit(BODY, mid, bottom / 2 + 30, cv_w - 2 * GUTTER, CV_CENTER, 1, "Set the time in Settings first");
    return;
  }
  cv_text(BOLD, GUTTER, 40, CV_LEFT, 1, c.hour < 12 ? "AM" : "PM");
  ui_battery(cv_w - GUTTER, 40);
  if (cv_w < cv_h) {
    /* Hours over minutes. */
    int gap = 44, date = 96, y = 60 + (bottom - 60 - 2 * digits - gap - date) / 2;
    ui_put2(t, c.hour % 12 ? c.hour % 12 : 12);
    cv_text(&font_clock, mid, y + digits, CV_CENTER, 1, t);
    ui_put2(t, c.minute);
    cv_text(&font_clock, mid, y + 2 * digits + gap, CV_CENTER, 1, t);
    y += 2 * digits + gap + 58;
    cv_text(HEAD, mid, y, CV_CENTER, 1, UI_DAYS[c.weekday]);
    p = ui_put_date(t, c.month, c.day);
    *p++ = ' ';
    ui_putn(p, c.year);
    cv_text(BODY, mid, y + 38, CV_CENTER, 1, t);
  } else {
    int y = 50 + (bottom - 50 - digits - 62) / 2;
    ui_put_time(t, c.hour, c.minute, 0);
    cv_text(&font_clock, mid, y + digits, CV_CENTER, 1, t);
    p = ui_puts(t, UI_DAYS[c.weekday]);
    p = ui_puts(p, ", ");
    p = ui_put_date(p, c.month, c.day);
    *p++ = ' ';
    ui_putn(p, c.year);
    cv_text(HEAD, mid, y + digits + 62, CV_CENTER, 1, t);
  }
}

static void show(void) {
  static const ui_keys keys = {"Back", "Menu", "", "Update", "Update"};
  draw();
  ui_show(&keys);
}

int main(void) {
  ui_load_turn();
  show();
  for (;;) {
    int e = dsn_wait_event(), t = DSN_EV_TYPE(e);
    if (t == DSN_EV_BACK) return 0;
    if (t == DSN_EV_CONFIRM) {
      const char *items[] = {"Update the time", ui_turn_label()};
      if (ui_menu("Clock", items, 2) == 1) ui_apply_turn();
    } else if (!ui_step(e)) {
      continue;
    }
    show();
  }
}
