/* A 1-bit canvas the app draws itself and hands to the host as one bitmap.

   Why not the host's own drawing calls: on the device its title font is the
   size of its body font, grey strokes come out black, and it has no landscape.
   Here every pixel is ours, so a desktop snapshot is what the panel shows, and
   turning the screen is one argument to dsn_bitmap. */
#pragma once
#include "dessen.h"

typedef struct {
  unsigned short cp;
  short x, y; /* from the pen on the baseline to the bitmap's top-left */
  unsigned short w, h, adv;
  unsigned off;
} cv_glyph;
typedef struct {
  unsigned short pair; /* left << 8 | right */
  signed char dx;
} cv_kern;
typedef struct {
  short count, cap, descent; /* cap: height of a digit above the baseline */
  const cv_glyph *glyphs;
  const unsigned char *bits;
  short kern_count;
  const cv_kern *kern;
} cv_font;

enum { CV_LEFT, CV_CENTER, CV_RIGHT };
enum { CV_WHITE, CV_LIGHT, CV_MID, CV_DARK, CV_BLACK };
/* How the picture is turned on the panel. KEYS_RIGHT: the reader turns the
   device a quarter anticlockwise, which puts the front keys on the right. */
enum { CV_UPRIGHT = 0, CV_KEYS_RIGHT = 1, CV_KEYS_LEFT = 3 };

#define CV_BYTES (56 * 1024) /* 480 x 800 needs 48,000 */
static unsigned cv_words[CV_BYTES / 4];
#define cv_fb ((unsigned char *)cv_words)
static int cv_w, cv_h, cv_stride, cv_turn;

static void cv_begin(int turn) {
  int w = dsn_screen_width(), h = dsn_screen_height(), i, n;
  cv_turn = turn;
  cv_w = turn ? h : w;
  cv_h = turn ? w : h;
  cv_stride = (cv_w + 7) / 8;
  if (cv_stride * cv_h > CV_BYTES) cv_h = CV_BYTES / cv_stride;
  n = (cv_stride * cv_h + 3) / 4;
  for (i = 0; i < n; i++) cv_words[i] = 0;
}

static void cv_present(void) {
  dsn_clear();
  dsn_bitmap(0, 0, cv_turn ? cv_h : cv_w, cv_turn ? cv_w : cv_h, cv_fb, cv_stride * cv_h, cv_w, cv_h, DSN_BITMAP_BW,
             DSN_BITMAP_CENTER, DSN_BLACK, cv_turn);
}

/* ---- shapes ---- */

static unsigned char cv_pattern(int tone, int y) {
  static const unsigned char t[3][4] = {
      {0x88, 0x00, 0x22, 0x00}, {0xaa, 0x00, 0xaa, 0x00}, {0xaa, 0x55, 0xaa, 0x55}};
  if (tone == CV_WHITE) return 0;
  if (tone == CV_BLACK) return 0xff;
  return t[tone - CV_LIGHT][y & 3];
}

/* The pixels x0 <= x < x1 of one row, replaced by the tone. */
static void cv_span(int x0, int x1, int y, int tone) {
  unsigned char *p, m0, m1, v;
  int b0, b1;
  if (y < 0 || y >= cv_h) return;
  if (x0 < 0) x0 = 0;
  if (x1 > cv_w) x1 = cv_w;
  if (x0 >= x1) return;
  v = cv_pattern(tone, y);
  b0 = x0 >> 3;
  b1 = (x1 - 1) >> 3;
  m0 = (unsigned char)(0xff >> (x0 & 7));
  m1 = (unsigned char)(0xff << (7 - ((x1 - 1) & 7)));
  p = cv_fb + y * cv_stride;
  if (b0 == b1) {
    m0 &= m1;
    p[b0] = (unsigned char)((p[b0] & ~m0) | (v & m0));
    return;
  }
  p[b0] = (unsigned char)((p[b0] & ~m0) | (v & m0));
  while (++b0 < b1) p[b0] = v;
  p[b1] = (unsigned char)((p[b1] & ~m1) | (v & m1));
}

static void cv_fill(int x, int y, int w, int h, int tone) {
  int i;
  for (i = 0; i < h; i++) cv_span(x, x + w, y + i, tone);
}

/* How far a corner of radius r cuts into row i of a shape h tall. */
static int cv_inset(int i, int h, int r) {
  int dy, k, dx;
  if (i >= h - r) i = h - 1 - i;
  if (i >= r) return 0;
  dy = 2 * (r - i) - 1;
  for (k = 0; k < r; k++) {
    dx = 2 * (r - k) - 1;
    if (dx * dx + dy * dy <= 4 * r * r) break;
  }
  return k;
}

static void cv_round(int x, int y, int w, int h, int r, int tone) {
  int i;
  if (r > w / 2) r = w / 2;
  if (r > h / 2) r = h / 2;
  for (i = 0; i < h; i++) {
    int k = cv_inset(i, h, r);
    cv_span(x + k, x + w - k, y + i, tone);
  }
}

/* An outline t pixels thick, inside the rectangle. */
static void cv_ring(int x, int y, int w, int h, int r, int t, int tone) {
  int i, ri = r > t ? r - t : 0;
  for (i = 0; i < h; i++) {
    int k = cv_inset(i, h, r);
    if (i < t || i >= h - t) {
      cv_span(x + k, x + w - k, y + i, tone);
    } else {
      int q = t + cv_inset(i - t, h - 2 * t, ri);
      cv_span(x + k, x + q, y + i, tone);
      cv_span(x + w - q, x + w - k, y + i, tone);
    }
  }
}

/* A solid triangle filling a w x h box, pointing left (-1) or right (1). */
static void cv_arrow(int x, int y, int w, int h, int dir, int tone) {
  int i;
  for (i = 0; i < h; i++) {
    int d = 2 * i + 1 - h, n;
    if (d < 0) d = -d;
    n = w * (h - d) / h;
    if (n < 1) n = 1;
    if (dir > 0) cv_span(x, x + n, y + i, tone);
    else cv_span(x + w - n, x + w, y + i, tone);
  }
}

/* A mask of rows of bytes, set bits drawn in black or white. */
static void cv_mask(int x, int y, int w, int h, const unsigned char *bits, int ink) {
  int row, b, bytes = (w + 7) / 8;
  for (row = 0; row < h; row++, bits += bytes) {
    int py = y + row;
    unsigned char *p;
    if (py < 0 || py >= cv_h) continue;
    p = cv_fb + py * cv_stride;
    for (b = 0; b < bytes; b++) {
      unsigned v = bits[b];
      int px = x + b * 8, at = px >> 3, s = px & 7;
      if (!v) continue;
      v <<= 8 - s;
      if (at >= 0 && at < cv_stride) p[at] = (unsigned char)(ink ? p[at] | (v >> 8) : p[at] & ~(v >> 8));
      if (at + 1 >= 0 && at + 1 < cv_stride)
        p[at + 1] = (unsigned char)(ink ? p[at + 1] | (v & 0xff) : p[at + 1] & ~(v & 0xff));
    }
  }
}

/* ---- text ---- */

static unsigned cv_next(const char **s) {
  const unsigned char *p = (const unsigned char *)*s;
  unsigned c = *p++;
  int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
  if (more) c &= 0x3f >> more;
  while (more-- && (*p & 0xc0) == 0x80) c = c << 6 | (*p++ & 0x3f);
  *s = (const char *)p;
  return c;
}

static const cv_glyph *cv_find(const cv_font *f, unsigned cp) {
  int lo = 0, hi = f->count - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    unsigned at = f->glyphs[mid].cp;
    if (at == cp) return &f->glyphs[mid];
    if (at < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return cp == '?' ? 0 : cv_find(f, '?');
}

static int cv_kerning(const cv_font *f, unsigned a, unsigned b) {
  int lo = 0, hi = f->kern_count - 1;
  unsigned pair = a << 8 | b;
  if (a > 127 || b > 127) return 0;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (f->kern[mid].pair == pair) return f->kern[mid].dx;
    if (f->kern[mid].pair < pair) lo = mid + 1;
    else hi = mid - 1;
  }
  return 0;
}

/* Walks the string; draws it when `draw`. Returns the pen's advance. */
static int cv_run(const cv_font *f, int x, int base, const char *s, int ink, int draw) {
  int pen = x;
  unsigned prev = 0;
  while (*s) {
    unsigned cp = cv_next(&s);
    const cv_glyph *g = cv_find(f, cp);
    if (!g) continue;
    pen += cv_kerning(f, prev, cp);
    if (draw && g->w) cv_mask(pen + g->x, base + g->y, g->w, g->h, f->bits + g->off, ink);
    pen += g->adv;
    prev = cp;
  }
  return pen - x;
}

static int cv_width(const cv_font *f, const char *s) { return cv_run(f, 0, 0, s, 0, 0); }

/* The desktop runner records these reports, so tests can read the screen and
   check that no text leaves it or overlaps. A device ignores the call. */
static void cv_report(const char *kind, const char *label, int x, int y, int w, int h) {
  char r[320], *p = r;
  int v[4], i, n = 0;
  v[0] = x, v[1] = y, v[2] = w, v[3] = h;
  while (*kind) *p++ = *kind++;
  *p++ = '\n';
  while (*label && n++ < 180) *p++ = *label++;
  for (i = 0; i < 4; i++) {
    unsigned a = (unsigned)(v[i] < 0 ? -v[i] : v[i]), d = 1000;
    *p++ = '\n';
    *p++ = "xywh"[i];
    *p++ = '=';
    if (v[i] < 0) *p++ = '-';
    for (; d; d /= 10) *p++ = (char)('0' + a / d % 10);
  }
  *p++ = '\n';
  dsn_describe(0, 0, 1, 1, r, (int)(p - r));
}

/* Text standing on the baseline `base`. x is its left edge, centre or right
   edge, by `align`. Returns its width. */
static int cv_text(const cv_font *f, int x, int base, int align, int ink, const char *s) {
  int w = cv_width(f, s);
  if (align == CV_CENTER) x -= w / 2;
  else if (align == CV_RIGHT) x -= w;
  cv_run(f, x, base, s, ink, 1);
  if (*s) cv_report("text", s, x, base - f->cap, w, f->cap);
  return w;
}

/* The same, cut with an ellipsis when it is wider than `max`. */
static int cv_text_fit(const cv_font *f, int x, int base, int max, int align, int ink, const char *s) {
  char buf[160];
  const char *p = s;
  int n = 0, room;
  if (cv_width(f, s) <= max) return cv_text(f, x, base, align, ink, s);
  room = max - cv_width(f, "\xe2\x80\xa6");
  while (*p) {
    const char *from = p;
    int i = n;
    cv_next(&p);
    if (n + (p - from) + 4 > (int)sizeof buf) break;
    while (from < p) buf[i++] = *from++;
    buf[i] = 0;
    if (cv_width(f, buf) > room) break;
    n = i;
  }
  while (n && buf[n - 1] == ' ') n--;
  buf[n] = (char)0xe2, buf[n + 1] = (char)0x80, buf[n + 2] = (char)0xa6, buf[n + 3] = 0;
  return cv_text(f, x, base, align, ink, buf);
}
