/* ブラウザ用。dic() に辞書を置いて open(大きさ) を 1 回呼び、text() に文を UTF-8 で置いて start() を呼ぶ。
   あとは next() のたびに、1 文の読みの場所が返る (終わりは 0)。コンパイル済みの物が yomi.wasm */
#include <stdint.h>
#include <string.h>
#include "../../src/yomi.c"
#define OUT __attribute__((visibility("default")))
static uint8_t file[1 << 20];
static uint32_t work[YOMI_WORDS];
static char words[1 << 16];
static const char *at;
static yomi_dic d;
OUT uint8_t *dic(void) { return file; }
OUT char *text(void) { return words; }
OUT int open(int n) { return n <= (int)sizeof file && !yomi_open(&d, file, (uint32_t)n); }
OUT void start(void) { at = words; }
OUT const char *next(void) { return yomi_next(&d, work, &at); }
