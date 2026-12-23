/* Clock: large local time, date and battery. Confirm refreshes the reading. */
#include "ui.h"

static int W, H, HINT;
static dsn_clock_t CLK;
static int HAVE_CLK;

static void draw(void) {
  char date[48], batt[24], time[16];
  int dw, tw, x, y, body;

  dsn_clear();
  ui_format_battery(batt);
  ui_bar(W, "Clock", batt);

  body = dsn_line_height(DSN_FONT_BODY);
  y = 8 + ui_bar_height() + 24;

  if (!HAVE_CLK) {
    ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_CENTER, 0, "Clock is not set");
    ui_hint_line(W, H, HINT, "Set the clock in Settings, then Confirm.");
  } else {
    dw = W / 8;
    if (dw > 56) dw = 56;
    if (dw < 28) dw = 28;
    tw = ui_big_time_width(dw, CLK.hour);
    x = (W - tw) / 2;
    ui_big_time(x, y, dw, CLK.hour, CLK.minute);

    ui_format_time(time, &CLK, 1);
    ui_text(UI_GUTTER, y + 2 * dw + 20, W - 2 * UI_GUTTER, DSN_FONT_TITLE, DSN_ALIGN_CENTER, 0, time);

    ui_format_date(date, &CLK);
    ui_text(UI_GUTTER, y + 2 * dw + 20 + dsn_line_height(DSN_FONT_TITLE) + 12,
            W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_CENTER, 0, date);

    {
      char *p = date;
      p = ui_puts(p, "Seconds ");
      p = ui_put2(p, CLK.second);
      *p = 0;
      ui_text(UI_GUTTER, y + 2 * dw + 20 + dsn_line_height(DSN_FONT_TITLE) + 12 + body + 8,
              W - 2 * UI_GUTTER, DSN_FONT_SMALL, DSN_ALIGN_CENTER, 0, date);
    }
    ui_hint_line(W, H, HINT, "Confirm refreshes. Back leaves.");
  }
  dsn_button_hints("Back\nRefresh\n\n", 14);
  dsn_refresh();
}

int main(void) {
  W = dsn_screen_width();
  H = dsn_screen_height();
  HINT = ui_hint_height();
  HAVE_CLK = ui_read_clock(&CLK);
  draw();
  for (;;) {
    int e = dsn_wait_event(), t = DSN_EV_TYPE(e);
    if (t == DSN_EV_BACK) return 0;
    if (t == DSN_EV_CONFIRM || t == DSN_EV_TAP) {
      HAVE_CLK = ui_read_clock(&CLK);
      draw();
    }
  }
}
