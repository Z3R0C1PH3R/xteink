/* Weather: Open-Meteo forecast. The reader enters a city or lat,lon. */
#include "weather.h"

static int W, H, HINT, SEL;
static wx_state WX;

static const char *const ACTIONS[] = {"Refresh", "Location"};
#define NACT 2

static void draw_loading(const char *msg) {
  dsn_clear();
  ui_bar(W, "Weather", WX.place);
  ui_text(UI_GUTTER, H / 2 - dsn_line_height(DSN_FONT_BODY), W - 2 * UI_GUTTER,
          DSN_FONT_BODY, DSN_ALIGN_CENTER, 0, msg);
  dsn_refresh();
}

static void draw_actions(int top) {
  int body = dsn_line_height(DSN_FONT_BODY);
  int row_h = ui_bar_height();
  int i;
  for (i = 0; i < NACT; i++) {
    int x = UI_GUTTER + i * ((W - 2 * UI_GUTTER) / NACT);
    int cw = (W - 2 * UI_GUTTER) / NACT - 8;
    if (i == SEL) dsn_fill_round(x, top, cw, row_h, DSN_BLACK, 8, DSN_CORNERS_ALL);
    else dsn_stroke(x, top, cw, row_h, DSN_BLACK, 1, 8, DSN_CORNERS_ALL);
    ui_text(x, top + (row_h - body) / 2, cw, DSN_FONT_BODY, DSN_ALIGN_CENTER,
            i == SEL ? DSN_TEXT_INVERTED : 0, ACTIONS[i]);
  }
}

static void draw(void) {
  char line[64], temp[16], wind[16];
  int bh = ui_bar_height();
  int y = 8 + bh + 16;
  int title = dsn_line_height(DSN_FONT_TITLE);
  int body = dsn_line_height(DSN_FONT_BODY);
  int small = dsn_line_height(DSN_FONT_SMALL);
  int i;
  char *p;
  int action_top;

  dsn_clear();
  ui_bar(W, "Weather", WX.have_place ? WX.place : "No location");

  if (!WX.have_place) {
    ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0,
            "Enter a city name, or coordinates as lat,lon.");
    y += body + 12;
    if (WX.status[0])
      ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_SMALL, DSN_ALIGN_LEFT, 0, WX.status);
    action_top = H - HINT - small - 20 - bh;
    SEL = 1;
    draw_actions(action_top);
    ui_hint_line(W, H, HINT, "Confirm opens the keyboard. Back leaves.");
    dsn_button_hints("Back\nEnter\nPrev\nNext", 20);
    dsn_refresh();
    return;
  }

  if (!WX.have_forecast) {
    ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0,
            WX.status[0] ? WX.status : "No forecast yet.");
  } else {
    wx_format_temp(temp, WX.temp_t);
    ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_TITLE, DSN_ALIGN_LEFT, DSN_TEXT_BOLD, temp);
    ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_TITLE, DSN_ALIGN_RIGHT, 0, wx_code_label(WX.code));
    y += title + 12;

    p = line;
    p = ui_puts(p, "Humidity ");
    p = ui_putn(p, WX.humidity);
    p = ui_puts(p, "%   Wind ");
    wx_format_temp(wind, WX.wind_t);
    {
      char *q = wind;
      while (*q && *q != 'C') q++;
      if (*q == 'C') {
        q[0] = ' ';
        q[1] = 'k';
        q[2] = 'm';
        q[3] = '/';
        q[4] = 'h';
        q[5] = 0;
      }
    }
    p = ui_puts(p, wind);
    *p = 0;
    ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0, line);
    y += body + 16;
    dsn_line(UI_GUTTER, y, W - UI_GUTTER, y, 1, DSN_LIGHT_GRAY);
    y += 12;

    action_top = H - HINT - small - 20 - bh;
    for (i = 0; i < WX_DAYS; i++) {
      char maxs[12], mins[12];
      int row_h = body + 8;
      if (y + row_h > action_top - 8) break;
      wx_format_temp(maxs, WX.day_max_t[i]);
      wx_format_temp(mins, WX.day_min_t[i]);
      ui_text(UI_GUTTER, y, 90, DSN_FONT_BODY, DSN_ALIGN_LEFT, i == 0 ? DSN_TEXT_BOLD : 0,
              WX.day_label[i][0] ? WX.day_label[i] : ui_wday_short(i));
      ui_text(UI_GUTTER + 96, y, W - 2 * UI_GUTTER - 96, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0, wx_code_label(WX.day_code[i]));
      p = line;
      p = ui_puts(p, mins);
      p = ui_puts(p, " / ");
      p = ui_puts(p, maxs);
      *p = 0;
      ui_text(UI_GUTTER, y, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_RIGHT, 0, line);
      y += row_h;
    }
  }

  action_top = H - HINT - small - 20 - bh;
  draw_actions(action_top);
  ui_hint_line(W, H, HINT, "Prev/Next choose Refresh or Location. Confirm runs it.");
  dsn_button_hints("Back\nOpen\nPrev\nNext", 19);
  dsn_refresh();
}

static void refresh_now(void) {
  draw_loading("Fetching forecast...");
  wx_refresh(&WX);
}

static void enter_location(void) {
  draw_loading("Enter city or lat,lon");
  wx_ask_location(&WX);
}

static void activate(void) {
  if (SEL == 1 || !WX.have_place) enter_location();
  else refresh_now();
}

int main(void) {
  W = dsn_screen_width();
  H = dsn_screen_height();
  HINT = ui_hint_height();
  SEL = 0;
  wx_boot(&WX);
  if (!WX.have_place) {
    enter_location();
  } else if (!WX.have_forecast) {
    refresh_now();
  }
  draw();

  for (;;) {
    int e = dsn_wait_event(), t = DSN_EV_TYPE(e);
    if (t == DSN_EV_BACK) return 0;
    if (t == DSN_EV_PREV) SEL = (SEL + NACT - 1) % NACT;
    else if (t == DSN_EV_NEXT) SEL = (SEL + 1) % NACT;
    else if (t == DSN_EV_CONFIRM && (e & DSN_EV_HELD)) enter_location();
    else if (t == DSN_EV_CONFIRM || t == DSN_EV_TAP) activate();
    else continue;
    draw();
  }
}
