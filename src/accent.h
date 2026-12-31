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
static int y_morae(const uint8_t *p, int n) { int m = 0; while (n--) m += !y_small(*p++); return m; }

#ifndef YOPT
#define YOPT 0xFFFFFEF7u
#endif
#ifdef YOMI_LAB
static uint32_t y_opt = YOPT;  /* 直しを 1 つずつ切って測るため */
#define OPT(i) (y_opt >> (i) & 1)
#else
#define OPT(i) (YOPT >> (i) & 1)
#endif

static int y_pos(const yomi_tok *t) { return t->f & 15; }
static int y_te(const yomi_tok *t) { return (t->f & F_TATE) || (y_pos(t) == P_PART && (t->f & F_SETU) && t->np == 1 && (t->pron[0] == 0x26 || t->pron[0] == 0x27)); }

/* 前の語 a の後に b を続けるか */
static int y_chain(const yomi_tok *t, int i, const uint16_t *text) {
  const yomi_tok *b = &t[i], *a = b - 1;
  int p = y_pos(a), q = y_pos(b), c = 1;
  (void)text;
  if (p == P_ADJ && q == P_NOUN) c = 0;
  if (p == P_NOUN && (a->f & F_NA) && q == P_NOUN) c = 0;
  if (p == P_VERB && (q == P_ADJ || q == P_NOUN)) c = 0;
  if (p == P_ADV || q == P_ADV || p == P_CONJ || q == P_CONJ || p == P_RENTAI || q == P_RENTAI) c = 0;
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
  return c;
}

/* 平らな句の後なら、続けて読む方がふつうの組 */
static int y_glue(const yomi_tok *a, const yomi_tok *b) {
  int p = y_pos(a), q = y_pos(b);
  if (OPT(0) && q == P_VERB && (b->f & F_DEP) && y_te(a)) return 1;                 /* て + いる、しまう */
  if (OPT(1) && q == P_VERB && (b->f & F_SURU) && p == P_NOUN) return 1;            /* 結婚 + する */
  if (OPT(2) && q == P_NOUN && (b->f & F_DEP) && (p == P_VERB || p == P_AUX)) return 1;  /* する + こと */
  if (OPT(8) && q == P_VERB && b->acc && b->mora <= 2 && p == P_PART && !(a->f & F_SETU)) return 1;                  /* 必要が + ある、友達に + なる */
  if (OPT(9) && q == P_NOUN && b->acc && (b->f & F_DEP) && (p == P_PART || p == P_RENTAI)) return 1;        /* 結局の + ところ */
  if (OPT(10) && b->acc && (b->f & F_ADVN) && b->mora <= 3 && (p == P_VERB || p == P_AUX || (p == P_PART && a->pron[0] == 0x2E))) return 1;  /* 雨の + とき */
  return 0;
}

static void y_accent(yomi_tok *t, int n, const uint16_t *text) {
  int i, top = 0, size = 0;
  for (i = 0; i < n; i++) {
    yomi_tok *b = &t[i], *h;
    int was = b->chain;
    if (!i) b->chain = 0;
    else if (was < 0) b->chain = y_chain(t, i, text);
    h = &t[top];
    if (i && was < 0 && !b->chain && y_pos(b) != P_SYM && y_pos(b - 1) != P_SYM && y_glue(b - 1, b)) {
      if (OPT(11) && b->rule && b->rule[P_VERB - 1] >> 4 == 1 && y_pos(b - 1) == P_VERB) { b->chain = 1; goto rule; }   /* 消す + の: 規則の有るもの */
      if (!h->acc) { h->acc = b->acc ? size + b->acc : 0; b->chain = 1; size += b->mora; continue; }
      if (OPT(3) && b->mora <= 2 && !b->acc) { b->chain = 1; size += b->mora; continue; }
    }
    if (!b->chain) { top = i; size = b->mora; continue; }
  rule: {
      if (y_pos(b) == P_AUX && b->np == 1 && (b->pron[0] == 6 || b->pron[0] == 0x5C)) {   /* 行こ + う: 伸ばす音にして、その前で下げる */
        b->pron[0] = 0x5C;
        if (!h->acc || y_pos(b - 1) == P_VERB) h->acc = size;
        size += b->mora; continue;
      }
      static const uint8_t cat[] = {5, 0, 1, 2, 5, 5, 5, 4, 3, 5, 5, 5, 5};
      int r = b->rule ? b->rule[cat[y_pos(b - 1)]] : 0, op = r >> 4, add = r & 15;
      if (add > 7) add -= 16;
      if (OPT(4) && y_pos(b) == P_VERB && (b->f & F_SUF) && (b->f & F_ICHI)) {      /* れる、られる、せる: 1 つの動詞として */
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
  /* 下がり目は、ン ッ ー には置けない。1 つ前へ */
  if (OPT(7)) for (i = 0; i < n; i = top) {
    int m = 0, j, k;
    top = i + 1;
    while (top < n && t[top].chain) top++;
    if (t[i].acc > 1) for (j = i; j < top; j++) for (k = 0; k < t[j].np; k++) {
      int c = t[j].pron[k];
      if (!y_small(c) && ++m == t[i].acc && (c == 0x53 || c == 0x23 || c == 0x5C)) { t[i].acc--; j = top; break; }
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
