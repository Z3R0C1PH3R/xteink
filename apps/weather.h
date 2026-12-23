/* The weather: the place the reader entered, its forecast, and how it is drawn.
   Weather and Today share both through files in the plugins folder. */
#pragma once
#include "ui.h"

enum {
  WX_SUN, WX_MOON, WX_PARTLY_DAY, WX_PARTLY_NIGHT, WX_CLOUD, WX_FOG, WX_DRIZZLE, WX_RAIN, WX_SNOW, WX_STORM
};
#include "assets/icons_small.h"

#define WX_DAYS 7 /* asked for, so a forecast a day or two old still has days to show */
#define WX_FOUND 6
#define WX_BUF 8192

typedef struct {
  char name[64], region[80], lat[14], lon[14];
} wx_place;

typedef struct {
  int number, weekday; /* days since 1970, and 0 = Sunday */
  int code, hi, lo, rain; /* whole degrees; rain is a percentage, or -1 */
  char sunset[6];
} wx_day;

static struct {
  int have_place, days, rain;
  wx_place place;
  int temp, feels, humidity, wind, code, night;
  wx_day day[WX_DAYS];
  dsn_clock_t at; /* when it was fetched */
  char note[72];  /* what went wrong, or empty */
} wx;

static char wx_buf[WX_BUF];

/* ---- meaning ---- */

static int wx_round(int tenths) { return (tenths + (tenths < 0 ? -5 : 5)) / 10; }

static int wx_icon(int code, int night) {
  if (code <= 1) return night ? WX_MOON : WX_SUN;
  if (code == 2) return night ? WX_PARTLY_NIGHT : WX_PARTLY_DAY;
  if (code == 3) return WX_CLOUD;
  if (code <= 48) return WX_FOG;
  if (code <= 57) return WX_DRIZZLE;
  if (code <= 67) return WX_RAIN;
  if (code <= 77) return WX_SNOW;
  if (code <= 82) return WX_RAIN;
  if (code <= 86) return WX_SNOW;
  return WX_STORM;
}

static const char *wx_words(int code) {
  switch (code) {
    case 0: return "Clear";
    case 1: return "Mostly clear";
    case 2: return "Partly cloudy";
    case 3: return "Overcast";
    case 45: case 48: return "Fog";
    case 51: case 53: case 55: return "Drizzle";
    case 56: case 57: return "Icy drizzle";
    case 61: return "Light rain";
    case 63: return "Rain";
    case 65: return "Heavy rain";
    case 66: case 67: return "Freezing rain";
    case 71: return "Light snow";
    case 73: case 77: return "Snow";
    case 75: return "Heavy snow";
    case 80: case 81: return "Showers";
    case 82: return "Heavy showers";
    case 85: case 86: return "Snow showers";
    case 95: return "Thunderstorm";
    case 96: case 99: return "Storm with hail";
    default: return "Unknown";
  }
}

/* "25°", with a true minus sign. */
static char *wx_put_degrees(char *p, int t) {
  if (t < 0) p = ui_puts(p, "\xe2\x88\x92"), t = -t;
  return ui_puts(ui_putn(p, t), "\xc2\xb0");
}

/* ---- reading the answers ---- */

/* Each JSON list is walked by its own cursor. The item at *p, and moves on. */
static const char *wx_item(const char **p) {
  const char *s = *p, *q;
  if (!s) return 0;
  while (*s == '[' || *s == ',' || *s == ' ') s++;
  if (!*s || *s == ']') return *p = 0;
  for (q = s; *q && *q != ',' && *q != ']';) q++;
  *p = q;
  return s;
}

static int wx_two(const char *s) { return (s[0] - '0') * 10 + s[1] - '0'; }

static int wx_read_forecast(const char *json) {
  const char *now = ui_find(json, "\"current\":"), *daily = ui_find(json, "\"daily\":");
  const char *time, *code, *hi, *lo, *rain, *set, *s;
  int t, day = 1;
  wx.days = 0;
  if (!now || !daily) return 0;
  if (!ui_parse_tenths(ui_find(now, "\"temperature_2m\":"), &t)) return 0;
  wx.temp = wx_round(t);
  if (!ui_parse_int(ui_find(now, "\"weather_code\":"), &wx.code)) return 0;
  wx.feels = ui_parse_tenths(ui_find(now, "\"apparent_temperature\":"), &t) ? wx_round(t) : wx.temp;
  if (!ui_parse_int(ui_find(now, "\"relative_humidity_2m\":"), &wx.humidity)) wx.humidity = -1;
  wx.wind = ui_parse_tenths(ui_find(now, "\"wind_speed_10m\":"), &t) ? wx_round(t) : -1;
  ui_parse_int(ui_find(now, "\"is_day\":"), &day);
  wx.night = !day;
  time = ui_find(daily, "\"time\":");
  code = ui_find(daily, "\"weather_code\":");
  hi = ui_find(daily, "\"temperature_2m_max\":");
  lo = ui_find(daily, "\"temperature_2m_min\":");
  rain = ui_find(daily, "\"precipitation_probability_max\":");
  set = ui_find(daily, "\"sunset\":");
  while (wx.days < WX_DAYS && (s = wx_item(&time)) != 0) {
    wx_day *d = &wx.day[wx.days];
    int y, m, dom, a, b;
    if (ui_len(s) < 11 || !ui_parse_int(s, &y)) break; /* "2026-12-23" */
    m = wx_two(s + 6), dom = wx_two(s + 9);
    if (m < 1 || m > 12 || dom < 1 || dom > 31) break;
    d->number = ui_day_number(y, m, dom);
    d->weekday = ui_weekday(y, m, dom);
    if (!ui_parse_int(wx_item(&code), &d->code)) break;
    if (!ui_parse_tenths(wx_item(&hi), &a) || !ui_parse_tenths(wx_item(&lo), &b)) break;
    d->hi = wx_round(a), d->lo = wx_round(b);
    if (!ui_parse_int(wx_item(&rain), &d->rain)) d->rain = -1;
    s = wx_item(&set); /* "2026-12-23T17:46" */
    d->sunset[0] = 0;
    if (s && ui_len(s) > 17 && s[11] == 'T') ui_put_time(d->sunset, wx_two(s + 12), wx_two(s + 15), 0);
    wx.days++;
  }
  return wx.days > 0;
}

/* ---- files ---- */

static void wx_load_place(void) {
  char path[128], text[200], *p = text;
  wx.have_place = 0;
  if (ui_shared_path("x4c-place.txt", path, sizeof path) < 0 || !ui_read_file(path, text, sizeof text)) return;
  ui_copy(wx.place.name, sizeof wx.place.name, ui_take_line(&p));
  ui_copy(wx.place.region, sizeof wx.place.region, ui_take_line(&p));
  ui_copy(wx.place.lat, sizeof wx.place.lat, ui_take_line(&p));
  ui_copy(wx.place.lon, sizeof wx.place.lon, ui_take_line(&p));
  wx.have_place = wx.place.name[0] && wx.place.lat[0] && wx.place.lon[0];
}

static int wx_save_place(void) {
  char path[128], text[200], *p = text;
  p = ui_puts(p, wx.place.name), *p++ = '\n';
  p = ui_puts(p, wx.place.region), *p++ = '\n';
  p = ui_puts(p, wx.place.lat), *p++ = '\n';
  p = ui_puts(p, wx.place.lon), *p++ = '\n';
  return ui_shared_path("x4c-place.txt", path, sizeof path) > 0 &&
         dsn_fs_write(path, ui_len(path), text, (int)(p - text)) >= 0;
}

/* The forecast file: the coordinates it is for, when it was fetched, the answer. */
static char *wx_put_key(char *p) {
  p = ui_puts(p, wx.place.lat), *p++ = ',';
  return ui_puts(p, wx.place.lon);
}

static void wx_load_forecast(void) {
  char path[128], key[32], *p = wx_buf, *when;
  int i, v[5];
  wx.days = 0;
  if (!wx.have_place || ui_shared_path("x4c-forecast.txt", path, sizeof path) < 0) return;
  if (!ui_read_file(path, wx_buf, WX_BUF)) return;
  wx_put_key(key);
  if (!ui_eq(ui_take_line(&p), key)) return; /* another place's */
  when = ui_take_line(&p);
  for (i = 0; i < 5; i++) {
    v[i] = 0;
    ui_parse_int(when, &v[i]);
    while (*when && *when != ' ') when++;
    if (*when) when++;
  }
  wx.at.year = (unsigned short)v[0], wx.at.month = (unsigned char)v[1], wx.at.day = (unsigned char)v[2];
  wx.at.hour = (unsigned char)v[3], wx.at.minute = (unsigned char)v[4];
  if (wx.at.month > 12) wx.at.month = 0;
  wx_read_forecast(p);
}

static void wx_save_forecast(const char *json, int len) {
  char path[128], head[64], *p = wx_put_key(head);
  int n, i;
  *p++ = '\n';
  p = ui_putn(p, wx.at.year), *p++ = ' ';
  p = ui_putn(p, wx.at.month), *p++ = ' ';
  p = ui_putn(p, wx.at.day), *p++ = ' ';
  p = ui_putn(p, wx.at.hour), *p++ = ' ';
  p = ui_putn(p, wx.at.minute), *p++ = '\n';
  n = (int)(p - head);
  if (n + len >= WX_BUF || ui_shared_path("x4c-forecast.txt", path, sizeof path) < 0) return;
  for (i = len - 1; i >= 0; i--) wx_buf[n + i] = json[i];
  for (i = 0; i < n; i++) wx_buf[i] = head[i];
  dsn_fs_write(path, ui_len(path), wx_buf, n + len);
}

static void wx_load(void) {
  wx.note[0] = 0;
  wx_load_place();
  wx_load_forecast();
}

/* ---- the network ---- */

static void wx_say(const char *note) { ui_copy(wx.note, sizeof wx.note, note); }

static int wx_get(const char *url) {
  int status = 0, n = dsn_request_get(wx_buf, WX_BUF, url);
  n = dsn_request_send(wx_buf, WX_BUF - 1, n, 0, 0, &status);
  if (n < 0 || status != 200) return -1;
  wx_buf[n] = 0;
  return n;
}

/* Fetches the forecast for the place. What was on screen stays when it fails.
   `redraw` puts the app's own frame back on the canvas. */
static void wx_refresh(void (*redraw)(void)) {
  char url[420], *p = url;
  int n;
  wx_say("");
  if (wx.days) redraw();
  else ui_begin(); /* nothing worth keeping behind the card */
  ui_busy("Getting the forecast\xe2\x80\xa6");
  if (dsn_wifi_connect() < 0) {
    wx_say("Couldn't join a saved Wi-Fi network");
    return;
  }
  p = ui_puts(p, "https://api.open-meteo.com/v1/forecast?latitude=");
  p = ui_puts(p, wx.place.lat);
  p = ui_puts(p, "&longitude=");
  p = ui_puts(p, wx.place.lon);
  p = ui_puts(p, "&current=temperature_2m,apparent_temperature,relative_humidity_2m,is_day,weather_code,wind_speed_10m");
  p = ui_puts(p, "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunset");
  p = ui_puts(p, "&timezone=auto");
  n = wx_get(url);
  if (n < 0) {
    wx_say("Couldn't reach the forecast service");
    return;
  }
  if (!wx_read_forecast(wx_buf)) {
    wx_load_forecast();
    wx_say("The forecast service sent no forecast");
    return;
  }
  if (!ui_now(&wx.at)) wx.at.month = 0;
  wx_save_forecast(wx_buf, n);
}

static int wx_lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

/* Whether s holds `part`, whatever the case. */
static int wx_holds(const char *s, const char *part) {
  for (; *s; s++) {
    int i = 0;
    while (part[i] && wx_lower(s[i]) == wx_lower(part[i])) i++;
    if (!part[i]) return 1;
  }
  return 0;
}

static void wx_trim(char *s) {
  int from = 0, n = 0, i;
  while (s[from] == ' ') from++;
  for (i = from; s[i]; i++) s[i - from] = s[i];
  s[i - from] = 0;
  for (i = 0; s[i]; i++)
    if (s[i] != ' ') n = i + 1;
  s[n] = 0;
}

/* The JSON string after `key` in [s, end). */
static void wx_string(const char *s, const char *end, const char *key, char *out, int cap) {
  int n = 0;
  s = ui_find(s, key);
  out[0] = 0;
  if (!s || s >= end) return;
  while (*s == ' ') s++;
  if (*s++ != '"') return;
  while (*s && *s != '"' && n + 1 < cap) {
    if (*s == '\\' && s[1]) s++;
    out[n++] = *s++;
  }
  while (n && *s && *s != '"' && (*s & 0xc0) == 0x80) n--;
  out[n] = 0;
}

static void wx_number(const char *s, const char *end, const char *key, char *out, int cap) {
  int n = 0;
  s = ui_find(s, key);
  out[0] = 0;
  if (!s || s >= end) return;
  while (*s == ' ') s++;
  while (((*s >= '0' && *s <= '9') || *s == '-' || *s == '.') && n + 1 < cap) out[n++] = *s++;
  out[n] = 0;
}

/* One coordinate within +-limit, copied to out. Past it, or 0. */
static const char *wx_coordinate(const char *s, int limit, char *out, int cap) {
  int n = 0, whole = 0, digits = 0, frac = 0;
  while (*s == ' ') s++;
  if (*s == '-') out[n++] = *s++;
  else if (*s == '+') s++;
  for (; *s >= '0' && *s <= '9' && digits < 4; s++, digits++) whole = whole * 10 + *s - '0', out[n++] = *s;
  if (!digits) return 0;
  if (*s == '.') {
    out[n++] = *s++;
    for (; *s >= '0' && *s <= '9'; s++) {
      if (*s != '0') frac = 1;
      if (n + 1 < cap) out[n++] = *s;
    }
  }
  out[n] = 0;
  while (*s == ' ') s++;
  return whole < limit || (whole == limit && !frac) ? s : 0;
}

/* "17.38, 78.48" */
static int wx_coordinates(const char *s, wx_place *out) {
  char *p = out->name;
  s = wx_coordinate(s, 90, out->lat, sizeof out->lat);
  if (!s || *s++ != ',') return 0;
  s = wx_coordinate(s, 180, out->lon, sizeof out->lon);
  if (!s || *s) return 0;
  p = ui_puts(p, out->lat);
  p = ui_puts(p, ", ");
  ui_puts(p, out->lon);
  out->region[0] = 0;
  return 1;
}

/* Looks a city up. "Paris, Texas" searches for Paris and keeps the ones in
   Texas, as the service only knows names. Fills `found`; how many, or -1. */
static int wx_search(char *city, wx_place *found) {
  static const char hex[] = "0123456789ABCDEF";
  char url[400], *p = url, *where = city;
  const char *s;
  int n = 0, pass;
  while (*where && *where != ',') where++;
  if (*where) *where++ = 0;
  wx_trim(city);
  wx_trim(where);
  p = ui_puts(p, "https://geocoding-api.open-meteo.com/v1/search?name=");
  for (s = city; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-') *p++ = (char)c;
    else *p++ = '%', *p++ = hex[c >> 4], *p++ = hex[c & 15];
  }
  ui_puts(p, "&count=10&language=en");
  if (wx_get(url) < 0) return -1;
  for (pass = *where ? 0 : 1; pass < 2 && !n; pass++) {
    const char *at = ui_find(wx_buf, "\"id\":");
    while (at && n < WX_FOUND) {
      const char *next = ui_find(at, "\"id\":"), *end = next ? next : at + ui_len(at);
      wx_place *f = &found[n];
      char country[40];
      int have;
      wx_string(at, end, "\"name\":", f->name, sizeof f->name);
      wx_string(at, end, "\"admin1\":", f->region, 36);
      wx_string(at, end, "\"country\":", country, sizeof country);
      wx_number(at, end, "\"latitude\":", f->lat, sizeof f->lat);
      wx_number(at, end, "\"longitude\":", f->lon, sizeof f->lon);
      have = ui_len(f->region);
      if (country[0]) {
        if (have) ui_puts(f->region + have, ", ");
        ui_puts(f->region + ui_len(f->region), country);
      }
      if (f->name[0] && f->lat[0] && f->lon[0] && (pass || wx_holds(f->region, where))) n++;
      at = next;
    }
  }
  return n;
}

/* Asks for a city or coordinates, and fetches the forecast there. */
static void wx_ask_place(void (*redraw)(void)) {
  static wx_place found[WX_FOUND];
  static char label[WX_FOUND][sizeof found[0].name + sizeof found[0].region + 4];
  static const char prompt[] = "City, or latitude, longitude";
  const char *items[WX_FOUND];
  char typed[64];
  int n = dsn_text_input(prompt, ui_len(prompt), typed, sizeof typed), i, at = 0;
  wx_say("");
  if (n <= 0) return;
  typed[n < (int)sizeof typed ? n : (int)sizeof typed - 1] = 0;
  wx_trim(typed);
  if (!typed[0]) return;
  if (!wx_coordinates(typed, &found[0])) {
    ui_begin();
    ui_busy("Looking it up\xe2\x80\xa6");
    if (dsn_wifi_connect() < 0) {
      wx_say("Couldn't join a saved Wi-Fi network");
      return;
    }
    n = wx_search(typed, found);
    if (n <= 0) {
      wx_say(n < 0 ? "Couldn't reach the place search" : "No place found with that name");
      return;
    }
    for (i = 0; i < n; i++) {
      char *p = ui_puts(label[i], found[i].name);
      if (found[i].region[0]) ui_puts(ui_puts(p, ", "), found[i].region);
      items[i] = label[i];
    }
    if (n > 1) {
      ui_begin();
      at = ui_menu("Which one?", items, n);
      if (at < 0) return;
    }
  }
  wx.place = found[at];
  wx.have_place = 1;
  wx.days = 0;
  if (!wx_save_place()) {
    wx_say("Couldn't save the place on the card");
    return;
  }
  wx_refresh(redraw);
}

/* ---- drawing ---- */

/* The first forecast day that has not passed, or 0 when the clock is unset. */
static int wx_first_day(void) {
  dsn_clock_t c;
  int i = 0, today;
  if (!ui_now(&c)) return 0;
  today = ui_day_number(c.year, c.month, c.day);
  while (i < wx.days && wx.day[i].number < today) i++;
  return i;
}

static const char *wx_day_name(const wx_day *d) {
  dsn_clock_t c;
  if (ui_now(&c) && ui_day_number(c.year, c.month, c.day) == d->number) return "Today";
  return UI_DAY3[d->weekday];
}

/* When it was fetched: the time if that was today, else the date. */
static void wx_put_age(char *p) {
  dsn_clock_t c;
  if (ui_now(&c) && c.year == wx.at.year && c.month == wx.at.month && c.day == wx.at.day) {
    p = ui_put_time(p, wx.at.hour, wx.at.minute, 0);
    ui_puts(p, wx.at.hour < 12 ? " AM" : " PM");
  } else {
    ui_put_date(p, wx.at.month, wx.at.day);
  }
}

/* What went wrong if something did, else how old the forecast is. */
static void wx_status(char *p) {
  if (wx.note[0]) {
    ui_puts(p, wx.note);
    return;
  }
  if (!wx.at.month) {
    ui_puts(p, "Saved forecast");
    return;
  }
  wx_put_age(ui_puts(p, "Updated "));
}

static void wx_draw_icon(int x, int y, int px, const unsigned char *set, int which) {
  cv_mask(x, y, px, px, set + which * ((px + 7) / 8) * px, 1);
  cv_report("icon", "weather", x + px / 12, y + px / 12, px - px / 6, px - px / 6);
}

/* One row a day: its name, icon, and low to high on a scale the rows share. */
static void wx_draw_days(int x, int y, int w, int row, int most) {
  int first = wx_first_day(), n = wx.days - first, i, min = 999, max = -999;
  int bar = x + 206, room = w - 206 - 62;
  if (n > most) n = most;
  for (i = first; i < first + n; i++) {
    if (wx.day[i].lo < min) min = wx.day[i].lo;
    if (wx.day[i].hi > max) max = wx.day[i].hi;
  }
  if (max <= min) max = min + 1;
  for (i = 0; i < n; i++) {
    const wx_day *d = &wx.day[first + i];
    int mid = y + i * row + row / 2, base = mid + BODY->cap / 2;
    int a = (d->lo - min) * room / (max - min), b = (d->hi - min) * room / (max - min);
    char t[16];
    if (i) cv_fill(x, y + i * row, w, 1, CV_BLACK);
    if (b - a < 10) a = a > room - 10 ? room - 10 : a, b = a + 10;
    cv_text(i ? BODY : BOLD, x, base, CV_LEFT, 1, wx_day_name(d));
    wx_draw_icon(x + 82, mid - ICON_SMALL_PX / 2, ICON_SMALL_PX, icons_small, wx_icon(d->code, 0));
    wx_put_degrees(t, d->lo);
    cv_text(BODY, x + 192, base, CV_RIGHT, 1, t);
    cv_ring(bar, mid - 5, room, 10, 5, 1, CV_BLACK);
    cv_round(bar + a, mid - 5, b - a, 10, 5, CV_BLACK);
    wx_put_degrees(t, d->hi);
    cv_text(BOLD, x + w, base, CV_RIGHT, 1, t);
  }
}
