/* 縮めた辞書の形と、その読み方。書く側 (make/c/encode.c) と同じ関数を使い、食い違いが出ないようにしてある。
   表は全部フラッシュに置いたまま読む。確保はしない。

   辞書 = 頭 + 表 (文脈の重さ、品詞の札、規則、活用) + 漢字の表 + 語の塊。
   語は、表記の順に並べ、前の語と同じ所は書かず、残りを算術符号 (確からしさは固定の表) で書く。 */
#ifndef YOMI_DICT_H
#define YOMI_DICT_H
#include <stdint.h>
#include <string.h>

enum { YD_LEN = 16, YD_RD = 5 };
enum { T_END, T_HIRA, T_KATA, T_KANJI, T_OTHER };

/* 確からしさの表の並び。1 つ 4 ビット */
enum {
  C_SAME = 0, C_UP = C_SAME + 2, C_TYPE = C_UP + 8 * 5 * 5, C_TSORT = C_TYPE + 5 * 3 * 8, C_HIRA = C_TSORT + 8, C_KATA = C_HIRA + 3 * 128, C_OTHER = C_KATA + 2 * 128,
  C_SORT = C_OTHER + 128, C_K = C_SORT + 12 * 16, C_COST = C_K + 9 * 256, C_IRR = C_COST + 40 * 64, C_LONG = C_IRR + 5, C_SAMER = C_LONG + 4, C_RANK = C_SAMER + 2,
  C_ACC = C_RANK + 12 * 16, C_RULE = C_ACC + 5 * 7 * 16, C_KANA = C_RULE + 6 * 64, C_KN = C_KANA + 2 * 128, C_RN = C_KN + 32, C_RL = C_RN + 32, C_RK = C_RL + 2 * 8, C_RS = C_RK + 8 * 128, C_RP = C_RS + 1, C_RQ = C_RP + 2, C_RM = C_RQ + 2 * 16, C_N = C_RM + 2
};
enum { KANJI_BITS = 13 };

typedef struct {
  const uint8_t *p; uint32_t range, code;      /* 読む時 */
  int mode;                                    /* 0 読む、1 数える、2 書く */
  const uint8_t *prob, *kprob;
  uint32_t (*cnt)[2], (*kcnt)[2];              /* 数える時 */
  uint64_t low; uint32_t cache, cs; uint8_t *o; uint32_t n;  /* 書く時 */
} yd_coder;

typedef struct {
  uint8_t n, k, cost, acc, rule, irr, np;
  uint8_t type[YD_LEN]; uint16_t c[YD_LEN];    /* 字の種類と、その中での番号 */
  uint8_t rank[YD_LEN];                        /* 漢字は読みの番号 (15 は直に書く)、仮名は長い音にするか */
  uint8_t esc[YD_LEN][1 + YD_RD];
  uint8_t pron[48];                            /* irr の時の読み */
  uint8_t same;                                /* 前の語と同じ表記 */
} yd_ent;

#ifndef YD_WRITE
#define YD_MODE(c) 0
#else
#define YD_MODE(c) ((c)->mode)
static void yd_shift(yd_coder *c) {
  if (c->low < 0xFF000000u || c->low >> 32) {
    uint8_t b = (uint8_t)c->cache;
    do { if (c->n || c->cs < 0x80000000u) c->o[c->n++] = (uint8_t)(b + (uint8_t)(c->low >> 32)); b = 0xFF; } while (--c->cs);
    c->cache = (uint32_t)(c->low >> 24) & 0xFF;
  }
  c->cs++; c->low = (c->low & 0x00FFFFFFu) << 8;
}
static void yd_put(yd_coder *c, int p, int b) {
  uint32_t m = (c->range >> 8) * (uint32_t)p;
  if (!b) c->range = m; else c->low += m, c->range -= m;
  while (c->range < 1u << 24) { c->range <<= 8; yd_shift(c); }
}
#endif

static inline int yd_get(yd_coder *c, int p) {
  uint32_t m = (c->range >> 8) * (uint32_t)p; int b;
  if (c->code < m) c->range = m, b = 0; else c->code -= m, c->range -= m, b = 1;
  while (c->range < 1u << 24) { c->range <<= 8; c->code = c->code << 8 | *c->p++; }
  return b;
}
/* 0 の出やすさ (256 分のいくつ) の 16 段。辞書に出てくる確からしさとの差が小さくなるように選んだ */
static const uint8_t yd_p4[16] = {1, 5, 11, 22, 41, 60, 87, 114, 142, 167, 190, 213, 230, 243, 250, 255};
static inline int yd_bit(yd_coder *c, int x, int b) {
#ifdef YD_WRITE
  if (c->mode == 1) { c->cnt[x][b]++; return b; }
  if (c->mode == 2) { yd_put(c, yd_p4[c->prob[x >> 1] >> (x & 1) * 4 & 15], b); return b; }
#endif
  (void)b; return yd_get(c, yd_p4[c->prob[x >> 1] >> (x & 1) * 4 & 15]);
}
static inline int yd_kbit(yd_coder *c, int x, int b) {
#ifdef YD_WRITE
  if (c->mode == 1) { c->kcnt[x][b]++; return b; }
  if (c->mode == 2) { yd_put(c, yd_p4[c->kprob[x >> 1] >> (x & 1) * 4 & 15], b); return b; }
#endif
  (void)b; return yd_get(c, yd_p4[c->kprob[x >> 1] >> (x & 1) * 4 & 15]);
}
/* n ビットの数を上の桁から。more が 0 以上なら、それ以上の数だと分かっている */
static int yd_tree(yd_coder *c, int base, int n, int v) {
  int m = 1, i;
  for (i = n - 1; i >= 0; i--) m = m << 1 | yd_bit(c, base + m, v >> i & 1);
  return m - (1 << n);
}
static int yd_tree_from(yd_coder *c, int base, int kanji, int n, int v, int more, int sort) {
  int m = 1, i, eq = more >= 0;
  for (i = n - 1; i >= 0; i--) {
    int b = v >> i & 1;
    if (eq) {
      if (more >> i & 1) b = 1;
      else { b = yd_bit(c, sort + i, b); if (b) eq = 0; }
    } else b = kanji ? yd_kbit(c, m, b) : yd_bit(c, base + m, b);
    m = m << 1 | b;
  }
  return m - (1 << n);
}

static int yd_group(const yd_ent *e, const uint8_t *kg) {     /* 語の種類: 0 名詞、1 固有名詞、2 活用、3 その他、4 片仮名 */
  return e->type[0] == T_KATA && e->type[e->n - 1] == T_KATA ? 4 : kg[e->k] & 3;
}

/* 1 語。e には前の語が入っていて、次の語に変わる。書く時は w が次の語 */
static void yd_entry(yd_coder *c, yd_ent *e, const yd_ent *w, const uint8_t *kg, int first) {
  int l, i, L = e->n, g, ran = 0;
  yd_ent *o = e;
#define W(x) (YD_MODE(c) ? (int)(w->x) : 0)
  int same = first ? 0 : yd_bit(c, C_SAME + e->same, W(same));
  uint8_t old[YD_LEN];
  memcpy(old, e->rank, YD_LEN);
  if (!same) {
    int up = 0, wl = 0;
    if (YD_MODE(c)) { while (wl < w->n && wl < L && w->type[wl] == e->type[wl] && w->c[wl] == e->c[wl]) wl++; }
    if (first) l = 0;
    else {
      while (up < L && yd_bit(c, C_UP + e->type[L - 1 - up] * 40 + (L > 4 ? 4 : L) * 8 + (up > 7 ? 7 : up), L - wl != up)) up++;
      l = L - up;
    }
    ran = l;
    for (i = l;; i++) {
      int more = i == l && l < L && !first, pt = i ? e->type[i - 1] : 0, t, prev = more ? e->type[i] : -1, pc = more ? e->c[i] : -1;
      int wt = YD_MODE(c) ? (i < w->n ? w->type[i] : T_END) : 0;
      if (i == YD_LEN) break;
      t = yd_tree_from(c, C_TYPE + (pt * 3 + (i > 2 ? 2 : i)) * 8, 0, 3, wt, prev, C_TSORT);
      if (t == T_END) break;
      if (t != prev) pc = -1;
      { int v = YD_MODE(c) && i < w->n ? w->c[i] : 0;
        if (t == T_HIRA) v = yd_tree_from(c, C_HIRA + (pt == T_KANJI ? 2 : i > 0) * 128, 0, 7, v, pc, C_SORT + 16 + 64 * (i > 1 ? 2 : i));
        else if (t == T_KATA) v = yd_tree_from(c, C_KATA + (i > 0) * 128, 0, 7, v, pc, C_SORT + 32 + 64 * (i > 1 ? 2 : i));
        else if (t == T_KANJI) v = yd_tree_from(c, 0, 1, KANJI_BITS, v, pc, C_SORT + 64 * (i > 1 ? 2 : i));
        else v = yd_tree_from(c, C_OTHER, 0, 7, v, pc, C_SORT + 48 + 64 * (i > 1 ? 2 : i));
        e->type[i] = (uint8_t)t; e->c[i] = (uint16_t)v; }
    }
    e->n = (uint8_t)i;
  }
  e->same = (uint8_t)same;
  /* 品詞の組は、終わりの字で 8 通りに分ける。並びは、平仮名の番号、漢字 (1 字、2 字、3 字から)、片仮名 (だけ、ほか)、ほかの字。分け方は辞書の語から決めた */
  { static const char by[] = "0050000010444364411646471051145457605511554551554461544311324443515057600502100416500002360707";
    int lt = e->type[e->n - 1], x = same ? 8 : by[lt == T_HIRA ? e->c[e->n - 1] : lt == T_KANJI ? 86 + (e->n > 3 ? 3 : e->n) : lt == T_KATA ? 91 + (e->type[0] != T_KATA) : 93] - '0';
    o->k = (uint8_t)yd_tree(c, C_K + x * 256, 8, W(k)); }
  g = yd_group(e, kg);
  /* 重さは、組ごとのいつもの重さ (kg の上の 6 ビット) との差で書く */
  o->cost = (uint8_t)((yd_tree(c, C_COST + (g * 8 + (e->type[0] == T_KANJI) * 4 + (e->n > 3 ? 3 : e->n - 1)) * 64, 6, (W(cost) - (kg[e->k] >> 2)) & 63) + (kg[e->k] >> 2)) & 63);
  o->irr = (uint8_t)yd_bit(c, C_IRR + g, W(irr));
  if (o->irr) {
    o->np = (uint8_t)yd_tree(c, C_KN, 5, W(np));
    for (i = 0; i < o->np; i++) o->pron[i] = (uint8_t)yd_tree(c, C_KANA, 7, W(pron[i]));
    for (i = 0; i < e->n; i++) o->rank[i] = 0;
  } else for (i = 0; i < e->n; i++) {
    int t = e->type[i], v = W(rank[i]);
    if (t == T_HIRA) {
      /* う い は へ を は、書いたとおりに読まないことが有る */
      int k = e->c[i], q = k == 0x06 ? 0 : k == 0x04 ? 1 : k == 0x2F || k == 0x38 || k == 0x52 ? 2 : -1;
      o->rank[i] = q < 0 || (q < 2 && !i) ? 0 : (uint8_t)yd_bit(c, C_LONG + q, v);
    } else if (t == T_KANJI) {
      int a = i && e->type[i - 1] == T_KANJI, b = i + 1 < e->n && e->type[i + 1] == T_KANJI, x = (a ? b ? 2 : 3 : b ? 1 : i + 1 < e->n ? 4 : 0) * 2 + (g == 1);
      if (i < ran && old[i] < 15) { if (yd_bit(c, C_SAMER, v != old[i])) goto code; v = old[i]; }
      else code: v = yd_tree(c, C_RANK + x * 16, 4, v);
      o->rank[i] = (uint8_t)v;
      if (v == 15) { int j; o->esc[i][0] = (uint8_t)yd_tree(c, C_RL, 3, W(esc[i][0])); for (j = 1; j <= o->esc[i][0]; j++) o->esc[i][j] = (uint8_t)yd_tree(c, C_KANA + 128, 7, W(esc[i][j])); }
    } else o->rank[i] = 0;
  }
  o->acc = (uint8_t)yd_tree(c, C_ACC + (g * 7 + (e->n > 6 ? 6 : e->n)) * 16, 4, W(acc));
  o->rule = (uint8_t)yd_tree(c, C_RULE + (g + (g == 0 && !o->acc) * 5) * 64, 6, W(rule));
#undef W
}

/* 漢字 1 字の読みの一覧: 数、(熟語での読み、1 字での読み、ほか) */
typedef struct { uint8_t n, at[2], mate[2]; uint8_t r[15][1 + YD_RD]; } yd_kan;
/* 2 字の熟語での読み。at: 始めの字の時と終わりの字の時の読みの番号。mate: 始めの字の時に次の字を、終わりの字の時に前の字を、1 字での読みにするか (巻 は、黄巻 の 黄 をキにする) */
/* 前の仮名の種類: 1 小さい字、2 ア段 3 イ段 4 ウ段 5 エ段 6 オ段、7 ン ー ッ */
static int yd_vowel(int c) {
  if (c == 0x43 || c == 0x45 || c == 0x47) return 1;
  if (c == 0x53 || c == 0x5C || c == 0x23) return 7;
  if (c >= 0x49 && c <= 0x4D) return 2 + c - 0x49;                        /* ラ */
  if (c >= 0x3E && c <= 0x42) return 2 + c - 0x3E;                        /* マ */
  if (c >= 0x2F && c <= 0x3D) return 2 + (c - 0x2F) / 3;                  /* ハ */
  if (c >= 0x2A && c <= 0x2E) return 2 + c - 0x2A;                        /* ナ */
  if (c >= 0x0B && c <= 0x22) return 2 + (c - 0x0B) / 2 % 5;              /* カ サ タ チ */
  if (c >= 0x24 && c <= 0x29) return 4 + (c - 0x24) / 2;                  /* ツ テ ト */
  if (c < 0x0B) return 2 + (c - 1) / 2;
  return c == 0x4F || c == 0x44 ? 2 : c == 0x46 ? 4 : 6;                  /* ヤ ワ ユ ヨ */
}
static void yd_kanji(yd_coder *c, yd_kan *k, const yd_kan *w) {
  int i, j;
  k->n = (uint8_t)yd_tree(c, C_RN, 4, YD_MODE(c) ? w->n : 0);
  for (i = 0; i < k->n; i++) {
    if (i == 1 && yd_bit(c, C_RS, YD_MODE(c) ? !memcmp(w->r[0], w->r[1], 1 + (size_t)w->r[0][0]) : 0)) { memcpy(k->r[1], k->r[0], sizeof k->r[0]); continue; }
    k->r[i][0] = (uint8_t)yd_tree(c, C_RL + 8, 3, YD_MODE(c) ? w->r[i][0] : 0);
    for (j = 1; j <= k->r[i][0]; j++) k->r[i][j] = (uint8_t)yd_tree(c, C_RK + (j > 1 ? yd_vowel(k->r[i][j - 1]) : 0) * 128, 7, YD_MODE(c) ? w->r[i][j] : 0);
  }
  for (i = 0; i < 2; i++) {
    int v = YD_MODE(c) ? w->at[i] : 0;
    k->at[i] = k->n > 1 && yd_bit(c, C_RP + i, v > 0) ? (uint8_t)yd_tree(c, C_RQ + i * 16, 4, v) : 0;
    k->mate[i] = (uint8_t)yd_bit(c, C_RM + i, YD_MODE(c) ? w->mate[i] : 0);
  }
}
#endif
