/* 辞書を、C のコードに include する形 (定数の配列 yomi_data) に変える。
   コンパイル: cc -o rom examples/rom.c   使い方: ./rom < dic/yomi-s.dic > yomi-s.h */
#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main(void) {
  int c, n = 0;
#ifdef _WIN32
  _setmode(0, _O_BINARY);
#endif
  puts("/* yomi の辞書。元にした物の著作権表示は dic/NOTICE */\n#include <stdint.h>\nstatic const uint8_t yomi_data[] = {");
  while ((c = getchar()) != EOF) printf("%d,%s", c, ++n % 32 ? "" : "\n");
  puts("\n};");
  return 0;
}
