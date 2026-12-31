/* 標準入力の 1 行ずつを読みにする。コンパイル: cc -O2 -o yomi examples/yomi.c   使い方: ./yomi dic/yomi-l.dic < 文 */
#include <stdio.h>
#include <stdlib.h>
#include "../src/yomi.c"

int main(int argc, char **argv) {
  static uint32_t work[YOMI_WORDS]; static char line[1 << 16];
  yomi_dic d; long size; void *dic; FILE *f = argc == 2 ? fopen(argv[1], "rb") : NULL;
  if (!f) { fprintf(stderr, "使い方: yomi 辞書 < 文\n"); return 1; }
  fseek(f, 0, SEEK_END); size = ftell(f); rewind(f);
  dic = malloc(size > 0 ? (size_t)size : 1);
  if (!dic || fread(dic, 1, (size_t)size, f) != (size_t)size || yomi_open(&d, dic, (uint32_t)size)) { fprintf(stderr, "辞書を開けません: %s\n", argv[1]); return 1; }
  fclose(f);
  while (fgets(line, sizeof line, stdin)) {
    const char *p = line, *kana;
    while ((kana = yomi_next(&d, work, &p))) fputs(kana, stdout);
    putchar('\n');
  }
  free(dic);
  return 0;
}
