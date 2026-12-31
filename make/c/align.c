/* 表記の 1 字ごとに、発音のどこを受け持つかを EM で割り当てる。
   使い方: align < "表記 タブ 発音" の行 > "表記 タブ 区切った発音 (| で区切る)"。readings.tsv に 字 読み 回数 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
enum { L = 32, R = 5, H = 1 << 22 };
typedef struct { unsigned long long k; double c, p; } slot;
static slot *T;
static slot *get(unsigned long long k) { unsigned h = (unsigned)((k * 0x9E3779B97F4A7C15ull) >> 42); while (T[h].k && T[h].k != k) h = (h + 1) & (H - 1); if (!T[h].k) T[h].k = k; return &T[h]; }
static double look(unsigned long long k) { unsigned h = (unsigned)((k * 0x9E3779B97F4A7C15ull) >> 42); while (T[h].k && T[h].k != k) h = (h + 1) & (H - 1); return T[h].p; }
typedef struct { unsigned char n, m; unsigned short s[L]; unsigned char p[L + 16]; } word;
static int dec(const char *q, unsigned short *o, int max) { int n = 0; const unsigned char *p = (const unsigned char *)q; while (*p && *p != '\t' && *p != '\n') { int c = *p++; if (c >= 0xE0) { c = (c & 15) << 12 | (p[0] & 63) << 6 | (p[1] & 63); p += 2; } else if (c >= 0xC0) { c = (c & 31) << 6 | (p[0] & 63); p++; } if (n < max) o[n] = (unsigned short)c; n++; } return n; }
static int kana(int c) { return c >= 0x3041 && c <= 0x3096 ? c - 0x3040 : c >= 0x30A1 && c <= 0x30FC ? c - 0x30A0 : 0; }
static double pri(int c, const unsigned char *p, int n) {
  int k = kana(c);
  if (k) { if (n == 1) return p[0] == k ? 1 : p[0] == 0x5C || (k == 0x2F && p[0] == 0x4F) || (k == 0x38 && p[0] == 8) || (k == 0x52 && p[0] == 0x0A) ? 0.05 : 1e-5; return n == 0 ? 1e-6 : 1e-9; }
  if (c < 0x3000) return n <= 5 ? 0.01 : 0;
  { static const double len[] = {1e-5, 0.03, 0.1, 0.03, 0.005, 0.0005}; double r = len[n]; int f = n ? p[0] : 0;
    if (f == 1 || f == 3 || f == 5 || f == 7 || f == 9 || f == 0x43 || f == 0x45 || f == 0x47 || f == 0x5C || f == 0x53) r *= 0.001; if (n && f == 0x23) r *= 0.001; return r; }
}
static unsigned long long key(int c, const unsigned char *p, int n) { unsigned long long k = (unsigned)c; int i; for (i = 0; i < n; i++) k = k << 7 | p[i]; return k << 3 | (unsigned)n; }
int main(void) {
  static char l[4096]; word *W = 0; int nw = 0, cap = 0; T = calloc(H, sizeof *T);
  while (fgets(l, sizeof l, stdin)) {
    char *t = strchr(l, '\t'); unsigned short q[64]; word w; int i;
    if (!t) continue;
    w.n = (unsigned char)dec(l, w.s, L); i = dec(t + 1, q, 48); if (w.n > L || i > 44) { fprintf(stderr, "長い\n"); w.n = 0; }
    w.m = (unsigned char)i; for (i = 0; i < w.m; i++) w.p[i] = (unsigned char)(q[i] - 0x30A0);
    if (nw == cap) W = realloc(W, sizeof *W * (cap = cap ? cap * 2 : 1 << 16)); W[nw++] = w;
  }
  for (int it = 0; it < 7; it++) {
    int last = it == 6;
    for (int x = 0; x < nw; x++) {
      word *w = &W[x]; static double a[L + 1][64], b[L + 1][64]; static unsigned char bk[L + 1][64]; int n = w->n, m = w->m;
      for (int i = 0; i <= n; i++) for (int j = 0; j <= m; j++) a[i][j] = b[i][j] = 0;
      a[0][0] = 1; b[n][m] = 1;
      static double e[L][64][R + 1];
      for (int i = 0; i < n; i++) for (int j = 0; j <= m; j++) for (int r = 0; r <= R && j + r <= m; r++) {
        double q = pri(w->s[i], w->p + j, r); if (it) { q = look(key(w->s[i], w->p + j, r)) + 1e-4 * q; } e[i][j][r] = q;
      }
      for (int i = 0; i < n; i++) for (int j = 0; j <= m; j++) if (a[i][j] > 0) for (int r = 0; r <= R && j + r <= m; r++) {
        double q = a[i][j] * e[i][j][r]; if (last) { if (q > a[i + 1][j + r]) a[i + 1][j + r] = q, bk[i + 1][j + r] = (unsigned char)r; } else a[i + 1][j + r] += q; }
      if (last) {
        int j = m, cut[L + 1]; cut[n] = m; for (int i = n; i > 0; i--) { j -= bk[i][j]; cut[i - 1] = j; }
        for (int i = 0; i < n; i++) { int c = w->s[i]; (void)c; get(key(w->s[i], w->p + cut[i], cut[i + 1] - cut[i]))->c += 1; }
        for (int i = 0; i < n; i++) { int c = w->s[i]; if (c < 0x80) putchar(c); else if (c < 0x800) printf("%c%c", 0xC0 | c >> 6, 0x80 | (c & 63)); else printf("%c%c%c", 0xE0 | c >> 12, 0x80 | (c >> 6 & 63), 0x80 | (c & 63)); }
        putchar('\t');
        for (int i = 0; i < n; i++) { if (i) putchar('|'); for (j = cut[i]; j < cut[i + 1]; j++) { int c = w->p[j] + 0x30A0; printf("%c%c%c", 0xE0 | c >> 12, 0x80 | (c >> 6 & 63), 0x80 | (c & 63)); } }
        putchar('\n'); continue;
      }
      for (int i = n - 1; i >= 0; i--) for (int j = 0; j <= m; j++) for (int r = 0; r <= R && j + r <= m; r++) b[i][j] += e[i][j][r] * b[i + 1][j + r];
      double z = a[n][m]; if (z <= 0) continue;
      for (int i = 0; i < n; i++) for (int j = 0; j <= m; j++) if (a[i][j] > 0) for (int r = 0; r <= R && j + r <= m; r++) { double q = a[i][j] * e[i][j][r] * b[i + 1][j + r] / z; if (q > 0.02) get(key(w->s[i], w->p + j, r))->c += q; }
    }
    if (!last) { static double s[65536]; memset(s, 0, sizeof s); for (int i = 0; i < H; i++) if (T[i].k) s[T[i].k >> 3 >> 7 * (T[i].k & 7) & 65535] += T[i].c; for (int i = 0; i < H; i++) if (T[i].k) { double q = s[T[i].k >> 3 >> 7 * (T[i].k & 7) & 65535]; T[i].p = q > 0 ? T[i].c / (q + 1) : 0; T[i].c = 0; } }
  }
}
