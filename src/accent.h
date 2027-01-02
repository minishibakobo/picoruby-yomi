/* 語の列から、句の切り方と下がり目を決めて、rubymiotts の書き方 (片仮名と ' / _) で書き出す。
   句と下がり目の規則は Open JTalk 1.11 (修正 BSD) の njd_set_accent_phrase、njd_set_accent_type を元に、直しを足したもの。
   Copyright (c) 2008-2016 Nagoya Institute of Technology, Department of Computer Science (LICENSES/Open-JTalk.txt) */
#ifndef YOMI_ACCENT_H
#define YOMI_ACCENT_H
#include <stdint.h>
#include <string.h>
enum { P_SYM, P_NOUN, P_VERB, P_ADJ, P_ADV, P_CONJ, P_RENTAI, P_AUX, P_PART, P_PRE, P_INT, P_FILL, P_OTHER };
#define B(n) (1u << (4 + (n)))
enum { F_SUF = B(0), F_DEP = B(1), F_ADVN = B(2), F_NA = B(3), F_SA = B(4), F_SEI = B(5), F_MEI = B(6), F_NUM = B(7), F_CNT = B(8), F_REN = B(9), F_SETU = B(10),
       F_ICHI = B(11), F_SURU = B(12), F_PRON = B(13), F_PROP = B(14), F_FIN = B(15), F_TATE = B(16),
       F_KAN = B(17) /* 辞書に無い漢字 */ };
#undef B
#define YOMI_PRON 48
typedef struct {
  uint32_t f;             /* 品詞の札 */
  uint8_t pron[YOMI_PRON];/* 発音。片仮名の番号 (U+30A0 からの差) */
  uint8_t np, mora, acc;  /* 発音の字の数、拍の数、下がり目 (0 は無し) */
  int8_t chain;           /* 1 前の句に続ける、0 続けない、-1 規則で決める */
  const uint8_t *rule;    /* 結合の規則 6 個 (名詞 動詞 形容詞 助詞 助動詞 その他 の後) */
  uint8_t s, n;           /* 元の文での場所 */
} yomi_tok;

static int y_small(int c) { return c == 0xA1 - 0xA0 || c == 3 || c == 5 || c == 7 || c == 9 || c == 0x43 || c == 0x45 || c == 0x47 || c == 0x4E; }
/* 後ろの イ と合わせて 1 つの重い音になる字: ア段、ウ段、オ段 */
static int y_open(int c) {
  static const char k[] = "\x01\x02\x0B\x0C\x15\x16\x1F\x20\x2A\x2F\x30\x31\x3E\x44\x49\x4F\x05\x06\x0F\x10\x19\x1A\x24\x2C\x35\x36\x37\x40\x46\x4B\x09\x0A\x13\x14\x1D\x1E\x28\x29\x2E\x3B\x3C\x3D\x42\x48\x4D";
  int i;
  for (i = 0; k[i]; i++) if (k[i] == c) return 1;
  return 0;
}
static int y_morae(const uint8_t *p, int n) { int m = 0; while (n--) m += !y_small(*p++); return m; }

#ifndef YOPT
#define YOPT 0xFFFFFFFFu
#endif
#ifdef YOMI_LAB
static uint32_t y_opt = YOPT;  /* 直しを 1 つずつ切って測るため */
#define OPT(i) (y_opt >> (i) & 1)
#else
#define OPT(i) (YOPT >> (i) & 1)
#endif

static int y_pos(const yomi_tok *t) { return t->f & 15; }
static int y_te(const yomi_tok *t) { return (t->f & F_TATE) || (y_pos(t) == P_PART && (t->f & F_SETU) && t->np == 1 && (t->pron[0] == 0x26 || t->pron[0] == 0x27)); }

/* 語 w の表記が、| で並べた s のどれかと同じか (whole が 0 なら、どれかで始まるか) */
static int y_same(const uint16_t *t, const yomi_tok *w, const char *s, int whole) {
  const uint8_t *p = (const uint8_t *)s;
  for (;;) {
    int i = 0;
    while (*p > '|' && i < w->n && t[w->s + i] == ((p[0] & 15) << 12 | (p[1] & 63) << 6 | (p[2] & 63))) i++, p += 3;
    if (*p <= '|' && (!whole || i == w->n)) return 1;
    while (*p > '|') p++;
    if (!*p++) return 0;
  }
}
static int y_is(const uint16_t *t, const yomi_tok *w, const char *s) { return y_same(t, w, s, 1); }
static int y_head(const uint16_t *t, const yomi_tok *w, const char *s) { return y_same(t, w, s, 0); }

/* 同、他、両 などの後の漢字 1 字: 1 つの語にして、始めで下げる (ド'ーホー、タ'イン、リョ'ーケン) */
static int y_same_kind(const yomi_tok *a, const yomi_tok *b, const uint16_t *x) {
  return b->n == 1 && y_pos(b) == P_NOUN && !(b->f & (F_NUM | F_CNT)) && x[b->s] >= 0x4E00 && y_is(x, a, "同|他|両|各|諸|当|某");
}
/* 送り仮名の付いた 2 語で 1 つの名詞で、後の語がこれなら下がらない (乗り + 込み、割り + 切り)。辞書では、どの語も 9 割以上が下がらない */
#define KOMI "込み|合い|出し|付け|替え|合わせ|切り|立て|掛け|上げ|直し|止め|書き|分け|上がり|入れ|売り|合せ|抜き|戻し|換え|死に|越し|読み|逃げ|付き|落ち|下げ"

/* 前の語 a の後に b を続けるか */
static int y_chain(const yomi_tok *t, int i, int n, int acc, const uint16_t *text) {
  const yomi_tok *b = &t[i], *a = b - 1;
  int p = y_pos(a), q = y_pos(b), c = 1;
  if (p == P_ADJ && q == P_NOUN) c = 0;
  if (p == P_NOUN && (a->f & F_NA) && q == P_NOUN) c = 0;
  if (p == P_VERB && (q == P_ADJ || q == P_NOUN)) c = 0;
  if (p == P_ADV || q == P_ADV || p == P_CONJ || q == P_CONJ || p == P_INT || q == P_INT || p == P_RENTAI || q == P_RENTAI) c = 0;
  if ((p == P_NOUN && (a->f & F_ADVN)) || (q == P_NOUN && (b->f & F_ADVN))) c = 0;
  if (q == P_AUX || q == P_PART) c = 1;
  if ((p == P_AUX || p == P_PART) && q != P_AUX && q != P_PART) c = 0;
  if ((a->f & F_SUF) && q == P_NOUN) c = 0;
  if (q == P_ADJ && (b->f & F_DEP)) {
    if ((p == P_VERB || p == P_ADJ) && (a->f & F_REN)) c = 1;
    else if (p == P_PART && y_te(a)) c = 1;
  }
  if (q == P_VERB && (b->f & F_DEP)) {
    if (p == P_VERB && (a->f & F_REN)) c = 1;
    else if (p == P_NOUN && (a->f & F_SA)) c = 1;
  }
  if (p == P_NOUN && (q == P_VERB || q == P_ADJ || (b->f & F_NA))) c = 0;
  if (p == P_SYM || q == P_SYM) c = 0;
  if (q == P_PRE) c = 0;
  if ((a->f & F_SEI) && q == P_NOUN) c = 0;
  if (p == P_NOUN && (b->f & F_MEI)) c = 0;
  if (b->f & F_SUF) c = 1;
  if (OPT(13) && q == P_NOUN && (b->f & F_DEP) && b->mora == 1 && (p == P_VERB || p == P_ADJ || p == P_AUX)) c = 1;   /* 降る + の、ん */
  if (OPT(14) && q == P_AUX && (y_head(text, b, "な|無")) && b->np > 1 && !y_head(text, b, "なら") &&
      ((p == P_PART && !y_te(a)) || (p == P_AUX && y_is(text, a, "で")) || (p == P_ADJ && a->acc))) c = 0;             /* 進展も + ない、わけでは + ない、悪く + ない */
  if (OPT(23) && q == P_PART && p != P_NOUN && i + 1 < n && y_pos(b + 1) == P_AUX && (y_is(text, b, "だけ|ばかり")) && !y_head(text, b + 1, "ま") && acc) c = 0;   /* 食べる + だけだ。いただけません は 1 つの語 */
  if (OPT(23) && q == P_AUX && y_is(text, b, "でしょ") && acc) c = 0;
  if (OPT(15) && p == P_ADJ && q == P_VERB && (acc || !(b->f & F_SURU))) c = 0;                                                  /* 早く + 走る */
  if (OPT(16) && p == P_PRE) {      /* 全、本、約 などは離し、お、新、第 などは続ける (UniDic の P13 と P4) */
    c = y_is(text, a, "第") || !((a->rule[5] >> 4) >= 14 || y_is(text, a, "当|某|元"));
    if (a->mora == 1 || (y_is(text, a, "全") && b->mora <= 3)) c = 1;                                                  /* 全 + 世界 */
  }
  if (q == P_NOUN && y_same_kind(a, b, text)) c = 1;
  return c;
}

/* 平らな句の後なら、続けて読む方がふつうの組 */
static int y_glue(const yomi_tok *a, const yomi_tok *b, const uint16_t *x) {
  int p = y_pos(a), q = y_pos(b);
  if (OPT(0) && q == P_VERB && (b->f & F_DEP) && y_te(a)) return 1;                 /* て + いる、しまう */
  if (OPT(1) && q == P_VERB && (b->f & F_SURU) && p == P_NOUN) return 1;            /* 結婚 + する */
  if (OPT(2) && q == P_NOUN && (b->f & F_DEP) && (p == P_VERB || p == P_AUX)) return 1;  /* する + こと */
  if (OPT(9) && q == P_NOUN && b->acc && (b->f & F_DEP) && (p == P_PART || p == P_RENTAI)) return 1;        /* 結局の + ところ */
  if (OPT(10) && b->acc && (b->f & F_ADVN) && b->mora <= 3 && (p == P_VERB || p == P_AUX || (p == P_PART && a->pron[0] == 0x2E))) return 1;  /* 雨の + とき */
  if (OPT(20) && q == P_VERB && p == P_PART) {
    if (y_is(x, a, "と") && y_head(x, b, "い") && b->mora <= 2 && b->n > 1) return 1;                                   /* 首相と + いう */
    if (y_is(x, a, "に") && ((y_head(x, b, "よ") && b->mora == 2) || y_head(x, b, "つい|向か|対") || y_is(x, b, "とっ"))) return 1;
    if ((y_is(x, a, "で|が|の")) && y_head(x, b, "あ") && b->mora == 2 && b->acc == 1 && !y_head(x, b, "あり")) return 1;   /* 必要が + ある */
  }
  if (OPT(21) && q == P_ADJ && p == P_PART && (y_is(x, a, "が|の")) && (y_head(x, b, "ない|無い"))) return 1;
  return 0;
}

/* 下がり目の有る句の後でも、前の下がり目のまま続ける組 */
static int y_hold(const yomi_tok *a, const yomi_tok *b, const uint16_t *x, int left) {
  if (OPT(17) && y_pos(b) == P_VERB && y_te(a) && (y_is(x, b, "い|いる|き|くる"))) {   /* 立って + いる。後ろに ない や けど が付けば、切る方がふつう */
    const yomi_tok *c = b + 1;
    if (left < 1) return 1;
    if (left > 1 && y_is(x, b, "い") && y_is(x, c, "た") && y_is(x, c + 1, "だけ")) return 0;                                    /* 来て + いただけませんか */
    if (y_pos(c) == P_AUX) return !y_head(x, c, "な");
    return y_pos(c) == P_PART ? !b->acc && y_te(c) : !(y_pos(c) == P_NOUN && (c->f & F_DEP) && c->mora == 1);
  }
  if (OPT(18) && y_pos(b) == P_VERB && y_pos(a) == P_PART && y_is(x, a, "に") && y_head(x, b, "よ") && b->mora == 2 && !b->acc) return 1;   /* 話に + よって */
  if (OPT(19) && y_head(x, b, "べき") && y_pos(a) == P_VERB) return 1;
  return 0;
}

static int y_kana_end(const yomi_tok *w, const uint16_t *x) { return w->n > 1 && w->n < 4 && x[w->s] >= 0x4E00 && x[w->s + w->n - 1] >= 0x3041 && x[w->s + w->n - 1] <= 0x3096; }

/* 名詞として使った動詞 (追い上げ + を、引き分け + の): 4 拍からは下がらず、短い語は元が下がる動詞なら終わりで下がる。
   辞書に名詞としても有る語では、4 拍からの 96% が下がらない */
static void y_named(yomi_tok *t, int top, int i, int size, const uint16_t *x) {
  const yomi_tok *b = &t[i]; int j;
  for (j = top; j < i; j++) if (y_pos(&t[j]) != P_VERB) return;
  if (!(t[i - 1].f & F_REN) || y_te(b) || !(y_pos(b) == P_PART || y_pos(b) == P_AUX) || y_head(x, &t[i - 1], "くださ|下さ|いらっしゃ|らっしゃ|なさ|おっしゃ|ござ")) return;
  if (size > 3 ? y_is(x, b, "を|が|の|は|も|に|で|と|から|まで|へ|です|でし|だ|だっ") : y_is(x, b, "を|が|の")) t[top].acc = size > 3 || !t[top].acc ? 0 : (uint8_t)size;
}

static void y_accent(yomi_tok *t, int n, const uint16_t *text) {
  int i, top = 0, size = 0, lock = 0;
  for (i = 0; i < n; i++) {
    yomi_tok *w = &t[i]; const yomi_tok *c = i + 1 < n ? w + 1 : 0; int q = c ? y_pos(c) : P_SYM;
    if (y_pos(w) == P_VERB && y_is(text, w, "いい") && !(q == P_VERB || (q == P_AUX && !y_head(text, c, "で") && !y_head(text, c, "だ")) || (c && (y_is(text, c, "ながら|に"))) || (q == P_SYM && c))) w->f = P_ADJ, w->acc = 1;   /* いいですね: 言うではなく、良い */
    if (y_pos(w) == P_ADJ && w->acc && w->n > 1 && text[w->s + w->n - 1] == 0x304F && !(c && y_te(c))) {   /* 激しく: ハゲ'シク、早く: ハ'ヤク */
      if (w->acc == w->mora - 1 && w->acc > 1 && w->pron[w->np - 2] == 0x17) w->acc--;
      if (y_is(text, w, "早く|速く|はやく|大きく|うまく")) w->acc = 1;
    }
    if (y_is(text, w, "一番|たくさん|沢山")) w->acc = q == P_PART || q == P_AUX ? w->pron[0] == 4 ? 2 : 3 : 0;   /* 一番高い、たくさん食べる: 平ら */
  }
  for (i = 1; i < n; i++) {
    int p = y_pos(&t[i - 1]);
    if (OPT(22) && t[i].chain < 0 && y_pos(&t[i]) == P_NOUN && (p == P_VERB || p == P_ADJ || p == P_AUX || y_is(text, &t[i - 1], "の"))) {
      if (y_is(text, &t[i], "人") && t[i].mora == 2) t[i].acc = 2;                                                    /* 人は平ら、読む人は ヒト' */
      if ((y_is(text, &t[i], "所|ところ")) && t[i].mora == 3) t[i].acc = 3;
      if (y_is(text, &t[i], "上") && t[i].mora == 2) t[i].acc = 2;
      if (y_is(text, &t[i], "日") && t[i].mora == 1) t[i].acc = 1;
    }
  }
  for (i = 0; i < n; i++) {
    yomi_tok *b = &t[i], *h;
    int was = b->chain;
    if (!i) b->chain = 0;
    else if (OPT(16) && !was && (b->f & F_NUM) && y_is(text, b - 1, "第")) b->chain = 1;
    else if (was < 0) b->chain = y_chain(t, i, n, t[top].acc && t[top].acc < size, text);
    h = &t[top];
    if (!b->chain) lock = 0;
    if (lock && b->chain) {
      if (y_pos(b) == P_AUX && b->np == 1 && b->pron[0] == 6) b->pron[0] = 0x5C;
      size += b->mora; continue; }
    if (i && was < 0 && !b->chain && y_pos(b) != P_SYM && y_pos(b - 1) != P_SYM && h->acc && h->acc < size && y_hold(b - 1, b, text, n - 1 - i)) { b->chain = 1; lock = 1; size += b->mora; continue; }
    if (i && was < 0 && !b->chain && y_pos(b) != P_SYM && y_pos(b - 1) != P_SYM && y_glue(b - 1, b, text)) {
      if (OPT(11) && b->rule && b->rule[P_VERB - 1] >> 4 == 1 && y_pos(b - 1) == P_VERB) { b->chain = 1; goto rule; }   /* 消す + の: 規則の有るもの */
      if (!h->acc || (OPT(27) && h->acc >= size)) { h->acc = b->acc ? size + b->acc : 0; b->chain = 1; size += b->mora; continue; }
    }
    if (!b->chain) { top = i; size = b->mora; continue; }
  rule: {
      if (y_pos(b) == P_AUX && b->np == 1 && (b->pron[0] == 6 || b->pron[0] == 0x5C)) {   /* 行こ + う: 伸ばす音にして、その前で下げる */
        b->pron[0] = 0x5C;
        if (!h->acc || y_pos(b - 1) == P_VERB || b - 1 == h) h->acc = size;
        size += b->mora; continue;
      }
      static const uint8_t cat[] = {5, 0, 1, 2, 5, 5, 5, 4, 3, 5, 5, 5, 5};
      const uint8_t *from = y_pos(b - 1) == P_PRE && b - 1 == h && h->rule[5] >> 4 >= 10 && h->rule[5] >> 4 < 14 ? h->rule : b->rule;           /* お、新 などの前に付く語は、その語の規則で */
      y_named(t, top, i, size, text);
      int r = from ? from[cat[y_pos(b - 1)]] : 0, op = r >> 4, add = r & 15;
      if (add > 7) add -= 16;
      if (b - 1 == h && y_same_kind(h, b, text)) h->acc = 1;
      else if (b - 1 == h && y_pos(h) == P_NOUN && y_pos(b) == P_NOUN && y_kana_end(h, text) && y_kana_end(b, text) && y_is(text, b, KOMI)) h->acc = 0;
      else if (OPT(24) && y_pos(b) == P_PART && b->np == 1 && (b->pron[0] == 0x4F || b->pron[0] == 0x42) && !h->acc && y_pos(b - 1) == P_PART && b - 1 != h &&
          (y_is(text, b - 1, "に|で|と|へ|から") || y_te(b - 1))) h->acc = size;   /* 仕事に + は: シゴトニ'ワ、言って + も: イッテ'モ */
      else if (OPT(25) && y_is(text, b, "の") && y_pos(b) == P_PART && b - 1 == h && y_pos(h) == P_NOUN && h->mora > 1 &&
          (h->acc == h->mora || (h->mora == 3 && h->acc == 2 && (h->pron[h->np - 1] == 0x5C || h->pron[h->np - 1] == 0x53))) &&
          !(h->f & (F_NUM | F_DEP)) && !y_is(text, h, "次") && !y_is(text, h, "一つ")) h->acc = 0;                     /* 橋 + の: ハシノ */
      else if (OPT(28) && !h->acc && y_pos(b - 1) == P_VERB && y_pos(b) == P_PART && y_is(text, b, "が")) h->acc = size;   /* 結ぶ + が: ムスブ'ガ */
      else if (OPT(28) && !h->acc && (y_is(text, b, "だっ|でし") || (y_is(text, b, "です") && y_pos(b - 1) != P_VERB))) h->acc = size + 1;                                        /* 学生 + だった、でした */
      else if (OPT(3) && !h->acc && y_is(text, b, "でしょ")) h->acc = size + 2;                                      /* 行く + でしょう: イクデショ'ー */
      else if (OPT(3) && !h->acc && y_is(text, b, "だ") && y_pos(b) == P_AUX && i + 1 < n && y_pos(b + 1) == P_PART) h->acc = size + 1;   /* 簡単 + だと: カンタンダ'ト */
      else if (OPT(8) && !h->acc && y_is(text, b, "だけ")) h->acc = size + 2;                                          /* それ + だけで: ソレダケ'デ */
      else if (OPT(29) && b->mora == 2 && b->acc == 2 && b - 1 == h && y_is(text, h, "お")) h->acc = 2;                /* お + 風呂: オフ'ロ */
      else if (OPT(29) && !b->acc && y_pos(b - 1) == P_PRE && b - 1 == h && h->mora == 1 && (y_is(text, h, "お|ご|御"))) h->acc = 0;   /* お + 名前 */
      else if (OPT(30) && y_pos(b) == P_PART && y_pos(b - 1) == P_VERB && (y_is(text, b, "に|を"))) {}   /* 飲む + には: ノ'ムニワ */
      else if (OPT(26) && y_pos(b) == P_VERB && (b->f & F_DEP) && y_pos(b - 1) == P_VERB) {                          /* 書き + 始める: 1 つの動詞として */
        h->acc = b->acc ? size + b->acc : size + b->mora - !((b->f & F_ICHI) && b->pron[b->np - 1] != 0x4B);
      }
      else if (OPT(4) && y_is(text, b, "れ") && i + 1 < n && y_is(text, b + 1, "ば")) {}                              /* 食べ + れば: タベ'レバ */
      else if (OPT(4) && y_pos(b) == P_VERB && (b->f & F_SUF) && (b->f & F_ICHI)) {      /* れる、られる、せる: 1 つの動詞として */
        if (h->acc) h->acc = size + b->mora - (b->np && b->pron[b->np - 1] == 0x4B);
      } else if (OPT(5) && y_te(b) && (b - 1)->f & F_ICHI && (b - 1)->f & F_REN && h->acc == size && size > 1) h->acc--;  /* 食べ + た */
      else if (OPT(12) && y_pos(b) == P_AUX && !h->acc && b->np >= 2 && b->pron[0] == 0x2A && (b->pron[1] == 0x0B || b->pron[1] == 0x11 || b->pron[1] == 0x0F ||
               (b->pron[1] == 4 && i + 1 < n && (y_pos(b + 1) == P_PART || y_pos(b + 1) == P_AUX)))) h->acc = size + 1;   /* 行か + なかった、なければ、ないと */
      else { switch (op) {
        case 1: if (!h->acc) h->acc = size + add; break;
        case 2: if (h->acc) h->acc = size + add; break;
        case 3: h->acc = size + add; break;
        case 4: h->acc = 0; break;
        case 5: h->acc = size + b->acc; break;
        case 6: h->acc = size + 1; break;
        case 7: h->acc = size; break;
        case 8: h->acc = 0; break;
        case 10: h->acc = b->acc ? size + b->acc : 0; break;
        case 11: h->acc = size + (b->acc ? b->acc : 1); break;
        case 12: h->acc = 0; break;
        case 13: if (b->acc) h->acc = size + b->acc; break;
      } }
    }
    size += b->mora;
  }
  /* 何も、どこにも: 下がらない */
  if (OPT(31)) for (i = 0; i + 1 < n; i++) {
    int j = i + 1;
    if (t[i].chain || !(y_is(text, &t[i], "何|なに|誰|だれ|どこ|どちら")) || y_pos(&t[i + 1]) != P_PART) continue;
    if (j + 1 < n && t[j].np && t[j].mora == 1 && t[j + 1].chain && y_pos(&t[j + 1]) == P_PART) j++;
    if (y_is(text, &t[j], "も|でも|とも")) t[i].acc = 0;
  }
  /* 下がり目は、ン ッ ー には置けない。1 つ前へ */
  if (OPT(7)) for (i = 0; i < n; i = top) {
    int m = 0, j, k;
    top = i + 1;
    while (top < n && t[top].chain) top++;
    if (t[i].acc > 1) for (j = i; j < top; j++) for (k = 0; k < t[j].np; k++) {
      int c = t[j].pron[k];
      if (y_small(c) || ++m != t[i].acc) continue;
      if (c == 0x53 || c == 0x23 || c == 0x5C || (c == 4 && k && k + 1 == t[j].np && j + 1 < top && t[j].n > 1 && y_pos(&t[j + 1]) == P_NOUN && text[t[j].s + t[j].n - 1] >= 0x4E00 && y_open(t[j].pron[k - 1]))) t[i].acc--;   /* 経済 + 学: ケーザ'イガク */
      j = top; break;
    }
  }
}

static int y_put(char *o, int at, int max, int c) {
  c += 0x30A0;
  if (at + 4 > max) return at;
  o[at++] = (char)(0xE0 | c >> 12); o[at++] = (char)(0x80 | (c >> 6 & 63)); o[at++] = (char)(0x80 | (c & 63));
  return at;
}

/* 小さい字 c を、前の字 b に付けて 1 拍で読めるか */
static int y_joins(int b, int c) {
  int yoon = c == 0x43 || c == 0x45 || c == 0x47;                                         /* ャ ュ ョ */
  switch (b) {
    case 0x0D: case 0x0E: case 0x17: case 0x18: case 0x21: case 0x2B: case 0x32: case 0x33: case 0x34: case 0x3F: case 0x4A:
      return yoon || c == 7;                                                              /* キ ギ シ ジ チ ニ ヒ ビ ピ ミ リ */
    case 0x04: return c == 7;                                                             /* イェ */
    case 0x35: return c == 0x45 || c == 1 || c == 3 || c == 7 || c == 9;                  /* フ */
    case 0x06: return c == 3 || c == 7 || c == 9;                                         /* ウ */
    case 0x0F: case 0x10: return c == 1 || c == 3 || c == 7 || c == 9 || c == 0x4E;       /* ク グ */
    case 0x24: case 0x54: return c == 1 || c == 3 || c == 7 || c == 9;                    /* ツ ヴ */
    case 0x19: case 0x1A: return c == 3;                                                  /* スィ ズィ */
    case 0x26: case 0x27: return c == 3 || c == 0x45;                                     /* ティ テュ ディ デュ */
    case 0x28: case 0x29: return c == 5;                                                  /* トゥ ドゥ */
  }
  return 0;
}

/* 書き出す。声の側が読める字の組だけを使う。返り値は書いたバイト数 */
static int y_write(yomi_tok *t, int n, char *o, int max, int ask) {
  int i, j, at = 0, m = 0, acc = 0, gap = 1, was = 0;
  /* 伸ばす音や小さい字で始まる語は、前の語と離さない */
  for (i = 1; i < n; i++) if (t[i].np && t[i - 1].np && (y_small(t[i].pron[0]) || t[i].pron[0] == 0x5C)) t[i].chain = 1;
  for (i = 0; i < n; i++) {
    if (y_pos(&t[i]) == P_SYM && !t[i].np) { if (!gap && at < max - 1) o[at++] = '_'; gap = 1; continue; }
    if (!t[i].np) continue;
    if (!t[i].chain || gap) {
      if (!gap && at < max - 1) o[at++] = '/';
      m = 0; acc = t[i].acc; was = 0;
    }
    for (j = 0; j < t[i].np; j++) {
      int c = t[i].pron[j], after = j + 1 < t[i].np ? t[i].pron[j + 1] : i + 1 < n && t[i + 1].np && t[i + 1].chain ? t[i + 1].pron[0] : 0;
      if (!y_small(c)) { if (acc && m == acc && was && at < max - 1) o[at++] = '\''; m++; }
      if (c == 0x5C && !was) continue;                                                    /* 前に何も無い ー */
      if (c == 0x26 && (after == 0x43 || after == 0x47)) c = 0x21;                        /* テャ テョ: チャ チョ */
      if (c == 0x27 && (after == 0x43 || after == 0x47)) c = 0x18;                        /* デャ デョ: ジャ ジョ */
      if (c == 0x55) c = 0x0B; else if (c == 0x56) c = 0x11; else if (c >= 0x57 && c <= 0x5A) c -= 8;   /* ヵ ヶ、ワ行に点 */
      if (c == 0x4E && (was == 0x0F || was == 0x10)) c = 1;                               /* クヮ グヮ: クァ グァ */
      if (y_small(c) && !y_joins(was, c)) c++;                                            /* 読めない組: 大きい字 */
      at = y_put(o, at, max, c);
      was = c; gap = 0;
    }
    /* 句の最後の拍が下がり目なら、句の終わりに付ける */
    if (acc && m == acc && was) {
      int k = i + 1;
      while (k < n && !t[k].np && y_pos(&t[k]) != P_SYM) k++;
      if (k == n || !t[k].chain || y_pos(&t[k]) == P_SYM) { if (at < max - 1) o[at++] = '\''; }
    }
  }
  if (at && o[at - 1] == '_') at--;
  if (at + 4 < max) { memcpy(o + at, ask ? "？" : "。", 3); at += 3; }
  o[at] = 0;
  return at;
}
#endif
