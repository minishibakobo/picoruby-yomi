/* 文脈 id (1377 個) を K 個の組にまとめる。札が同じ id どうしだけをまとめ、よく使う並びの重さがなるべく変わらないようにする。
   使い方: cluster ids.tsv matrix.bin 並びの記録 K 出力.tsv  (出力.tsv.mat に K x K の表)
   並びの記録: 1 行に 1 文、id を空白で区切る */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
enum { M = 1400 };
static int n, K; static short *mat; static unsigned fl[M]; static double w[M]; static int cl[M]; static double bi[M][2];
static float cen[M][2 * M]; static int grp[M];
static double W;
static inline int at(int i, int j) { return j < n ? mat[i + n * j] : mat[(j - n) + n * i]; }   /* 前半は右隣、後半は左隣 */
static double dist(int i, int c, double *b) {
  double s[2] = {0, 0}, q[2] = {0, 0};
  for (int h = 0; h < 2; h++) { for (int j = 0; j < n; j++) { double d = at(i, j + h * n) - cen[c][j + h * n]; s[h] += w[j] * d; q[h] += w[j] * d * d; } s[h] /= W; q[h] -= s[h] * s[h] * W; if (b) b[h] = s[h]; }
  return q[0] + q[1];
}
static void center(int c) {
  double t = 0; static double a[2 * M]; memset(a, 0, sizeof a);
  for (int i = 0; i < n; i++) if (cl[i] == c) { t += w[i]; for (int j = 0; j < 2 * n; j++) a[j] += w[i] * (at(i, j) - bi[i][j >= n]); }
  for (int j = 0; j < 2 * n; j++) cen[c][j] = (float)(a[j] / t);
}
int main(int c, char **v) {
  FILE *f = fopen(v[2], "rb"); unsigned short h[2]; fread(h, 2, 2, f); n = h[0]; mat = malloc(2 * n * n); fread(mat, 2, n * n, f); fclose(f);
  f = fopen(v[1], "r"); char l[1024]; while (fgets(l, sizeof l, f)) { int i; unsigned x; if (sscanf(l, "%d %u", &i, &x) == 2 && i < n) fl[i] = x; } fclose(f);
  for (int i = 0; i < n; i++) w[i] = 0.3;
  f = fopen(v[3], "r"); int x; while (fscanf(f, "%d", &x) == 1) w[x] += 1; fclose(f);
  K = atoi(v[4]); for (int i = 0; i < n; i++) W += w[i];
  int k = 0;
  for (int i = 0; i < n; i++) { int j; for (j = 0; j < i; j++) if (fl[j] == fl[i]) break; cl[i] = j < i ? cl[j] : k++; }
  fprintf(stderr, "札の種類 %d\n", k);
  for (int i = 0; i < k; i++) center(i);
  static double err[M];
  for (int i = 0; i < k; i++) { err[i] = 0; for (int j = 0; j < n; j++) if (cl[j] == i) err[i] += w[j] * dist(j, i, bi[j]); }
  while (k < K) {
    int b = 0; for (int i = 1; i < k; i++) if (err[i] > err[b]) b = i;
    if (err[b] <= 0) break;
    int far = -1; double fd = -1;
    for (int j = 0; j < n; j++) if (cl[j] == b) { double d = w[j] * dist(j, b, 0); if (d > fd) fd = d, far = j; }
    int nw = k++; for (int j = 0; j < 2 * n; j++) cen[nw][j] = at(far, j);
    cl[far] = nw; bi[far][0] = bi[far][1] = 0;
    for (int it = 0; it < 6; it++) {
      int moved = 0;
      for (int j = 0; j < n; j++) if (cl[j] == b || cl[j] == nw) { double p[2], q[2]; int t = dist(j, b, p) <= dist(j, nw, q) ? b : nw; memcpy(bi[j], t == b ? p : q, 16); if (t != cl[j]) cl[j] = t, moved++; }
      int cb = 0, cn = 0; for (int j = 0; j < n; j++) cb += cl[j] == b, cn += cl[j] == nw;
      if (!cb || !cn) break;
      center(b); center(nw); if (!moved && it) break;
    }
    err[b] = err[nw] = 0; for (int j = 0; j < n; j++) if (cl[j] == b || cl[j] == nw) err[cl[j]] += w[j] * dist(j, cl[j], bi[j]);
  }
  double E = 0; for (int i = 0; i < k; i++) E += err[i];
  fprintf(stderr, "組 %d, 重さのずれの平均 %.0f\n", k, sqrt(E / W / W / 2));
  f = fopen(v[5], "w"); for (int i = 0; i < n; i++) fprintf(f, "%d\t%d\t%.0f\n", i, cl[i], bi[i][0] + bi[i][1]); fclose(f);
  strcat(strcpy(l, v[5]), ".mat"); f = fopen(l, "wb");
  double *s = calloc(k * k, 8), *t = calloc(k * k, 8);
  for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) { double q = w[i] * w[j]; int z = cl[i] + k * cl[j]; s[z] += q * (mat[i + n * j] - bi[i][0] - bi[j][1]); t[z] += q; }
  for (int i = 0; i < k * k; i++) { double q = s[i] / t[i]; short o = (short)(q > 32000 ? 32000 : q < -32000 ? -32000 : q); fwrite(&o, 2, 1, f); }
  fclose(f); (void)grp; (void)c;
}
