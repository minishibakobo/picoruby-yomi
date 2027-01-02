/* 試し用のエンジン。縮めない辞書で、語の数や組分けを変えて測る。
   使い方: lab 辞書.lab [-f 頻度の上限] [-o 直しの札] [-k 残す語の番号の表] [-s] < 文
         lab 辞書.lab -p 順番 数     残す語を選ぶ
         lab 辞書.lab -q 粗さ -t 語 [-u 抜かない語]     抜いても答えの変わらない語を探す */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define YOMI_LAB
#include "../../src/accent.h"
#include "../../src/number.h"
typedef struct { uint8_t n, type; uint16_t k; int16_t cost; uint8_t acc, rule; uint16_t freq; uint8_t np; const uint8_t *s, *p; } ent;
typedef struct { uint16_t k; int16_t d; uint16_t n, s[4], np; uint8_t p[4]; } form;
static uint32_t nk, nr, ng, ne, *flags; static const int16_t *mat; static const uint8_t *rules;
static form *forms[256]; static int nform[256]; static ent *E; static uint32_t *head; static uint32_t *nextp; static uint8_t *keep;
enum { HN = 1 << 20 };
static uint32_t hash(const uint8_t *s, int n) { uint32_t h = 2166136261u; for (int i = 0; i < n * 2; i++) h = (h ^ s[i]) * 16777619u; return (h ^ h >> 15) & (HN - 1); }
typedef struct { int s, e, k, cost, total, prev; int ent, form; } node;
static int show, seq, fbcost = 6000, fbmore = 1500;
static uint8_t kjmate[65536], (*kj)[3][6];   /* 漢字の読み [2 字の始め, 1 字, 2 字の終わり][長さ, 仮名...] */
static const char *prune, *thin, *stay; static int pmax, pskip = 12000;
static int sahen, noun, sym, numk, bos;
static int decode(const char *s, uint16_t *t, int max) {
  int n = 0; const uint8_t *p = (const uint8_t *)s;
  while (*p && n < max) {
    int c = *p++;
    if (c >= 0xF0) { p += 3; c = 0x25A0; } else if (c >= 0xE0) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; } else if (c >= 0xC0) { c = (c & 31) << 6 | (p[0] & 63); p++; }
    if (c >= 0xFF01 && c <= 0xFF5E) c -= 0xFEE0;
    if (c >= 'a' && c <= 'z') c -= 32;
    if (c == 0x2015 || c == 0x2014 || c == 0x2212 || c == 0x2010) c = '-';
    t[n++] = (uint16_t)c;
  }
  return n;
}
static int kind(int c) { return c >= '0' && c <= '9' ? 1 : c >= 'A' && c <= 'Z' ? 2 : c >= 0x30A1 && c <= 0x30FC && c != 0x30FB ? 3 : c >= 0x3041 && c <= 0x3096 ? 4 : c >= 0x4E00 && c <= 0x9FFF ? 5 : c == 0x3005 ? 5 : 0; }
static node *N; static int nn, capn;
static int *endat[512]; static int nend[512], cend[512];
static void add(int s, int e, int k, int cost, int en, int fo) {
  int best = 1 << 30, bp = -1;
  for (int i = 0; i < nend[s]; i++) { node *q = &N[endat[s][i]]; int c = q->total + mat[q->k + (size_t)nk * k]; if (c < best) best = c, bp = endat[s][i]; }
  if (bp < 0) return;
  if (nn == capn) N = realloc(N, sizeof *N * (capn = capn ? capn * 2 : 4096));
  N[nn] = (node){s, e, k, cost, best + cost, bp, en, fo};
  if (nend[e] == cend[e]) endat[e] = realloc(endat[e], sizeof(int) * (cend[e] = cend[e] ? cend[e] * 2 : 64));
  endat[e][nend[e]++] = nn++;
}
static const uint8_t none[6];
static yomi_tok T[600];
static int part[600], nparts;   /* 最後に読ませた文で選ばれた語の番号 */
static int run(const uint16_t *t, int n, char *out) {
    int i;
    for (i = 0; i <= n; i++) nend[i] = 0;
    nn = 0;
    if (!N) N = malloc(sizeof *N * (capn = 4096));
    N[nn++] = (node){0, 0, bos, 0, 0, -1, -1, 0};
    if (!cend[0]) endat[0] = malloc(sizeof(int) * (cend[0] = 64));
    endat[0][nend[0]++] = 0;
    for (int s = 0; s < n; s++) {
      if (!nend[s]) continue;
      int hit = 0, kd = kind(t[s]), one = 0, two = 0;
      for (int len = 1; len <= 30 && s + len <= n; len++)
        for (uint32_t x = head[hash((uint8_t *)(t + s), len)]; x; x = nextp[x]) {
          ent *e = &E[x - 1];
          if (e->n != len || memcmp(e->s, t + s, len * 2)) continue;
          if (!e->type) { add(s, s + len, e->k, e->cost, x - 1, 0); hit = 1; one |= len == 1; two |= len == 2; }
          else for (int j = 0; j < nform[e->k]; j++) {
            form *g = &forms[e->k][j];
            if (s + len + g->n <= n && !memcmp(g->s, t + s + len, g->n * 2)) add(s, s + len + g->n, g->k, e->cost + g->d, x - 1, j), hit = 1;
          }
        }
      if (kd == 1) { int e = s; while (e < n && (kind(t[e]) == 1 || ((t[e] == ',' || t[e] == '.') && e > s && kind(t[e + 1]) == 1))) e++; if (!s || kind(t[s - 1]) != 1) add(s, e, numk, 3000, -2, 0); if (nend[e]) hit = 1; else add(s, e, numk, 3000, -2, 0); }
      else if (kd == 2 || kd == 3) { int e = s; while (e < n && kind(t[e]) == kd) e++; add(s, e, noun, kd == 3 ? 8360 : 11820, -3, 0); if (e > s + 1) add(s, s + 1, noun, 14000, -3, 0); }
      else if (kd == 5 && kj && kj[t[s]][0][0]) { if (!one) add(s, s + 1, noun, fbcost + 1000, -4, 0); if (!two && kind(t[s + 1]) == 5 && s + 1 < n && kj[t[s + 1]][0][0]) add(s, s + 2, noun, fbcost + fbmore, -4, 0), add(s, s + 2, sahen, fbcost + fbmore + 500, -4, 0); }
      else if (!hit || kd == 4) add(s, s + 1, kd ? noun : sym, kd == 4 ? 14341 : kd ? 12000 : 4190, -3, 0);
    }
    int best = 1 << 30, bp = 0;
    for (i = 0; i < nend[n]; i++) { node *q = &N[endat[n][i]]; int x = q->total + mat[q->k + (size_t)nk * bos]; if (x < best) best = x, bp = endat[n][i]; }
    static int path[600]; int m = 0;
    for (i = bp; i > 0; i = N[i].prev) path[m++] = i;
    nparts = m;
    for (i = 0; i < m; i++) part[i] = N[path[i]].ent;
    int k = 0;
    if (seq) { for (i = m - 1; i >= 0; i--) printf("%d ", seq == 2 ? N[path[i]].ent : N[path[i]].k); return 0; }
    for (i = m - 1; i >= 0; i--) {
      node *q = &N[path[i]]; yomi_tok *w = &T[k++];
      memset(w, 0, sizeof *w);
      w->f = flags[q->k]; w->chain = -1; w->s = q->s; w->n = q->e - q->s; w->rule = none;
      if (q->ent >= 0) {
        ent *e = &E[q->ent];
        memcpy(w->pron, e->p, w->np = e->np); w->acc = e->acc; w->rule = rules + 6 * e->rule;
        if (e->type) { form *g = &forms[e->k][q->form]; memcpy(w->pron + w->np, g->p, g->np); w->np += g->np; }
        w->mora = y_morae(w->pron, w->np);
      } else if (q->ent == -4) {
        for (int j = 0; j < w->n; j++) { uint8_t r[6]; memcpy(r, kj[t[q->s + j]][w->n == 1 || (j ? kjmate[t[q->s]] & 1 : kjmate[t[q->s + 1]] & 2) ? 1 : j * 2], 6); if (j) y_join(w, r + 1); memcpy(w->pron + w->np, r + 1, r[0]); w->np += r[0]; }
        w->mora = y_morae(w->pron, w->np); w->acc = w->mora <= 2;
        if (w->n == 2) w->rule = y_pair;
      } else if (q->ent == -3) y_unknown(w, t + q->s, w->n);
      if (show) { fprintf(stdout, "  %d:%d k%d c%d a%d f%x\n", q->s, q->e, q->k, q->cost, w->acc, w->f); }
    }
    { static yomi_tok o[Y_NUMBER]; k = y_numbers(T, k, 600, t, o); }
    y_accent(T, k, t);
    return y_write(T, k, out, 8192, n && t[n - 1] == '?');
}
static int near(int x, int q) { return x >= 0 ? (2 * x + q) / (2 * q) : -((-2 * x + q) / (2 * q)); }   /* Ruby の round と同じ */
/* 語 e を、いくつかの使い方の中で読ませる。答えを続けて out に書く */
static int uses(const ent *e, int f, char *out) {
  static const uint16_t pre[][4] = {{0x3053, 0x306E}, {0}, {0x30C6, 0x30B9, 0x30C8}, {0x305D, 0x3046, 0x3044, 0x3046}, {0x5E02, 0x6C11}, {0}}, post[][3] = {{0x3092}, {0}, {0x306E}, {0x3067, 0x3059}, {0x3092}, {0x5927, 0x4F1A, 0x3092}};   /* この+を、だけ、テスト+の、そういう+です、市民+を、だけ+大会を */
  uint16_t t[64]; int at = 0, bare = 0;
  for (int x = 0; x < 7; x++) {
    int n = 0, j;
    if (x == 6 && !(f & F_SA)) break;
    if (x < 6) for (j = 0; j < 4 && pre[x][j]; j++) t[n++] = pre[x][j];
    memcpy(t + n, e->s, 2 * e->n); n += e->n;
    if (x < 6) for (j = 0; j < 3 && post[x][j]; j++) t[n++] = post[x][j];
    else t[n++] = 0x3057, t[n++] = 0x3066;                       /* して */
    run(t, n, out + at); at += (int)strlen(out + at);
    for (j = 0; j < nparts; j++) bare |= part[j] == -4;
  }
  return bare;                                                     /* 漢字の読みの一覧に頼ったか。前後の語が変わるとくずれやすい */
}
int main(int c, char **v) {
  int fmax = 65535, i, step = 0;
  for (i = 2; i < c; i++) {
    if (!strcmp(v[i], "-f")) fmax = atoi(v[++i]);
    if (!strcmp(v[i], "-o")) y_opt = (uint32_t)strtoul(v[++i], 0, 0);
    if (!strcmp(v[i], "-s")) show = 1;
    if (!strcmp(v[i], "-c")) fbcost = atoi(v[++i]), fbmore = atoi(v[++i]);
    if (!strcmp(v[i], "-j")) {
      FILE *f = fopen(v[++i], "r"); char l[256], a[3][64]; int c, m2; float w; kj = calloc(65536, sizeof *kj);
      while (fgets(l, sizeof l, f)) if (sscanf(l, "%d %*s %63s %f %63s %63s %d", &c, a[1], &w, a[0], a[2], &m2) == 6) for (int y = 0; y < 3; y++) { uint8_t q[24]; int m = y_kana(q, a[y]); kjmate[c] = (uint8_t)m2; if (m > 5) m = 5; kj[c][y][0] = m; memcpy(kj[c][y] + 1, q, m); }
      fclose(f);
    }
    if (!strcmp(v[i], "-p")) prune = v[++i], pmax = atoi(v[++i]);
    if (!strcmp(v[i], "-t")) thin = v[++i];
    if (!strcmp(v[i], "-u")) stay = v[++i];
    if (!strcmp(v[i], "-q")) step = atoi(v[++i]);
    if (!strcmp(v[i], "-b")) seq = 1;
    if (!strcmp(v[i], "-e")) seq = 2;
    if (!strcmp(v[i], "-k")) { FILE *f = fopen(v[++i], "rb"); keep = calloc(1 << 20, 1); fread(keep, 1, 1 << 20, f); fclose(f); }
  }
  FILE *f = fopen(v[1], "rb"); fseek(f, 0, SEEK_END); long z = ftell(f); rewind(f);
  uint8_t *b = malloc(z), *p = b; fread(b, 1, z, f); fclose(f);
  nk = ((uint32_t *)p)[0]; nr = ((uint32_t *)p)[1]; ng = ((uint32_t *)p)[2]; ne = ((uint32_t *)p)[3]; p += 16;
  noun = ((uint32_t *)p)[0]; sym = ((uint32_t *)p)[1]; numk = ((uint32_t *)p)[2]; bos = ((uint32_t *)p)[3]; sahen = ((uint32_t *)p)[4]; p += 20;
  flags = (uint32_t *)p; p += nk * 4; mat = (int16_t *)p; p += (size_t)nk * nk * 2; rules = p; p += nr * 6;
  for (i = 0; i < (int)ng; i++) {
    uint32_t m; memcpy(&m, p, 4); p += 4; forms[i] = malloc(sizeof(form) * m); nform[i] = m;
    for (uint32_t j = 0; j < m; j++) { memcpy(&forms[i][j], p, 20); p += 20; }
  }
  E = malloc(sizeof *E * ne); head = calloc(HN, 4); nextp = calloc(ne + 1, 4);
  /* できあがる辞書と同じ粗さの重さにする */
  if (step) {
    int16_t *m = malloc((size_t)nk * nk * 2);
    for (i = 0; i < (int)(nk * nk); i++) { int x = near(mat[i], 64); m[i] = (int16_t)((x > 127 ? 127 : x < -127 ? -127 : x) * 64); }
    mat = m;
    for (i = 0; i < (int)ng; i++) for (int j = 0; j < nform[i]; j++) { int x = near(forms[i][j].d, 64); forms[i][j].d = (int16_t)((x > 127 ? 127 : x < -128 ? -128 : x) * 64); }
  }
  int kept = 0;
  for (i = 0; i < (int)ne; i++) {
    ent *e = &E[i]; e->n = p[0]; e->type = p[1]; memcpy(&e->k, p + 2, 2); memcpy(&e->cost, p + 4, 2); e->acc = p[6]; e->rule = p[7]; memcpy(&e->freq, p + 8, 2); e->np = p[10]; p += 11;
    e->s = p; p += e->n * 2; e->p = p; p += e->np;
    if (step) { int x = near(e->cost + 2048, step); e->cost = (int16_t)((x < 0 ? 0 : x > 255 ? 255 : x) * step - 2048); }
    if (keep ? !keep[i] : e->freq > fmax) continue;
    kept++;
    uint32_t h = hash(e->s, e->n); nextp[i + 1] = head[h]; head[h] = i + 1;
  }
  fprintf(stderr, "%d 語\n", kept);
  static char line[8192], out[8192], want[1024]; static uint16_t t[512];
  if (prune) {   /* 見込みの高い順の番号の表を読み、それより短い語や漢字の読みで同じ答えが出る語は飛ばして、残す語を選ぶ */
    FILE *g = fopen(prune, "r"); int id, took = 0, seen = 0, onlyacc = 0;
    /* 同じ表記、同じ組で、より軽い別の読みが有る語は、選ばれることが無い */
    static uint8_t dead[1 << 20], multi[1 << 20];
    for (i = 0; i < (int)ne; i++) for (uint32_t x = head[hash(E[i].s, E[i].n)]; x; x = nextp[x]) { ent *a = &E[i], *b = &E[x - 1]; if (a != b && a->n == b->n && !memcmp(a->s, b->s, 2 * a->n) && !b->type && (flags[b->k] & (F_NUM | F_CNT | F_SUF | F_DEP | F_PRON) || (flags[b->k] & 15) != P_NOUN)) multi[i] = 1; if (a != b && a->n == b->n && !memcmp(a->s, b->s, 2 * a->n) && a->type == b->type && a->k == b->k && (b->cost < a->cost || (b->cost == a->cost && b < a))) dead[i] = 1; }
    memset(head, 0, HN * 4);
    while (took < pmax && fscanf(g, "%d", &id) == 1) {
      ent *e = &E[id]; form *b = 0; int n = e->n, oa = 0;
      seen++;
      if (dead[id]) continue;
      memcpy(t + 2, e->s, 2 * n); t[0] = 0x3053; t[1] = 0x306E;               /* この + 語 + を (活用する語は基本形) */
      if (e->type) { for (int j = 0; j < nform[e->k]; j++) if (forms[e->k][j].np && forms[e->k][j].n && (forms[e->k][j].p[0] == 0x4B || !b)) b = &forms[e->k][j]; if (b) { memcpy(t + 2 + n, b->s, 2 * b->n); n += b->n; } }
      else { t[2 + n] = 0x3092; n++; }
      int f = e->type ? 0 : flags[e->k], plain = !e->type && seen > pskip && !multi[id] && ((f & 15) == P_NOUN && !(f & (F_NUM | F_CNT | F_SUF | F_DEP | F_PRON)));
      if (plain) {
        uint32_t h = hash(e->s, e->n), was = head[h]; int same;
        nextp[id + 1] = was; head[h] = id + 1; run(t + (e->type ? 2 : 0), n + (e->type ? 0 : 2), want); head[h] = was;
        run(t + (e->type ? 2 : 0), n + (e->type ? 0 : 2), out);
        same = !strcmp(want, out);
        { char *p, *r = out; for (p = out; *p; p++) if (*p != '/' && *p != '\'') *r++ = *p; *r = 0; r = want; for (p = want; *p; p++) if (*p != '/' && *p != '\'') *r++ = *p; *r = 0; }
        { char own[256]; int k = 0; for (int j = 0; j < e->np; j++) k = y_put(own, k, sizeof own, e->p[j]); own[k] = 0;
          if (same && strstr(want, own)) {            /* する が付く語は、その形でも確かめる */
            if (!(f & F_SA)) continue;
            static char w2[1024], o2[1024];
            t[2 + e->n] = 0x3057; t[3 + e->n] = 0x3066;
            nextp[id + 1] = was; head[h] = id + 1; run(t + 2, e->n + 2, w2); head[h] = was; run(t + 2, e->n + 2, o2);
            if (!strcmp(w2, o2)) continue;
          } }
        if (!same && !strcmp(want, out)) onlyacc++, oa = 1;
      }
      { uint32_t h = hash(e->s, e->n); nextp[id + 1] = head[h]; head[h] = id + 1; took++; printf("%d %d\n", id, oa); }
    }
    fprintf(stderr, "見た %d 残した %d うちアクセントだけの違い %d\n", seen, took, onlyacc);
    return 0;
  }
  if (thin) {   /* 選んだ語 (見込みの低い順) を 1 つずつ抜いて読ませ、どの使い方でも答えの変わらない語を書き出す */
    FILE *g = fopen(thin, "r"); int id, m = 0, *l = malloc(ne * sizeof *l);
    memset(head, 0, HN * 4);
    for (int y = 0; y < 2; y++) {                           /* stay は、抜かない語 */
      if (y && !(g = stay ? fopen(stay, "r") : 0)) break;
      while (fscanf(g, "%d", &id) == 1) { ent *e = &E[id]; uint32_t h = hash(e->s, e->n); nextp[id + 1] = head[h]; head[h] = id + 1; if (!y) l[m++] = id; }
    }
    for (i = 0; i < m; i++) {
      ent *e = &E[l[i]]; int f = e->type ? 0 : flags[e->k]; uint32_t x, *q;
      if (e->type || e->n < 2 || (f & 15) != P_NOUN || f & (F_NUM | F_CNT | F_SUF | F_DEP | F_PRON)) continue;
      for (x = head[hash(e->s, e->n)]; x; x = nextp[x]) { ent *a = &E[x - 1]; int y = flags[a->k]; if (!a->type && a->n == e->n && !memcmp(a->s, e->s, 2 * e->n) && ((y & 15) != P_NOUN || y & (F_NUM | F_CNT | F_SUF | F_DEP | F_PRON))) break; }
      if (x) continue;                                          /* ほかの種類でもある語は、文による */
      uses(e, f, want);
      for (q = &head[hash(e->s, e->n)]; *q != (uint32_t)l[i] + 1; q = &nextp[*q]) {}
      *q = nextp[l[i] + 1];
      if (!uses(e, f, out) && !strcmp(want, out)) printf("%d\n", l[i]); else nextp[l[i] + 1] = *q, *q = l[i] + 1;
    }
    return 0;
  }
  while (fgets(line, sizeof line, stdin)) {
    line[strcspn(line, "\n")] = 0;
    int n = decode(line, t, 400);
    run(t, n, out);
    puts(seq ? "" : out);
  }
}
