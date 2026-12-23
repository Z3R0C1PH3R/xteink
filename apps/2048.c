/* 2048: slide tiles with the four direction keys. Confirm starts a new game. */
#include "ui.h"

#define N 4
enum { UP, DOWN, LEFT, RIGHT };

static int W, H, HINT;
static unsigned char cell[N][N];
static int score, best, won, over, moved_any;
static unsigned rng;

static unsigned rnd(void) {
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  return rng;
}

static int tile_value(unsigned char e) {
  int v = 1, i;
  if (!e) return 0;
  for (i = 0; i < e; i++) v *= 2;
  return v;
}

static void load_best(void) {
  char path[80], buf[12];
  int n;
  best = 0;
  if (dsn_config_path("best", path, sizeof path) < 0) return;
  n = dsn_fs_read(path, ui_len(path), buf, sizeof buf - 1);
  if (n > 0) {
    buf[n] = 0;
    ui_parse_int(buf, &best);
  }
}

static void save_best(void) {
  char path[80], buf[12], *p = buf;
  if (score > best) best = score;
  if (dsn_config_path("best", path, sizeof path) < 0) return;
  p = ui_putn(p, best);
  *p = 0;
  dsn_fs_write(path, ui_len(path), buf, ui_len(buf));
}

static int empty_count(void) {
  int r, c, n = 0;
  for (r = 0; r < N; r++)
    for (c = 0; c < N; c++)
      if (!cell[r][c]) n++;
  return n;
}

static void spawn(void) {
  int n = empty_count(), pick, r, c;
  if (!n) return;
  pick = (int)(rnd() % (unsigned)n);
  for (r = 0; r < N; r++)
    for (c = 0; c < N; c++)
      if (!cell[r][c]) {
        if (pick == 0) {
          cell[r][c] = (rnd() % 10) == 0 ? 2 : 1;
          return;
        }
        pick--;
      }
}

static int can_move(void) {
  int r, c;
  if (empty_count()) return 1;
  for (r = 0; r < N; r++)
    for (c = 0; c < N; c++) {
      if (c + 1 < N && cell[r][c] == cell[r][c + 1]) return 1;
      if (r + 1 < N && cell[r][c] == cell[r + 1][c]) return 1;
    }
  return 0;
}

static int slide_line(unsigned char *v) {
  unsigned char tmp[N];
  int i, n = 0, changed = 0;
  for (i = 0; i < N; i++) tmp[i] = 0;
  for (i = 0; i < N; i++)
    if (v[i]) tmp[n++] = v[i];
  for (i = 0; i < n - 1; i++) {
    if (tmp[i] && tmp[i] == tmp[i + 1]) {
      tmp[i]++;
      score += tile_value(tmp[i]);
      if (tmp[i] >= 11) won = 1;
      tmp[i + 1] = 0;
      i++;
    }
  }
  n = 0;
  {
    unsigned char out[N];
    for (i = 0; i < N; i++) out[i] = 0;
    for (i = 0; i < N; i++)
      if (tmp[i]) out[n++] = tmp[i];
    for (i = 0; i < N; i++) {
      if (v[i] != out[i]) changed = 1;
      v[i] = out[i];
    }
  }
  return changed;
}

static int slide(int dir) {
  int i, j, changed = 0;
  unsigned char line[N];
  for (i = 0; i < N; i++) {
    for (j = 0; j < N; j++) {
      if (dir == LEFT) line[j] = cell[i][j];
      else if (dir == RIGHT) line[j] = cell[i][N - 1 - j];
      else if (dir == UP) line[j] = cell[j][i];
      else line[j] = cell[N - 1 - j][i];
    }
    if (slide_line(line)) changed = 1;
    for (j = 0; j < N; j++) {
      if (dir == LEFT) cell[i][j] = line[j];
      else if (dir == RIGHT) cell[i][N - 1 - j] = line[j];
      else if (dir == UP) cell[j][i] = line[j];
      else cell[N - 1 - j][i] = line[j];
    }
  }
  return changed;
}

static void new_game(void) {
  int r, c;
  for (r = 0; r < N; r++)
    for (c = 0; c < N; c++) cell[r][c] = 0;
  score = 0;
  won = 0;
  over = 0;
  moved_any = 0;
  rng = dsn_random() | 1u;
  spawn();
  spawn();
}

static void draw(void) {
  char detail[32], foot[48], num[8];
  char *p;
  int bh = ui_bar_height();
  int top = 8 + bh + 16;
  int body = dsn_line_height(DSN_FONT_BODY);
  int small = dsn_line_height(DSN_FONT_SMALL);
  int board, cell_s, gap = 8, x0, y0, r, c;

  dsn_clear();
  p = detail;
  p = ui_puts(p, "Score ");
  p = ui_putn(p, score);
  *p = 0;
  ui_bar(W, "2048", detail);

  board = W - 2 * UI_GUTTER;
  if (board > H - top - HINT - small - body - 36) board = H - top - HINT - small - body - 36;
  cell_s = (board - (N + 1) * gap) / N;
  board = N * cell_s + (N + 1) * gap;
  x0 = (W - board) / 2;
  y0 = top;

  dsn_fill_round(x0, y0, board, board, DSN_LIGHT_GRAY, 10, DSN_CORNERS_ALL);
  for (r = 0; r < N; r++) {
    for (c = 0; c < N; c++) {
      int x = x0 + gap + c * (cell_s + gap);
      int y = y0 + gap + r * (cell_s + gap);
      unsigned char e = cell[r][c];
      int val = tile_value(e);
      p = num;
      if (val) p = ui_putn(p, val);
      *p = 0;
      if (!e) {
        dsn_fill_round(x, y, cell_s, cell_s, DSN_WHITE, 8, DSN_CORNERS_ALL);
      } else if (e < 3) {
        dsn_fill_round(x, y, cell_s, cell_s, DSN_WHITE, 8, DSN_CORNERS_ALL);
        dsn_stroke(x, y, cell_s, cell_s, DSN_BLACK, 2, 8, DSN_CORNERS_ALL);
        ui_text(x, y + (cell_s - body) / 2, cell_s, DSN_FONT_BODY, DSN_ALIGN_CENTER, DSN_TEXT_BOLD, num);
      } else if (e < 7) {
        dsn_fill_round(x, y, cell_s, cell_s, DSN_DARK_GRAY, 8, DSN_CORNERS_ALL);
        ui_text(x, y + (cell_s - body) / 2, cell_s, DSN_FONT_BODY, DSN_ALIGN_CENTER, DSN_TEXT_BOLD, num);
      } else {
        dsn_fill_round(x, y, cell_s, cell_s, DSN_BLACK, 8, DSN_CORNERS_ALL);
        ui_text(x, y + (cell_s - body) / 2, cell_s, DSN_FONT_BODY, DSN_ALIGN_CENTER, DSN_TEXT_INVERTED | DSN_TEXT_BOLD, num);
      }
    }
  }

  p = foot;
  p = ui_puts(p, "Best ");
  p = ui_putn(p, best);
  if (over) p = ui_puts(p, "   Game over");
  else if (won) p = ui_puts(p, "   2048");
  *p = 0;
  ui_text(UI_GUTTER, y0 + board + 12, W - 2 * UI_GUTTER, DSN_FONT_BODY, DSN_ALIGN_LEFT, 0, foot);
  ui_hint_line(W, H, HINT, over ? "Confirm starts a new game. Back leaves."
                                : "Arrow keys slide. Confirm new game. Back leaves.");
  dsn_button_hints("Back\nNew\nUp\nDown", 16);
  dsn_refresh();
}

static int dir_from_event(int e) {
  int t = DSN_EV_TYPE(e);
  int side = e & DSN_EV_SIDEWAYS;
  if (t == DSN_EV_PREV) return side ? LEFT : UP;
  if (t == DSN_EV_NEXT) return side ? RIGHT : DOWN;
  if (t == DSN_EV_SWIPE_UP) return UP;
  if (t == DSN_EV_SWIPE_DOWN) return DOWN;
  if (t == DSN_EV_SWIPE_LEFT) return LEFT;
  if (t == DSN_EV_SWIPE_RIGHT) return RIGHT;
  return -1;
}

int main(void) {
  W = dsn_screen_width();
  H = dsn_screen_height();
  HINT = ui_hint_height();
  load_best();
  new_game();
  draw();
  for (;;) {
    int e = dsn_wait_event(), t = DSN_EV_TYPE(e), dir;
    if (t == DSN_EV_BACK) {
      save_best();
      return 0;
    }
    if (t == DSN_EV_CONFIRM) {
      save_best();
      new_game();
      draw();
      continue;
    }
    dir = dir_from_event(e);
    if (dir < 0 || over) continue;
    if (slide(dir)) {
      moved_any = 1;
      spawn();
      if (!can_move()) over = 1;
      save_best();
      draw();
    }
  }
}
