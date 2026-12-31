/* ふつうの日本語の文 (UTF-8) を、アクセント付きの片仮名の読みに直す。malloc も標準入出力も使わない。
   使い方: yomi.c を一緒にコンパイルし、dic/ の辞書をどちらか 1 つ、ROM かメモリに置く。

     static yomi_dic d; static uint32_t work[YOMI_WORDS]; static char kana[1024];
     yomi_open(&d, dic, dic_size);                                   最初に 1 回
     yomi_read(&d, work, "今日はいい天気ですね。", kana, sizeof kana);     キョ'ーワ/イ'イ/テ'ンキデスネ。

   長い文章は、yomi_next で 1 文ずつ取り出すと、出力の置き場が要らない。

     const char *p = text, *kana;
     while ((kana = yomi_next(&d, work, &p))) 声に渡す(kana);

   使う RAM は work と、呼び出し中のスタック (約 1 KB) だけ。work は呼び出しの間だけ使うので、ほかと使い回せる。
   2 つのタスクから同時に使うなら、work を別々に用意する。d と辞書は一緒に使える。 */
#ifndef YOMI_H
#define YOMI_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* 作業場の大きさ。RAM を減らしたい時は、コンパイラーに -DYOMI_NODES=320 -DYOMI_TOKENS=48 のように渡す (約 9 KB になる)。
   小さくしても文は欠けないが、作業場に入り切らない文を短く分けて読むので、分けた所の読みやアクセントが変わることがある。
   yomi.c をコンパイルする時と、この yomi.h を include する時で、同じ値にする。 */
#ifndef YOMI_CHARS
#define YOMI_CHARS 96    /* 1 度に調べる字の数 */
#endif
#ifndef YOMI_MORAS
#define YOMI_MORAS 116   /* 1 度に返す読みの、休みも入れた音の数。小さな音声合成が 1 度に受け取れる長さに合わせた */
#endif
#ifndef YOMI_NODES
#define YOMI_NODES 640   /* 言葉の候補の数。1 つ 16 バイト */
#endif
#ifndef YOMI_TOKENS
#define YOMI_TOKENS 72   /* 1 度に作る言葉の数。1 つ 64 バイト */
#endif
#define YOMI_WORK (YOMI_CHARS * 6 + YOMI_NODES * 16 + YOMI_TOKENS * (56 + 2 * sizeof(void *)) + 64)   /* work の大きさ (バイト) */
#define YOMI_WORDS ((YOMI_WORK + 7) / 8 * 2)                                                       /* 同じ大きさを uint32_t の数で */

typedef struct { const uint8_t *p[20]; uint32_t n[16]; } yomi_dic;

/* 辞書を開く。成功なら 0。辞書でないか、古い版なら -1、後ろが欠けていれば -2。中身が化けているかまでは調べず、
   化けた辞書を読ませると辞書の外を読むことがある。通信で受け取った辞書は、受け取った側でハッシュなどを確かめてから渡す。
   dic は写さないので、使う間は置いたままにする */
int yomi_open(yomi_dic *d, const void *dic, uint32_t size);

/* *text から 1 文読み、*text をその後ろへ進める。返すのは work の中にある読みで、次に呼ぶまで使える。
   もう読む物が無ければ NULL。空の文や、記号と絵文字だけの文も、読む物が無いので NULL になる。
   YOMI_CHARS より長い文と、読みが YOMI_MORAS より長くなる文は、読点の後か、言葉の切れ目らしい所で分けて、2 回以上で返す (分けた読みの終わりにも 。 が付く)。
   壊れた UTF-8 の字と、読み方の決まっていない記号は読まない。文の途中なら短い休み (_) になる。 */
const char *yomi_next(const yomi_dic *d, void *work, const char **text);

/* text の全部を読み、out に書く。返り値は書いたバイト数。max に入り切らない文からは書かない */
int yomi_read(const yomi_dic *d, void *work, const char *text, char *out, int max);

#ifdef __cplusplus
}
#endif
#endif
