/* Open-Meteo fetch, parse and cache, shared by Weather and Glance. */
#pragma once
#include "ui.h"

#define WX_PLACE_MAX 40
#define WX_DAYS 5
#define WX_JSON_MAX 3072

typedef struct {
  char place[WX_PLACE_MAX];
  char lat[16];
  char lon[16];
  int have_place;
  int have_forecast;
  int temp_t;
  int code;
  int wind_t;
  int humidity;
  int day_code[WX_DAYS];
  int day_max_t[WX_DAYS];
  int day_min_t[WX_DAYS];
  char day_label[WX_DAYS][8];
  char status[64];
} wx_state;

static const char *wx_code_label(int code) {
  if (code == 0) return "Clear";
  if (code <= 3) return "Cloudy";
  if (code <= 48) return "Fog";
  if (code <= 57) return "Drizzle";
  if (code <= 67) return "Rain";
  if (code <= 77) return "Snow";
  if (code <= 82) return "Showers";
  if (code <= 86) return "Snow showers";
  if (code >= 95) return "Thunder";
  return "Unknown";
}

static void wx_format_temp(char *buf, int tenths) {
  char *p = buf;
  int whole = tenths / 10;
  int frac = tenths % 10;
  if (tenths < 0) {
    whole = -((-tenths) / 10);
    frac = (-tenths) % 10;
  }
  p = ui_putn(p, whole);
  if (frac) {
    *p++ = '.';
    *p++ = (char)('0' + frac);
  }
  *p++ = 'C';
  *p = 0;
}

static int wx_url_encode(char *out, int cap, const char *s) {
  static const char hex[] = "0123456789ABCDEF";
  int n = 0;
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    int unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
                     c == '-' || c == '_' || c == '.' || c == '~';
    if (unreserved) {
      if (n + 1 >= cap) return DSN_ERR_TOO_BIG;
      out[n++] = (char)c;
    } else {
      if (n + 3 >= cap) return DSN_ERR_TOO_BIG;
      out[n++] = '%';
      out[n++] = hex[c >> 4];
      out[n++] = hex[c & 15];
    }
  }
  out[n] = 0;
  return n;
}

static int wx_load_place(wx_state *wx) {
  char path[80], buf[96];
  int n;
  wx->have_place = 0;
  wx->place[0] = 0;
  wx->lat[0] = 0;
  wx->lon[0] = 0;
  if (dsn_config_path("place", path, sizeof path) < 0) return 0;
  n = dsn_fs_read(path, ui_len(path), buf, sizeof buf - 1);
  if (n <= 0) return 0;
  buf[n] = 0;
  {
    char *line = buf, *p = buf;
    int field = 0;
    while (*p) {
      if (*p == '\n' || *p == '\r') {
        *p = 0;
        if (field == 0) ui_copy(wx->place, sizeof wx->place, line);
        else if (field == 1) ui_copy(wx->lat, sizeof wx->lat, line);
        else if (field == 2) ui_copy(wx->lon, sizeof wx->lon, line);
        field++;
        line = p + 1;
      }
      p++;
    }
    if (field == 0 && line[0]) ui_copy(wx->place, sizeof wx->place, line);
    else if (field == 1 && line[0]) ui_copy(wx->lat, sizeof wx->lat, line);
    else if (field == 2 && line[0]) ui_copy(wx->lon, sizeof wx->lon, line);
  }
  wx->have_place = wx->place[0] && wx->lat[0] && wx->lon[0];
  return wx->have_place;
}

static int wx_save_place(const wx_state *wx) {
  char path[80], buf[96], *p = buf;
  if (dsn_config_path("place", path, sizeof path) < 0) return 0;
  p = ui_puts(p, wx->place);
  *p++ = '\n';
  p = ui_puts(p, wx->lat);
  *p++ = '\n';
  p = ui_puts(p, wx->lon);
  *p++ = '\n';
  *p = 0;
  return dsn_fs_write(path, ui_len(path), buf, ui_len(buf)) >= 0;
}

static int wx_http_get(const char *url, char *buf, int cap) {
  int status = 0;
  int n = dsn_request_get(buf, cap, url);
  if (n < 0) return n;
  n = dsn_request_send(buf, cap, n, 0, 0, &status);
  if (n < 0) return n;
  if (status != 200) return DSN_ERR_IO;
  if (n >= cap) n = cap - 1;
  buf[n] = 0;
  return n;
}

static int wx_parse_forecast(wx_state *wx, const char *json) {
  const char *cur = ui_find(json, "\"current\":");
  const char *daily = ui_find(json, "\"daily\":");
  const char *p;
  int i;
  if (!cur) return 0;
  p = ui_find(cur, "\"temperature_2m\":");
  if (!ui_parse_tenths(p, &wx->temp_t)) return 0;
  p = ui_find(cur, "\"weather_code\":");
  if (!ui_parse_int(p, &wx->code)) wx->code = 0;
  p = ui_find(cur, "\"wind_speed_10m\":");
  if (!ui_parse_tenths(p, &wx->wind_t)) wx->wind_t = 0;
  p = ui_find(cur, "\"relative_humidity_2m\":");
  if (!ui_parse_int(p, &wx->humidity)) wx->humidity = 0;
  if (daily) {
    const char *codes = ui_find(daily, "\"weather_code\":");
    const char *maxs = ui_find(daily, "\"temperature_2m_max\":");
    const char *mins = ui_find(daily, "\"temperature_2m_min\":");
    const char *times = ui_find(daily, "\"time\":");
    for (i = 0; i < WX_DAYS; i++) {
      wx->day_code[i] = 0;
      wx->day_max_t[i] = 0;
      wx->day_min_t[i] = 0;
      wx->day_label[i][0] = 0;
      if (codes) {
        while (*codes && *codes != '-' && (*codes < '0' || *codes > '9')) codes++;
        ui_parse_int(codes, &wx->day_code[i]);
        while (*codes && *codes != ',' && *codes != ']') codes++;
        if (*codes == ',') codes++;
      }
      if (maxs) {
        while (*maxs && *maxs != '-' && (*maxs < '0' || *maxs > '9')) maxs++;
        ui_parse_tenths(maxs, &wx->day_max_t[i]);
        while (*maxs && *maxs != ',' && *maxs != ']') maxs++;
        if (*maxs == ',') maxs++;
      }
      if (mins) {
        while (*mins && *mins != '-' && (*mins < '0' || *mins > '9')) mins++;
        ui_parse_tenths(mins, &wx->day_min_t[i]);
        while (*mins && *mins != ',' && *mins != ']') mins++;
        if (*mins == ',') mins++;
      }
      if (times) {
        while (*times && *times != '"') times++;
        if (*times == '"') times++;
        /* YYYY-MM-DD -> DD Mon */
        if (times[0] && times[4] == '-') {
          int m = (times[5] - '0') * 10 + (times[6] - '0');
          int d = (times[8] - '0') * 10 + (times[9] - '0');
          char *lp = wx->day_label[i];
          lp = ui_putn(lp, d);
          *lp++ = ' ';
          lp = ui_puts(lp, ui_month_short(m));
          *lp = 0;
        }
        while (*times && *times != ',' && *times != ']') times++;
        if (*times == ',') times++;
      }
    }
  }
  wx->have_forecast = 1;
  return 1;
}

static int wx_save_cache(const char *json, int n) {
  char path[80];
  if (dsn_cache_path("forecast.json", path, sizeof path) < 0) return 0;
  return dsn_fs_write(path, ui_len(path), json, n) >= 0;
}

static int wx_load_cache(wx_state *wx) {
  char path[80], json[WX_JSON_MAX];
  int n;
  if (dsn_cache_path("forecast.json", path, sizeof path) < 0) return 0;
  n = dsn_fs_read(path, ui_len(path), json, sizeof json - 1);
  if (n <= 0) return 0;
  json[n] = 0;
  return wx_parse_forecast(wx, json);
}

static int wx_geocode(wx_state *wx, const char *city) {
  char url[192], enc[96], json[WX_JSON_MAX];
  char *p = url;
  int n;
  if (wx_url_encode(enc, sizeof enc, city) < 0) return 0;
  p = ui_puts(p, "https://geocoding-api.open-meteo.com/v1/search?name=");
  p = ui_puts(p, enc);
  p = ui_puts(p, "&count=1");
  *p = 0;
  n = wx_http_get(url, json, sizeof json);
  if (n < 0) return 0;
  {
    const char *name = ui_find(json, "\"name\":");
    const char *lat = ui_find(json, "\"latitude\":");
    const char *lon = ui_find(json, "\"longitude\":");
    int i = 0;
    if (!name || !lat || !lon) return 0;
    while (*name == ' ' || *name == '"') name++;
    while (name[i] && name[i] != '"' && i + 1 < WX_PLACE_MAX) {
      wx->place[i] = name[i];
      i++;
    }
    wx->place[i] = 0;
    while (*lat == ' ' || *lat == '"') lat++;
    i = 0;
    while (lat[i] && lat[i] != ',' && lat[i] != '}' && i + 1 < (int)sizeof wx->lat) {
      wx->lat[i] = lat[i];
      i++;
    }
    wx->lat[i] = 0;
    while (*lon == ' ' || *lon == '"') lon++;
    i = 0;
    while (lon[i] && lon[i] != ',' && lon[i] != '}' && i + 1 < (int)sizeof wx->lon) {
      wx->lon[i] = lon[i];
      i++;
    }
    wx->lon[i] = 0;
  }
  wx->have_place = wx->place[0] && wx->lat[0] && wx->lon[0];
  if (wx->have_place) wx_save_place(wx);
  return wx->have_place;
}

static int wx_refresh(wx_state *wx) {
  char url[320], json[WX_JSON_MAX];
  char *p = url;
  int n;
  ui_copy(wx->status, sizeof wx->status, "Connecting...");
  if (dsn_wifi_connect() < 0) {
    ui_copy(wx->status, sizeof wx->status, "Wi-Fi unavailable");
    return 0;
  }
  if (!wx->have_place) {
    ui_copy(wx->status, sizeof wx->status, "Set a city first");
    return 0;
  }
  p = ui_puts(p, "https://api.open-meteo.com/v1/forecast?latitude=");
  p = ui_puts(p, wx->lat);
  p = ui_puts(p, "&longitude=");
  p = ui_puts(p, wx->lon);
  p = ui_puts(p, "&current=temperature_2m,weather_code,wind_speed_10m,relative_humidity_2m");
  p = ui_puts(p, "&daily=weather_code,temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=5");
  *p = 0;
  ui_copy(wx->status, sizeof wx->status, "Fetching forecast...");
  n = wx_http_get(url, json, sizeof json);
  if (n < 0) {
    ui_copy(wx->status, sizeof wx->status, "Forecast request failed");
    return wx_load_cache(wx);
  }
  if (!wx_parse_forecast(wx, json)) {
    ui_copy(wx->status, sizeof wx->status, "Could not read forecast");
    return 0;
  }
  wx_save_cache(json, n);
  ui_copy(wx->status, sizeof wx->status, "Updated");
  return 1;
}

static void wx_trim(char *s) {
  int n = ui_len(s), i = 0, j;
  while (s[i] == ' ' || s[i] == '\t') i++;
  if (i) {
    for (j = 0; s[i + j]; j++) s[j] = s[i + j];
    s[j] = 0;
    n = j;
  }
  while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\n' || s[n - 1] == '\r'))
    s[--n] = 0;
}

/* Accept "17.38, 78.48" as a location, skipping the city lookup. */
static int wx_parse_coords(wx_state *wx, const char *s) {
  const char *comma = 0, *p = s;
  int i = 0;
  while (*p) {
    if (*p == ',') {
      comma = p;
      break;
    }
    p++;
  }
  if (!comma) return 0;
  p = s;
  while (*p == ' ') p++;
  if (*p == '-' || *p == '+') wx->lat[i++] = *p++;
  if (*p < '0' || *p > '9') return 0;
  while ((*p >= '0' && *p <= '9') || *p == '.') {
    if (i + 1 >= (int)sizeof wx->lat) return 0;
    wx->lat[i++] = *p++;
  }
  wx->lat[i] = 0;
  p = comma + 1;
  while (*p == ' ') p++;
  i = 0;
  if (*p == '-' || *p == '+') wx->lon[i++] = *p++;
  if (*p < '0' || *p > '9') return 0;
  while ((*p >= '0' && *p <= '9') || *p == '.') {
    if (i + 1 >= (int)sizeof wx->lon) return 0;
    wx->lon[i++] = *p++;
  }
  wx->lon[i] = 0;
  ui_copy(wx->place, sizeof wx->place, s);
  wx->have_place = 1;
  wx_save_place(wx);
  return 1;
}

static int wx_ask_location(wx_state *wx) {
  char loc[WX_PLACE_MAX];
  const char *prompt = "City or lat,lon";
  int n = dsn_text_input(prompt, ui_len(prompt), loc, sizeof loc);
  if (n <= 0) {
    ui_copy(wx->status, sizeof wx->status, "Location unchanged");
    return 0;
  }
  loc[n] = 0;
  wx_trim(loc);
  if (!loc[0]) {
    ui_copy(wx->status, sizeof wx->status, "Enter a city or lat,lon");
    return 0;
  }
  if (wx_parse_coords(wx, loc)) return wx_refresh(wx);
  ui_copy(wx->status, sizeof wx->status, "Looking up location...");
  if (dsn_wifi_connect() < 0) {
    ui_copy(wx->status, sizeof wx->status, "Wi-Fi unavailable");
    return 0;
  }
  if (!wx_geocode(wx, loc)) {
    ui_copy(wx->status, sizeof wx->status, "Location not found");
    return 0;
  }
  return wx_refresh(wx);
}

static void wx_boot(wx_state *wx) {
  wx->have_forecast = 0;
  wx->status[0] = 0;
  wx_load_place(wx);
  if (wx->have_place) wx_load_cache(wx);
}
