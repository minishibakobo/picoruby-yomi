/* 語と漢字の読みを縮める。make.rb が作った数の並びを読み、辞書の後ろ半分を書き出す。
   使い方: encode 入力 出力 塊の語数
   入力: 組の数 と 組の種類..., 漢字の数 と (読みの数 (長さ 仮名...)...)..., 語の数 と 語...  (全部 10 進の数を空白で区切る) */
#define YD_WRITE
#include <stdio.h>
#include <stdlib.h>
#include "../../src/dict.h"
static int num(FILE *f) { int x; if (fscanf(f, "%d", &x) != 1) { fprintf(stderr, "数が足りない\n"); exit(1); } return x; }
static uint8_t kg[256];
static yd_kan *K; static int nk; static yd_ent *E; static int ne, blk;
static uint8_t prob[C_N], kprob[4096]; static uint32_t cnt[C_N][2], kcnt[8192][2];
static uint32_t *boff, nb; static uint16_t *bkey, *bcnt; static uint16_t *koff;
static int key(const yd_ent *e) { return e->type[0] << 13 | e->c[0]; }
static void begin(yd_coder *c) { c->low = 0; c->range = 0xFFFFFFFFu; c->cache = 0; c->cs = 1; }
static void end(yd_coder *c) { if (c->mode != 2) return; c->low = (c->low + 0xFFFF) & ~(uint64_t)0xFFFF; yd_shift(c); yd_shift(c); yd_shift(c); }
static uint32_t words(yd_coder *c) {
  yd_ent p; int i, in = 0; nb = 0; memset(&p, 0, sizeof p);
  uint32_t at0 = c->n;
  for (i = 0; i < ne; i++) {
    int first = !i || (in >= blk && key(&E[i]) != key(&E[i - 1]));
    if (first) { if (i) end(c); begin(c); boff[nb] = c->n - at0; bkey[nb++] = (uint16_t)key(&E[i]); in = 0; memset(&p, 0, sizeof p); }
    yd_entry(c, &p, &E[i], kg, first); in++; bcnt[nb - 1] = (uint16_t)in;
  }
  end(c);
  return c->n - at0;
}
static uint32_t kanji(yd_coder *c) {
  yd_kan k; int i; uint32_t at0 = c->n;
  for (i = 0; i < nk; i++) { if (i % 16 == 0) { if (i) end(c); begin(c); koff[i / 16] = (uint16_t)(c->n - at0); } yd_kanji(c, &k, &K[i]); }
  end(c); return c->n - at0;
}
int main(int c, char **v) {
  FILE *f = fopen(v[1], "r"); int i, j, m; blk = atoi(v[3]); (void)c;
  m = num(f); for (i = 0; i < m; i++) kg[i] = (uint8_t)num(f);
  nk = num(f); K = calloc((size_t)nk, sizeof *K);
  for (i = 0; i < nk; i++) { K[i].n = (uint8_t)num(f); for (j = 0; j < K[i].n; j++) { K[i].r[j][0] = (uint8_t)num(f); for (m = 1; m <= K[i].r[j][0]; m++) K[i].r[j][m] = (uint8_t)num(f); } K[i].at[0] = (uint8_t)num(f); K[i].at[1] = (uint8_t)num(f); m = num(f); K[i].mate[0] = m & 1; K[i].mate[1] = (uint8_t)(m >> 1); }
  ne = num(f); E = calloc((size_t)ne, sizeof *E);
  for (i = 0; i < ne; i++) {
    yd_ent *e = &E[i]; e->n = (uint8_t)num(f); for (j = 0; j < e->n; j++) { e->type[j] = (uint8_t)num(f); e->c[j] = (uint16_t)num(f); }
    e->k = (uint8_t)num(f); e->cost = (uint8_t)num(f); e->acc = (uint8_t)num(f); e->rule = (uint8_t)num(f); e->irr = (uint8_t)num(f);
    if (e->irr) { e->np = (uint8_t)num(f); for (j = 0; j < e->np; j++) e->pron[j] = (uint8_t)num(f); }
    else for (j = 0; j < e->n; j++) { e->rank[j] = (uint8_t)num(f); if (e->rank[j] == 15) { e->esc[j][0] = (uint8_t)num(f); for (m = 1; m <= e->esc[j][0]; m++) e->esc[j][m] = (uint8_t)num(f); } }
    if (i) { yd_ent *p = e - 1; e->same = p->n == e->n && !memcmp(p->type, e->type, YD_LEN) && !memcmp(p->c, e->c, sizeof e->c); }
  }
  fclose(f);
  boff = malloc(4 * (size_t)(ne + 1)); bkey = malloc(2 * (size_t)(ne + 1)); bcnt = malloc(2 * (size_t)(ne + 1)); koff = malloc(2 * (size_t)(nk / 16 + 1));
  yd_coder q; memset(&q, 0, sizeof q); q.mode = 1; q.cnt = cnt; q.kcnt = kcnt; words(&q); kanji(&q);
  for (i = 0; i < C_N; i++) { double a = cnt[i][0], z = cnt[i][1], best = -1e30; int b = 0; for (j = 0; j < 16; j++) { double s = a * __builtin_log(yd_p4[j]) + z * __builtin_log(256 - yd_p4[j]); if (s > best) best = s, b = j; } prob[i >> 1] |= (uint8_t)(b << (i & 1) * 4); }
  for (i = 0; i < 8192; i++) { double p = (kcnt[i][0] + 0.4) / (kcnt[i][0] + kcnt[i][1] + 0.8) * 256; int b = 0; double a = kcnt[i][0], z = kcnt[i][1], best = -1e30; (void)p;
    for (j = 0; j < 16; j++) { double s = a * __builtin_log(yd_p4[j]) + z * __builtin_log(256 - yd_p4[j]); if (s > best) best = s, b = j; } kprob[i >> 1] |= (uint8_t)(b << (i & 1) * 4); }
  q.mode = 2; q.prob = prob; q.kprob = kprob; q.o = malloc(64 * (size_t)ne + 100000); q.n = 0;
  uint32_t zk = kanji(&q), zw = words(&q);
  /* 読み直して同じになるか確かめる */
  { yd_ent p; uint32_t b = 0; int bad = 0; memset(&p, 0, sizeof p); yd_coder r; memset(&r, 0, sizeof r); r.prob = prob; r.kprob = kprob; r.mode = 0;
    for (i = 0; i < ne; i++) {
      int first = b < nb && (i == 0 || (key(&E[i]) != key(&E[i - 1]) && bkey[b] == key(&E[i])));
      if (first) { r.p = q.o + zk + boff[b++]; r.range = 0xFFFFFFFFu; r.p++; r.code = (uint32_t)r.p[0] << 24 | r.p[1] << 16 | r.p[2] << 8 | r.p[3]; r.p += 4; memset(&p, 0, sizeof p); }
      yd_entry(&r, &p, 0, kg, first);
      if (p.n != E[i].n || memcmp(p.type, E[i].type, p.n) || memcmp(p.c, E[i].c, 2 * p.n) || p.k != E[i].k || p.cost != E[i].cost || p.acc != E[i].acc || p.rule != E[i].rule || p.irr != E[i].irr || (p.irr ? memcmp(p.pron, E[i].pron, p.np) : memcmp(p.rank, E[i].rank, p.n))) { bad++; if (bad < 5) fprintf(stderr, "違う %d\n", i); }
    }
    if (bad) { fprintf(stderr, "読み直しが合わない %d\n", bad); return 1; } }
  f = fopen(v[2], "wb");
  uint32_t h[6] = {(uint32_t)nk, (uint32_t)ne, nb, zk, zw, C_N}; fwrite(h, 4, 6, f);
  fwrite(prob, 1, (C_N + 1) / 2, f); i = 1 << KANJI_BITS; fwrite(kprob, 1, (size_t)(i / 2), f);
  fwrite(koff, 2, (size_t)(nk + 15) / 16, f); fwrite(bkey, 2, nb, f); fwrite(bcnt, 2, nb, f); fwrite(boff, 4, nb, f); fwrite(q.o, 1, q.n, f); fclose(f);
  fprintf(stderr, "語 %d: %u B (1 語 %.2f B), 漢字の読み %d 字 %u B, 確からしさの表 %d + %d B, 塊 %u (索引 %u B)\n", ne, zw, zw / (double)ne, nk, zk, (C_N + 1) / 2, i / 2, nb, nb * 8);
  if (getenv("STAT")) { static const struct { const char *n; int a, b; } s[] = {{"same", C_SAME, C_UP}, {"up", C_UP, C_TYPE}, {"type", C_TYPE, C_HIRA}, {"hira", C_HIRA, C_KATA}, {"kata", C_KATA, C_OTHER}, {"other", C_OTHER, C_SORT}, {"sort", C_SORT, C_K}, {"k", C_K, C_COST}, {"cost", C_COST, C_IRR}, {"irr", C_IRR, C_LONG}, {"long", C_LONG, C_SAMER}, {"rank", C_SAMER, C_ACC}, {"acc", C_ACC, C_RULE}, {"rule", C_RULE, C_KANA}, {"kana", C_KANA, C_RN}, {"yomi", C_RN, C_N}};
    double t; for (unsigned x = 0; x < sizeof s / sizeof *s; x++) { t = 0; for (i = s[x].a; i < s[x].b; i++) t -= cnt[i][0] * __builtin_log2(yd_p4[prob[i >> 1] >> (i & 1) * 4 & 15] / 256.0) + cnt[i][1] * __builtin_log2(1 - yd_p4[prob[i >> 1] >> (i & 1) * 4 & 15] / 256.0); fprintf(stderr, "%s %.0f  ", s[x].n, t / 8); }
    t = 0; for (i = 0; i < 8192; i++) { double p = yd_p4[kprob[i >> 1] >> (i & 1) * 4 & 15] / 256.0; t -= kcnt[i][0] * __builtin_log2(p) + kcnt[i][1] * __builtin_log2(1 - p); } fprintf(stderr, "kanji %.0f\n", t / 8); }
}
