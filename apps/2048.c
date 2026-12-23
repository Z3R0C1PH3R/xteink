/* 2048. The game is saved after every move, so leaving never loses it. */
#include "ui.h"
#include "assets/font_tile_s.h"
#include "assets/font_tile_m.h"
#include "assets/font_tile_l.h"

#define N 4

static unsigned char cell[N][N]; /* 0 empty, else the power of two */
static int score, best, reached; /* reached: 2048 was made in this game */

static int space(void) {
  int i, n = 0;
  for (i = 0; i < N * N; i++) n += !cell[i / N][i % N];
  return n;
}

static void spawn(void) {
  int n = space(), i, at;
  if (!n) return;
  at = (int)(dsn_random() % (unsigned)n);
  for (i = 0; i < N * N; i++)
    if (!cell[i / N][i % N] && at-- == 0) {
      cell[i / N][i % N] = dsn_random() % 10 ? 1 : 2;
      return;
    }
}

static int stuck(void) {
  int r, c;
  if (space()) return 0;
  for (r = 0; r < N; r++)
    for (c = 0; c < N; c++)
      if ((c + 1 < N && cell[r][c] == cell[r][c + 1]) || (r + 1 < N && cell[r][c] == cell[r + 1][c])) return 0;
  return 1;
}

/* The i-th cell of line k, counted from the wall the tiles slide to. */
static unsigned char *at(int dir, int k, int i) {
  switch (dir) {
    case UI_LEFT: return &cell[k][i];
    case UI_RIGHT: return &cell[k][N - 1 - i];
    case UI_UP: return &cell[i][k];
    default: return &cell[N - 1 - i][k];
  }
}

/* Whether anything moved. A tile made by a merge does not merge again. */
static int slide(int dir) {
  int k, i, moved = 0;
  for (k = 0; k < N; k++) {
    unsigned char out[N] = {0, 0, 0, 0};
    int n = 0, open = 0;
    for (i = 0; i < N; i++) {
      unsigned char v = *at(dir, k, i);
      if (!v) continue;
      if (open && out[n - 1] == v) {
        out[n - 1]++;
        score += 1 << out[n - 1];
        if (out[n - 1] == 11) reached = 1;
        open = 0;
      } else {
        out[n++] = v;
        open = 1;
      }
    }
    for (i = 0; i < N; i++) {
      if (*at(dir, k, i) != out[i]) moved = 1;
      *at(dir, k, i) = out[i];
    }
  }
  if (score > best) best = score;
  return moved;
}

static void new_game(void) {
  int i;
  for (i = 0; i < N * N; i++) cell[i / N][i % N] = 0;
  score = reached = 0;
  spawn();
  spawn();
}

/* The file: a letter a cell from 'a' for empty, then score, best and reached. */
static void save(void) {
  char path[128], t[64], *p = t;
  int i;
  for (i = 0; i < N * N; i++) *p++ = (char)('a' + cell[i / N][i % N]);
  *p++ = '\n';
  p = ui_putn(p, score), *p++ = '\n';
  p = ui_putn(p, best), *p++ = '\n';
  p = ui_putn(p, reached), *p++ = '\n';
  if (dsn_config_path("game.txt", path, sizeof path) > 0) dsn_fs_write(path, ui_len(path), t, (int)(p - t));
}

static int load(void) {
  char path[128], t[64], *p = t, *board;
  int i;
  if (dsn_config_path("game.txt", path, sizeof path) < 0 || !ui_read_file(path, t, sizeof t)) return 0;
  board = ui_take_line(&p);
  if (ui_len(board) != N * N) return 0;
  for (i = 0; i < N * N; i++)
    if (board[i] < 'a' || board[i] > 'a' + 17) return 0;
  for (i = 0; i < N * N; i++) cell[i / N][i % N] = (unsigned char)(board[i] - 'a');
  if (!ui_parse_int(ui_take_line(&p), &score)) score = 0;
  if (!ui_parse_int(ui_take_line(&p), &best)) best = score;
  if (!ui_parse_int(ui_take_line(&p), &reached)) reached = 0;
  return space() < N * N;
}

/* Each step looks heavier than the last: a growing outline, then a shaded frame
   round a white plate, then solid black, then black with white lines. The
   number itself is always on plain white or plain black. */
static void draw_tile(int x, int y, int s, int e) {
  const cv_font *f;
  char t[8];
  int ink = e < 7, r = 12;
  if (!e) {
    cv_round(x + s / 2 - 3, y + s / 2 - 3, 6, 6, 3, CV_BLACK);
    return;
  }
  if (e < 4) {
    cv_ring(x, y, s, s, r, e == 1 ? 2 : e == 2 ? 4 : 7, CV_BLACK);
  } else if (e < 7) {
    cv_round(x, y, s, s, r, e == 4 ? CV_LIGHT : e == 5 ? CV_MID : CV_DARK);
    cv_ring(x, y, s, s, r, 2, CV_BLACK);
    cv_round(x + 12, y + 12, s - 24, s - 24, 6, CV_WHITE);
    cv_ring(x + 12, y + 12, s - 24, s - 24, 6, 2, CV_BLACK);
  } else {
    cv_round(x, y, s, s, r, CV_BLACK);
    if (e > 7) cv_ring(x + 4, y + 4, s - 8, s - 8, 9, e < 10 ? 1 : 3, CV_WHITE);
    if (e == 9 || e > 10) cv_ring(x + 9, y + 9, s - 18, s - 18, 5, 1, CV_WHITE);
  }
  ui_putn(t, 1 << e);
  f = e < 4 ? &font_tile_l : e < 10 ? &font_tile_m : &font_tile_s;
  if (cv_width(f, t) > s - 26) f = &font_tile_s;
  if (cv_width(f, t) > s - 22) f = BOLD;
  cv_text(f, x + s / 2, y + (s + f->cap) / 2, CV_CENTER, ink, t);
}

static void draw_board(int x, int y, int side) {
  int gap = 10, s = (side - 3 * gap) / 4, i;
  for (i = 0; i < N * N; i++) draw_tile(x + i % N * (s + gap), y + i / N * (s + gap), s, cell[i / N][i % N]);
}

static void draw_count(int x, int y, int w, const char *name, int value) {
  char t[12];
  cv_ring(x, y, w, 72, 12, 2, CV_BLACK);
  cv_text(SMALL, x + w / 2, y + 26, CV_CENTER, 1, name);
  ui_putn(t, value);
  cv_text(BOLD, x + w / 2, y + 56, CV_CENTER, 1, t);
}

/* What to know now, in at most two lines. */
static void draw_advice(int x, int base, int align) {
  const char *a = "Join equal tiles", *b = "to reach 2048";
  if (stuck()) a = "No moves left", b = "Confirm starts again";
  else if (reached) a = "You made 2048!", b = "Keep going";
  cv_text(BOLD, x, base, align, 1, a);
  cv_text(BODY, x, base + 34, align, 1, b);
}

static void draw(void) {
  int bottom;
  ui_begin();
  bottom = cv_h - ui_foot() - 8;
  if (cv_w < cv_h) {
    int side = cv_w - 2 * GUTTER, y = 128 + (bottom - 128 - side - 86) / 2;
    cv_text(&font_tile_l, GUTTER, 76, CV_LEFT, 1, "2048");
    draw_count(cv_w - GUTTER - 118, 24, 118, "Best", best);
    draw_count(cv_w - GUTTER - 118 - 128, 24, 118, "Score", score);
    draw_board(GUTTER, y, side);
    draw_advice(cv_w / 2, y + side + 50, CV_CENTER);
  } else {
    int side = bottom - 20, x = GUTTER + side + 48, w = cv_w - x - GUTTER;
    draw_board(GUTTER, 20, side);
    cv_text(&font_tile_l, x, 62, CV_LEFT, 1, "2048");
    draw_count(x, 98, (w - 12) / 2, "Score", score);
    draw_count(x + (w + 12) / 2, 98, (w - 12) / 2, "Best", best);
    draw_advice(x, 226, CV_LEFT);
  }
}

static void show(void) {
  static const ui_keys keys = {"Back", "Menu", "Left", "Right", "Slide tiles"};
  static const ui_keys over = {"Back", "New game", "", "", ""};
  draw();
  ui_show(stuck() ? &over : &keys);
}

int main(void) {
  ui_load_turn();
  if (!load()) new_game();
  show();
  for (;;) {
    int e = dsn_wait_event(), t = DSN_EV_TYPE(e), dir = ui_direction(e);
    if (t == DSN_EV_BACK) return 0;
    if (t == DSN_EV_CONFIRM && stuck()) {
      new_game();
      save();
    } else if (t == DSN_EV_CONFIRM) {
      const char *items[] = {"Keep playing", "New game", ui_turn_label()};
      int pick = ui_menu("2048", items, 3);
      if (pick == 1) {
        static const char *const sure[] = {"No, keep this one", "Yes, start again"};
        draw();
        if (ui_menu("Give up this game?", sure, 2) == 1) {
          new_game();
          save();
        }
      } else if (pick == 2) {
        ui_apply_turn();
      }
    } else if (dir && slide(dir)) {
      spawn();
      save();
    } else {
      continue;
    }
    show();
  }
}
