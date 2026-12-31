/* PicoRuby のクラス Yomi。計算は yomi.c、辞書は dic/ をそのまま使う。PicoRuby の外でコンパイルすると空になる。
   辞書は ROM に置いたまま読む。小さい方の辞書にする時は、ビルドの設定で YOMI_SMALL を定義する */
#if defined(PICORB_VM_MRUBY) || defined(PICORB_VM_MRUBYC)
#include "yomi.h"
#ifdef YOMI_SMALL
#include "yomi-s.h"
#else
#include "yomi-l.h"
#endif

typedef struct {
  yomi_dic dic;
  uint32_t work[YOMI_WORDS];
} yomi_reader;

#define YOMI_BROKEN "dictionary is broken"

#if defined(PICORB_VM_MRUBY)

#include "mruby/yomi.c"

#elif defined(PICORB_VM_MRUBYC)

#include "mrubyc/yomi.c"

#endif
#endif
