#include "yomi.h"
#include "dict.h"
#include "accent.h"
#include "number.h"

enum { D_FLAG, D_FI, D_KG, D_MAT, D_RULE, D_GO, D_FORM, D_OTHER, D_BITS, D_RANK, D_PROB, D_KPROB, D_KOFF, D_BKEY, D_BCNT, D_BOFF, D_KAN, D_WORD };
enum { N_K, N_G, N_R, N_F, N_O, N_NOUN, N_SYM, N_NUM, N_BOS, N_SAHEN, N_STEP, N_KAN, N_ENT, N_BLK };
enum { YOMI_KAN1 = 8000, YOMI_KAN2 = 8000 };   /* 辞書に無い漢字の重さ */
enum { S_NUM = 0xFFFF, S_UNK = 0xFFFE, S_KAN = 0xFFFD, S_TOP = 0xFFFC };
typedef struct { int32_t total; int16_t prev, next; uint16_t blk, ord; uint8_t end, k, form, start; } y_node;   /* 16 バイト */
typedef struct { const yomi_dic *d; uint16_t *t; int16_t *at; y_node *n; yomi_tok *w; int nn, len, full; } y_state;

static uint32_t y_u16(const uint8_t *p, uint32_t i) { return p[i * 2] | (uint32_t)p[i * 2 + 1] << 8; }
static uint32_t y_u32(const uint8_t *p, uint32_t i) { return y_u16(p, i * 2) | y_u16(p, i * 2 + 1) << 16; }

int yomi_open(yomi_dic *d, const void *dic, uint32_t size) {
  const uint8_t *p = (const uint8_t *)dic, *b = p; uint32_t i, zk;
  if (size < 64 || memcmp(p, "YOMI", 4) || p[4] != 4) return -1;
  if (size < y_u32(p, 4)) return -2;   /* 途中までしか無い */
  for (i = 0; i < 11; i++) d->n[i] = p[5 + i];
  p += 20;
  d->p[D_FLAG] = p; p += 4 * d->n[N_F]; d->p[D_FI] = p; p += d->n[N_K]; d->p[D_KG] = p; p += d->n[N_K] + d->n[N_G];
  d->p[D_MAT] = p; p += d->n[N_K] * d->n[N_K]; d->p[D_RULE] = p; p += 6 * d->n[N_R]; d->p[D_GO] = p; p += 3 * d->n[N_G];
  i = y_u16(p, 0); p += 2; d->p[D_FORM] = p; p += i; d->p[D_OTHER] = p; p += 2 * d->n[N_O];
  d->p[D_BITS] = p; p += (0xA000 - 0x4E00) / 8; d->p[D_RANK] = p; p += (0xA000 - 0x4E00) / 256 * 2;
  p += (4 - (p - b) % 4) % 4;
  d->n[N_KAN] = y_u32(p, 0); d->n[N_ENT] = y_u32(p, 1); d->n[N_BLK] = y_u32(p, 2); zk = y_u32(p, 3); if (y_u32(p, 5) != C_N) return -1; p += 24;
  d->p[D_PROB] = p; p += (C_N + 1) / 2; d->p[D_KPROB] = p; p += 1 << (KANJI_BITS - 1); d->p[D_KOFF] = p; p += (d->n[N_KAN] + 15) / 16 * 2;
  d->p[D_BKEY] = p; p += 2 * d->n[N_BLK]; d->p[D_BCNT] = p; p += 2 * d->n[N_BLK]; d->p[D_BOFF] = p; p += 4 * d->n[N_BLK]; d->p[D_KAN] = p; p += zk; d->p[D_WORD] = p;
  return p > b + size ? -2 : 0;
}

static int y_kind(int c) { return c >= '0' && c <= '9' ? 1 : c >= 'A' && c <= 'Z' ? 2 : c >= 0x30A1 && c <= 0x30FC && c != 0x30FB ? 3 : c >= 0x3041 && c <= 0x3096 ? 4 : (c >= 0x4E00 && c <= 0x9FFF) || c == 0x3005 ? 5 : 0; }

/* 字を、辞書の中の種類と番号に。無ければ -1 */
static int y_code(const yomi_dic *d, int c) {
  if (c >= 0x3041 && c <= 0x3096) return T_HIRA << 13 | (c - 0x3040);
  if (c >= 0x30A1 && c <= 0x30FC && c != 0x30FB) return T_KATA << 13 | (c - 0x30A0);
  if (c >= 0x4E00 && c <= 0x9FFF) {
    int x = c - 0x4E00, i, r; const uint8_t *b = d->p[D_BITS];
    if (!(b[x >> 3] >> (x & 7) & 1)) return -1;
    r = (int)y_u16(d->p[D_RANK], (uint32_t)x >> 8);
    for (i = x >> 8 << 5; i <= x >> 3; i++) { int v = b[i]; if (i == x >> 3) v &= (1 << (x & 7)) - 1; for (; v; v &= v - 1) r++; }
    return T_KANJI << 13 | r;
  }
  { int a = 0, z = (int)d->n[N_O] - 1; while (a <= z) { int m = (a + z) >> 1, v = (int)y_u16(d->p[D_OTHER], (uint32_t)m); if (v == c) return (T_OTHER << 13 | m) & 0xFFFF; if (v < c) a = m + 1; else z = m - 1; } }
  return -1;
}
static void y_start(yd_coder *c, const yomi_dic *d, const uint8_t *p) {
  c->prob = d->p[D_PROB]; c->kprob = d->p[D_KPROB]; c->range = 0xFFFFFFFFu;
  c->code = (uint32_t)p[1] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 8 | p[4]; c->p = p + 5;
}

static void y_add(y_state *w, int s, int e, int k, int cost, int blk, int ord, int form) {
  const int8_t *m = (const int8_t *)w->d->p[D_MAT]; uint32_t nk = w->d->n[N_K]; int32_t best = INT32_MAX; int i, bp = -1; y_node *q;
  for (i = w->at[s]; i >= 0; i = w->n[i].next) { int32_t c = w->n[i].total + m[w->n[i].k + nk * (uint32_t)k] * 64; if (c < best) best = c, bp = i; }
  if (bp < 0) return;
  best += cost;
  for (i = w->at[e]; i >= 0; i = w->n[i].next) if (w->n[i].k == k) {   /* 同じ所で終わる同じ組は、軽い方だけ残す */
    if (w->n[i].total <= best) return;
    q = &w->n[i]; goto put;
  }
  if (w->nn == YOMI_NODES) { w->full = 1; return; }
  i = w->nn++; q = &w->n[i]; q->next = w->at[e]; w->at[e] = (int16_t)i;
put:
  q->total = best; q->prev = (int16_t)bp; q->blk = (uint16_t)blk; q->ord = (uint16_t)ord; q->end = (uint8_t)e; q->k = (uint8_t)k; q->form = (uint8_t)form; q->start = (uint8_t)s;
}

static int y_block(const yomi_dic *d, int key) {
  int a = 0, z = (int)d->n[N_BLK] - 1, r = -1;
  while (a <= z) { int m = (a + z) >> 1; if ((int)y_u16(d->p[D_BKEY], (uint32_t)m) <= key) r = m, a = m + 1; else z = m - 1; }
  return r;
}

/* s から始まる語を、辞書から全部足す */
static int y_scan(y_state *w, int s, const uint16_t *cd) {   /* 返り値: 1 語が有った、2 1 字の語が有った、4 2 字の語が有った */
  const yomi_dic *d = w->d; int key = cd[s], b, i, n, hit = 0, left = w->len - s; yd_coder c; yd_ent e;
  if (key == 0xFFFF || (b = y_block(d, key)) < 0) return 0;
  memset(&c, 0, sizeof c); memset(&e, 0, sizeof e); y_start(&c, d, d->p[D_WORD] + y_u32(d->p[D_BOFF], (uint32_t)b));
  n = (int)y_u16(d->p[D_BCNT], (uint32_t)b);
  for (i = 0; i < n; i++) {
    int j, k;
    yd_entry(&c, &e, 0, d->p[D_KG], !i);
    k = (e.type[0] << 13 | e.c[0]) & 0xFFFF;
    if (k < key) continue;
    if (k > key) break;
    for (j = 1; j < e.n && j < left; j++) if (((e.type[j] << 13 | e.c[j]) & 0xFFFF) != cd[s + j]) break;
    if (j < e.n) { if (j < left && ((e.type[j] << 13 | e.c[j]) & 0xFFFF) > cd[s + j] && j == 1) break; continue; }
    { int cost = e.cost * (int)d->n[N_STEP] * 64 - 2048;
      if (e.k < d->n[N_K]) y_add(w, s, s + e.n, e.k, cost, b, i, 0), hit |= e.n == 1 ? 3 : e.n == 2 ? 5 : 1;
      else {
        const uint8_t *g = d->p[D_GO] + 3 * (e.k - d->n[N_K]), *f = d->p[D_FORM] + (g[0] | g[1] << 8); int x, y, m = g[2];
        for (x = 0; x < m; x++) {
          int sn = f[2] >> 4, pn = f[2] & 15;
          for (y = 0; y < sn && e.n + y < left; y++) if (cd[s + e.n + y] != (T_HIRA << 13 | f[3 + y])) break;
          if (y == sn) y_add(w, s, s + e.n + sn, f[0], cost + (int8_t)f[1] * 64, b, i, x), hit |= 1;
          f += 3 + sn + pn;
        }
      } }
  }
  return hit;
}

static void y_reading(const yomi_dic *d, int i, yd_kan *k) {
  yd_coder c; int j; memset(&c, 0, sizeof c); y_start(&c, d, d->p[D_KAN] + y_u16(d->p[D_KOFF], (uint32_t)i >> 4));
  for (j = i & ~15; j <= i; j++) yd_kanji(&c, k, 0);
}
static void y_append(yomi_tok *t, const uint8_t *r, int n) { while (n-- > 0 && t->np < YOMI_PRON) t->pron[t->np++] = *r++; }
static int y_soft(int c) { return c == 0x22 ? 0x18 : c == 0x25 ? 0x1A : c; }        /* ヂ ヅ */

/* 選んだ候補を、もう 1 度辞書から読んで、発音を作る */
static void y_fill(y_state *w, const y_node *q, yomi_tok *t, const uint16_t *cd) {
  static const uint8_t none[6];
  const yomi_dic *d = w->d; int i, n = q->end - q->start; yd_kan k;
  memset(t, 0, sizeof *t); t->chain = -1; t->s = q->start; t->n = (uint8_t)n; t->rule = none; t->f = y_u32(d->p[D_FLAG], d->p[D_FI][q->k]);
  if (q->blk == S_NUM) return;
  if (q->blk == S_UNK) { y_unknown(t, w->t + q->start, n); return; }
  if (q->blk == S_KAN) {
    yd_kan k2; uint8_t *r, *r2 = 0;
    y_reading(d, cd[q->start] & 0x1FFF, &k); r = k.r[n == 1 ? k.n > 1 : k.at[0]];
    if (n == 2) {
      y_reading(d, cd[q->start + 1] & 0x1FFF, &k2); r2 = k2.r[k.mate[0] ? k2.n > 1 : k2.at[1]];
      if (k2.mate[1]) r = k.r[k.n > 1];
    }
    y_append(t, r + 1, r[0]);
    if (n == 2) y_join(t, r2 + 1), y_append(t, r2 + 1, r2[0]);
    t->mora = (uint8_t)y_morae(t->pron, t->np); t->acc = t->mora <= 2; t->f |= F_KAN;
    if (n == 2 && OPT(6)) t->rule = y_pair;
    return;
  }
  { yd_coder c; yd_ent e; int m, g; memset(&c, 0, sizeof c); memset(&e, 0, sizeof e); y_start(&c, d, d->p[D_WORD] + y_u32(d->p[D_BOFF], q->blk));
    for (i = 0; i <= q->ord; i++) yd_entry(&c, &e, 0, d->p[D_KG], !i);
    if (e.irr) y_append(t, e.pron, e.np);
    else for (i = 0; i < e.n; i++) {
      int x = e.c[i]; uint8_t o;
      if (e.type[i] == T_KANJI) {
        if (e.rank[i] == 15) y_append(t, e.esc[i] + 1, e.esc[i][0]);
        else { y_reading(d, x, &k); y_append(t, k.r[e.rank[i]] + 1, k.r[e.rank[i]][0]); }
        continue;
      }
      o = (uint8_t)y_soft(x);
      if (e.rank[i]) o = x == 0x2F ? 0x4F : x == 0x38 ? 8 : x == 0x52 ? 0x0A : 0x5C;
      y_append(t, &o, 1);
    }
    m = y_morae(t->pron, t->np); g = yd_group(&e, d->p[D_KG]);
    t->acc = e.acc && (g == 4 || e.k >= d->n[N_K]) ? (uint8_t)(m - e.acc + 1) : e.acc;
    if (e.acc == 14 && e.k >= d->n[N_K]) t->acc = (uint8_t)(m + 1);   /* 対する: 幹の次の拍 */
    t->rule = d->p[D_RULE] + 6 * e.rule;
    if (e.k >= d->n[N_K]) {
      const uint8_t *z = d->p[D_GO] + 3 * (e.k - d->n[N_K]), *f = d->p[D_FORM] + (z[0] | z[1] << 8);
      for (i = 0; i < q->form; i++) f += 3 + (f[2] >> 4) + (f[2] & 15);
      y_append(t, f + 3 + (f[2] >> 4), f[2] & 15);
    }
    t->mora = (uint8_t)y_morae(t->pron, t->np); }
}

/* 1 字読む。壊れた字は 0x25A0 (読まない記号) にして、次の字から続ける */
static int y_char(const uint8_t **p) {
  static const uint8_t half[] = {   /* 半角の片仮名 ｦ から ﾝ */
    0x52, 1, 3, 5, 7, 9, 0x43, 0x45, 0x47, 0x23, 0x5C, 2, 4, 6, 8, 0x0A, 0x0B, 0x0D, 0x0F, 0x11, 0x13, 0x15, 0x17, 0x19, 0x1B, 0x1D, 0x1F, 0x21, 0x24, 0x26, 0x28,
    0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x32, 0x35, 0x38, 0x3B, 0x3E, 0x3F, 0x40, 0x41, 0x42, 0x44, 0x46, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4F, 0x53 };
  int c = *(*p)++, more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  if (c >= 0x80) {
    if (!more) return 0x25A0;
    for (c &= 63 >> more; more; more--) { if ((**p & 0xC0) != 0x80) return 0x25A0; c = c << 6 | (*(*p)++ & 63); }
  }
  if (c >= 0xFF01 && c <= 0xFF5E) c -= 0xFEE0;
  if (c >= 'a' && c <= 'z') c -= 32;
  if (c >= 0xFF66 && c <= 0xFF9D) {
    int k = half[c - 0xFF66], mark = (*p)[0] == 0xEF && (*p)[1] == 0xBE ? (*p)[2] : 0;
    if (mark == 0x9E && (k == 6 || (k >= 0x0B && k <= 0x28 && k != 0x23) || (k >= 0x2F && k <= 0x3B))) k = k == 6 ? 0x54 : k + 1, *p += 3;
    else if (mark == 0x9F && k >= 0x2F && k <= 0x3B) k += 2, *p += 3;
    return 0x30A0 + k;
  }
  if (c >= 0x2460 && c <= 0x2469) return c == 0x2469 ? 0x5341 : c - 0x2460 + '1';   /* ① から ⑩ */
  switch (c) {
    case 0x2015: case 0x2014: case 0x2212: case 0x2010: return '-';
    case 0x2103: return 0x5EA6;                                                      /* ℃: 度 */
    case 0xFFE5: return 0xA5;                                                        /* ￥ */
    case 0xFF61: return 0x3002; case 0xFF64: return 0x3001;                          /* ｡ ､ */
    case 0x9AD9: return 0x9AD8; case 0xFA11: return 0x5D0E; case 0x20BB7: return 0x5409; case 0x6FF5: return 0x6D5C;   /* 髙 﨑 𠮷 濵 */
  }
  return c > 0xFFFF ? 0x25A0 : c;
}

/* 後ろで分けやすい平仮名: は が を に で と も て */
static int y_tie(int c) { return c == 0x306F || c == 0x304C || c == 0x3092 || c == 0x306B || c == 0x3067 || c == 0x3068 || c == 0x3082 || c == 0x3066; }

/* p の , は、12,500 のような桁の区切りか。n と before は、前に続く数字の数と、その前にもう区切りが有ったか */
static int y_comma(const uint8_t *p, int n, int before) {
  int i;
  if (!n || (before ? n != 3 : n > 3)) return 0;
  for (i = 0; i < 4; i++) { int c = *p ? y_char(&p) : 0; if ((y_kind(c) == 1) != (i < 3)) return 0; }
  return 1;
}

/* -5 と +5 の符号を読む字に、¥500 を 500円 に */
static void y_signs(uint16_t *t, int n) {
  int i, j;
  for (i = 0; i + 1 < n; i++) {
    int was = i ? y_kind(t[i - 1]) : 0;
    if (t[i + 1] == 0x3064 && t[i] > '0' && t[i] <= '9' && was != 1 && was != 2 && (!i || t[i - 1] != '.')) { t[i] = y_num[t[i] - '0']; continue; }   /* 2つ は 二つ に */
    if (y_kind(t[i + 1]) != 1) continue;
    if (t[i] == '-' && was != 1 && was != 2 && (!i || t[i - 1] != '-')) t[i] = Y_MINUS;
    if (t[i] == '+') t[i] = Y_PLUS;
    if (t[i] == 0xA5 || t[i] == '$') {
      int c = t[i] == '$' ? '$' : 0x5186;
      for (j = i; j + 1 < n && (y_kind(t[j + 1]) == 1 || (t[j + 1] == '.' && j + 2 < n && y_kind(t[j + 2]) == 1)); j++) t[j] = t[j + 1];
      t[j] = (uint16_t)c; i = j;
    }
  }
}

/* 10:30 を 10時30分 に、23:59:30 を 23時59分30秒 に */
static int y_clock(uint16_t *t, int n) {
  int i, k;
#define Y_D(a) (y_kind(t[a]) == 1)
  for (i = 1; i + 5 < n && n < YOMI_CHARS; i++) if (t[i] == ':' && t[i + 3] == ':' && Y_D(i - 1) && Y_D(i + 1) && Y_D(i + 2) && Y_D(i + 4) && Y_D(i + 5) && (i + 6 == n || (!Y_D(i + 6) && t[i + 6] != ':')) && (i < 3 || !Y_D(i - 3)) && (i < 2 || t[i - 2] != ':')) {
    memmove(t + i + 7, t + i + 6, (size_t)(n - i - 6) * 2); n++;
    t[i] = 0x6642; t[i + 3] = 0x5206; t[i + 6] = 0x79D2;
    for (k = i + 4; k > i; k -= 3) if (t[k] == '0') { memmove(t + k, t + k + 1, (size_t)(n - k - 1) * 2); n--; }
  }
#undef Y_D
  for (i = 1; i + 2 < n && n < YOMI_CHARS; i++) if (t[i] == ':' && y_kind(t[i - 1]) == 1 && t[i + 1] >= '0' && t[i + 1] < '6' && y_kind(t[i + 2]) == 1 && (i + 3 == n || (y_kind(t[i + 3]) != 1 && t[i + 3] != ':')) && (i < 3 || y_kind(t[i - 3]) != 1) && (i < 2 || t[i - 2] != ':')) {
    t[i] = 0x6642;
    if (t[i + 1] == '0' && t[i + 2] == '0') { memmove(t + i + 1, t + i + 3, (size_t)(n - i - 3) * 2); n -= 2; continue; }
    if (t[i + 1] == '0') { t[i + 1] = t[i + 2]; t[i + 2] = 0x5206; continue; }
    memmove(t + i + 4, t + i + 3, (size_t)(n - i - 3) * 2); t[i + 3] = 0x5206; n++;
  }
  return n;
}

_Static_assert(sizeof(yomi_tok) <= 56 + 2 * sizeof(void *) && sizeof(y_node) == 16 && YOMI_NODES * sizeof(y_node) >= Y_NUMBER * sizeof(yomi_tok), "YOMI_WORK が足りない");

const char *yomi_next(const yomi_dic *d, void *work, const char **text) {
  const uint8_t *p = (const uint8_t *)*text; char *out; y_state w; uint16_t *cd;   /* 読みは、使い終わった候補の場所に書く */
  work = (void *)(((uintptr_t)work + 7) & ~(uintptr_t)7);
  w.d = d; w.w = (yomi_tok *)work; w.n = (y_node *)(w.w + YOMI_TOKENS); w.t = (uint16_t *)(w.n + YOMI_NODES); cd = w.t + YOMI_CHARS + 2; w.at = (int16_t *)(cd + YOMI_CHARS + 2);
  out = (char *)w.n;
  while (*p) {
    const uint8_t *from = p, *good, *half, *edge; int run, sep, en, n, gn, hn, s, i, ask, m, best, limit = YOMI_CHARS; int32_t bt; const int8_t *mat = (const int8_t *)d->p[D_MAT];
  again:
    /* 文の終わりか、limit 字まで。途中で分ける時は、読点の後、「は」や「を」の後、字の種類が変わる所の順に探す。数の途中では分けない */
    p = from; good = half = edge = 0; run = sep = en = n = gn = hn = ask = m = 0; best = -1; bt = INT32_MAX;
    while (*p) {
      const uint8_t *was = p; int c = y_char(&p);
      if (c == '\n' || c == '\r') { if (n) break; continue; }
      if (c == ',') { if (y_comma(p, run, sep)) { run = 0; sep = 1; continue; } c = 0x3001; }      /* 桁の区切りは読まない */
      if (y_kind(c) == 1) run++; else run = sep = 0;
      if (n && y_tie(w.t[n - 1]) && y_kind(c) != 4 && y_kind(c)) half = was, hn = n;
      if (n && y_kind(w.t[n - 1]) > 1 && y_kind(c) != y_kind(w.t[n - 1]) && y_kind(c) && y_kind(c) != 4) edge = was, en = n;
      if (n == limit) { if (good) p = good, n = gn; else if (half && hn > limit / 2) p = half, n = hn; else if (edge && en > limit / 4) p = edge, n = en; else p = was; break; }
      w.t[n++] = (uint16_t)c;
      if (c == 0x3002 || c == '?' || c == '!') { ask = c == '?'; while (*p) { const uint8_t *b = p; c = y_char(&p); if (c == '?') ask = 1; else if (c != '!' && c != 0x3002) { p = b; break; } } break; }
      if (c == 0x3001) good = p, gn = n;
    }
    *text = (const char *)p;
    if (!n) break;
    y_signs(w.t, n);
    n = y_clock(w.t, n);
    w.t[n] = 0; w.len = n; w.nn = 1; w.full = 0;
    for (i = 0; i < n; i++) { int c = y_code(d, w.t[i]); cd[i] = c < 0 ? 0xFFFF : (uint16_t)c; w.at[i] = -1; }
    w.at[n] = -1; w.at[0] = 0; memset(&w.n[0], 0, sizeof w.n[0]); w.n[0].prev = w.n[0].next = -1; w.n[0].k = (uint8_t)d->n[N_BOS]; w.n[0].blk = S_TOP;
    for (s = 0; s < n; s++) {
      int kd = y_kind(w.t[s]), hit, noun = (int)d->n[N_NOUN], e = s;
      if (w.at[s] < 0) continue;
      hit = y_scan(&w, s, cd);
      if (kd == 1) {
        while (e < n && (y_kind(w.t[e]) == 1 || (w.t[e] == '.' && e > s && y_kind(w.t[e + 1]) == 1))) e++;
        y_add(&w, s, e, (int)d->n[N_NUM], 3000, S_NUM, 0, 0);
      } else if (kd == 2 || kd == 3) {
        while (e < n && y_kind(w.t[e]) == kd) e++;
        y_add(&w, s, e, noun, kd == 3 ? 8360 : 11820, S_UNK, 0, 0); if (e > s + 1) y_add(&w, s, s + 1, noun, 14000, S_UNK, 0, 0);
      } else if (kd == 5 && cd[s] != 0xFFFF && cd[s] >> 13 == T_KANJI) {
        if (!(hit & 2)) y_add(&w, s, s + 1, noun, YOMI_KAN1, S_KAN, 0, 0);
        if (!(hit & 4) && s + 1 < n && cd[s + 1] != 0xFFFF && cd[s + 1] >> 13 == T_KANJI) y_add(&w, s, s + 2, noun, YOMI_KAN2, S_KAN, 0, 0), y_add(&w, s, s + 2, (int)d->n[N_SAHEN], YOMI_KAN2 + 500, S_KAN, 0, 0);
      } else if (!hit || kd == 4) y_add(&w, s, s + 1, kd || w.t[s] == Y_MINUS || w.t[s] == Y_PLUS ? noun : (int)d->n[N_SYM], kd == 4 ? 14341 : kd ? 12000 : 4190, S_UNK, 0, 0);
    }
    for (i = w.at[n]; i >= 0; i = w.n[i].next) { int32_t c = w.n[i].total + mat[w.n[i].k + d->n[N_K] * d->n[N_BOS]] * 64; if (c < bt) bt = c, best = i; }
    if ((w.full || best < 0) && limit > 8) { limit = (n < limit ? n : limit) * 3 / 4; goto again; }   /* 候補が作業場に入り切らない: 短く分ける */
    /* 後ろからたどった道を逆にする */
    { int a = best, b = -1; while (a >= 0) { int c = w.n[a].prev; w.n[a].prev = (int16_t)b; b = a; a = c; }
      for (a = b < 0 ? -1 : w.n[b].prev; a >= 0 && m < YOMI_TOKENS - 8; a = w.n[a].prev) y_fill(&w, &w.n[a], &w.w[m++], cd);
      if (a >= 0 && limit > 8) { limit = (n < limit ? n : limit) * 3 / 4; goto again; } }
    m = y_numbers(w.w, m, YOMI_TOKENS, w.t, (yomi_tok *)w.n);
    if (m < 0 && limit <= 8) return 0;
    for (i = s = 0; i < m; i++) s += w.w[i].mora + (w.w[i].np ? 0 : 1);      /* 1 度に返す音の数 */
    if (m < 0 || (s > YOMI_MORAS && limit > 8)) { limit = (n < limit ? n : limit) * 3 / 4; goto again; }
    y_accent(w.w, m, w.t);
    if (y_write(w.w, m, out, YOMI_NODES * (int)sizeof(y_node), ask) > 3) return out;   /* 記号だけなら次の文へ */
  }
  *text = (const char *)p;
  return 0;
}

int yomi_read(const yomi_dic *d, void *work, const char *text, char *out, int max) {
  const char *s; int o = 0;
  while ((s = yomi_next(d, work, &text))) { int k = (int)strlen(s); if (o + k >= max) break; memcpy(out + o, s, (size_t)k); o += k; }
  if (o < max) out[o] = 0;
  return o;
}
