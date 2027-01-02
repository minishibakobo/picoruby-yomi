/* 数字と漢数字の読み、数え方の音の変わり方、辞書に無い語の読み。
   変わり方の表は Open JTalk 1.11 (修正 BSD) の njd_set_digit を、数え方の最初の音で決まる形に書き直したもの。
   Copyright (c) 2008-2016 Nagoya Institute of Technology, Department of Computer Science (LICENSES/Open-JTalk.txt) */
#ifndef YOMI_NUMBER_H
#define YOMI_NUMBER_H
#include "accent.h"
enum { Y_MINUS = 0x2796, Y_PLUS = 0x2795 };   /* 読む符号 */

/* "片仮名" (UTF-8) を番号の列に */
static int y_kana(uint8_t *o, const char *s) {
  int n = 0; const uint8_t *p = (const uint8_t *)s;
  for (; *p; p += 3) o[n++] = (uint8_t)(((p[0] & 15) << 12 | (p[1] & 63) << 6 | (p[2] & 63)) - 0x30A0);
  return n;
}
static void y_say(yomi_tok *w, const char *s, int acc) { w->np = (uint8_t)y_kana(w->pron, s); w->mora = (uint8_t)y_morae(w->pron, w->np); w->acc = (uint8_t)acc; }

/* 辞書に無い語が、前の名詞に続く時の規則。片仮名は自分の下がり目 (個人デ'ータ)、漢字 2 字は始めの拍 (市民ビョ'ーイン) で下がる */
static const uint8_t y_loan[6] = {0x50, 0x50, 0x50, 0x50, 0x50, 0x50}, y_pair[6] = {0x60, 0x60, 0x60, 0x60, 0x60, 0x60};

/* 続けて読む漢字 2 字の、つなぎ目の音: 学 + 校 はガッコー、発 + 表 はハッピョー。w は始めの字まで、r は次の字の読み */
static void y_join(yomi_tok *w, uint8_t *r) {
  int a = w->np > 1 ? w->pron[w->np - 1] : 0, c = r[0];
  int ka = (c & 1) && c >= 0x0B && c <= 0x13, ta = ((c & 1) && c >= 0x15 && c <= 0x21) || c == 0x24 || c == 0x26 || c == 0x28, ha = c >= 0x2F && c <= 0x3B && (c - 0x2F) % 3 == 0;
  if ((a == 0x24 && (ka || ta || ha)) || (a == 0x21 && (ka || ta)) || (a == 0x0F && ka)) { w->pron[w->np - 1] = 0x23; if (ha) r[0] += 2; }
}

/* 辞書に無い語。仮名はそのまま、英字は 1 字ずつ */
static void y_unknown(yomi_tok *w, const uint16_t *t, int n) {
  static const char *abc[] = {"エー", "ビー", "シー", "ディー", "イー", "エフ", "ジー", "エイチ", "アイ", "ジェー", "ケー", "エル", "エム", "エヌ", "オー", "ピー", "キュー", "アール", "エス", "ティー", "ユー", "ブイ", "ダブリュー", "エックス", "ワイ", "ゼット"};
  int i, kata = 1;
  if (t[0] == Y_MINUS || t[0] == Y_PLUS) { y_say(w, t[0] == Y_MINUS ? "マイナス" : "プラス", 0); return; }
  for (i = 0; i < n && w->np < YOMI_PRON - 8; i++) {
    int c = t[i];
    if (c >= 'A' && c <= 'Z') { w->acc = (uint8_t)(y_morae(w->pron, w->np) + 1); w->np += (uint8_t)y_kana(w->pron + w->np, abc[c - 'A']); kata = 0; continue; }
    if (c >= 0x3041 && c <= 0x3096) c += 0x60, kata = 0;
    if (c >= 0x30A1 && c <= 0x30FC && c != 0x30FB) w->pron[w->np++] = (uint8_t)(c - 0x30A0);
  }
  w->mora = (uint8_t)y_morae(w->pron, w->np);
  if (!w->np) w->f = P_SYM;
  if (OPT(6) && kata && n > 1) {                      /* 外来語: 後ろから 3 拍目。そこが ー などか、終わりだけが重い語 (ドラゴン) は、1 つ前の音節 */
    int m = w->mora, a = m > 2 ? m - 2 : 1, k; uint32_t heavy = 0;
    for (i = k = 0; i < w->np; i++) { int c = w->pron[i]; if (y_small(c)) continue; if ((c == 0x5C || c == 0x53 || c == 0x23 || (c == 4 && i && y_open(w->pron[i - 1]))) && k < 32) heavy |= 1u << k; k++; }
    if (m > 3 && m < 32 && (heavy >> (m - 1) & 1) && !(heavy >> (m - 2) & 1) && !(heavy >> (a - 1) & 1)) a--;
    if (a > 1 && a < 32 && (heavy >> (a - 1) & 1)) a--;
    {                                                 /* 4 拍で、終わりの 2 拍が軽い語は下がらない (プロペラ)。原語に無い母音で終わる語は、始めで下がる (ア'クセス、ミュ'ージカル) */
      int z = w->pron[w->np - 1], u = z == 0x4B || z == 0x19 || z == 0x1A || z == 0x40 || z == 0x36 || z == 0x37 || z == 0x35 || z == 0x10;   /* ル ス ズ ム ブ プ フ グ */
      if (m == 4 && !(heavy >> 2)) {
        if (u) a = 1;
        else if (heavy && z == 0x4A) a = 3;           /* ピッタ'リ */
        else if (z != 0x28 && z != 3 && !(z == 0x29 && heavy)) a = 0;   /* ト、ティ、ワ'ールド は上の規則のまま */
      } else if (m == 5 && heavy == 2 && (u || z == 0x28)) a = 1;
      else if (m > 2 && z == 0x23) a = m - 1;         /* サク'ッ */
    }
    w->acc = (uint8_t)a;
    w->rule = y_loan;                                  /* 前の名詞に続く時は、この語の下がり目を残す: 個人 + データ */
  }
}

static const uint16_t y_num[] = {0x3007, 0x4E00, 0x4E8C, 0x4E09, 0x56DB, 0x4E94, 0x516D, 0x4E03, 0x516B, 0x4E5D};
static int y_digit(int c) {
  int i;
  if (c >= '0' && c <= '9') return c - '0';
  for (i = 0; i < 10; i++) if (y_num[i] == c) return i;
  return -1;
}
static int y_unit(int c) { return c == 0x5341 ? 1 : c == 0x767E ? 2 : c == 0x5343 ? 3 : c == 0x4E07 ? 4 : c == 0x5104 ? 8 : c == 0x5146 ? 12 : c == 0x4EAC ? 16 : 0; }

/* 1 つの桁の読み。last はその最後の要素の種類 (1〜9 は数字、10 百 千 万 億 兆 は 10〜) */
static const char *const y_one[] = {"ゼロ", "イチ", "ニ", "サン", "ヨン", "ゴ", "ロク", "ナナ", "ハチ", "キュー"};
static const uint8_t y_oneacc[] = {1, 2, 1, 0, 1, 1, 2, 1, 2, 1};

/* 語を 1 つ足す */
static yomi_tok *y_new(yomi_tok *o, int *n, const char *s, int acc, int s0, int n0) {
  static const uint8_t none[6];
  yomi_tok *w = &o[(*n)++];
  memset(w, 0, sizeof *w);
  w->f = P_NOUN | F_NUM; w->rule = none; w->chain = 0; w->s = (uint8_t)s0; w->n = (uint8_t)n0;
  y_say(w, s, acc);
  return w;
}
static void y_cat(yomi_tok *w, const char *s, int acc) { w->np += (uint8_t)y_kana(w->pron + w->np, s); w->mora = (uint8_t)y_morae(w->pron, w->np); w->acc = (uint8_t)acc; }

/* 値 v を読む。返り値は最後の要素の種類 */
static int y_value(yomi_tok *o, int *n, uint64_t v, int s0, int n0) {
  static const char *const big[] = {"", "マン", "オク", "チョー", "ケー"};
  int g, last = 0, first = *n;
  if (!v) { y_new(o, n, "ゼロ", 1, s0, n0); return 0; }
  for (g = 4; g >= 0; g--) {
    uint64_t q = v; int i, x, th, hu, te, on; yomi_tok *w = 0;
    for (i = 0; i < g; i++) q /= 10000;
    x = (int)(q % 10000);
    if (!x) continue;
    th = x / 1000; hu = x / 100 % 10; te = x / 10 % 10; on = x % 10;
    if (th) {
      w = th == 1 && !g ? y_new(o, n, "セン", 1, s0, n0) : y_new(o, n, th == 1 ? "イッ" : th == 8 ? "ハッ" : y_one[th], 0, s0, n0);
      if (th > 1 || g) y_cat(w, th == 3 ? "ゼン" : "セン", w->mora + 1);
      last = 13;
    }
    if (hu) {
      w = hu == 1 ? y_new(o, n, "ヒャク", 2, s0, n0) : y_new(o, n, hu == 6 ? "ロッ" : hu == 8 ? "ハッ" : y_one[hu], 0, s0, n0);
      if (hu > 1) y_cat(w, hu == 3 ? "ビャク" : hu == 6 || hu == 8 ? "ピャク" : "ヒャク", hu == 3 || hu == 4 || hu == 9 ? 1 : hu == 7 ? 2 : w->mora + 2);
      last = 12;
    }
    if (te) {
      w = te == 1 ? y_new(o, n, "ジュー", on ? 0 : 1, s0, n0) : y_new(o, n, y_one[te], 0, s0, n0);
      if (te > 1) y_cat(w, "ジュー", te == 5 || te == 6 || te == 8 ? (on ? 0 : w->mora + 1) : te == 7 ? 1 : 1);
      last = 11;
    }
    if (on) {
      yomi_tok *u = y_new(o, n, y_one[on], y_oneacc[on], s0, n0);
      if (w && te && !w->acc) { static const uint8_t c1[6] = {0x50, 0x50, 0x50, 0x50, 0x50, 0x50}; u->chain = 1; u->rule = c1; if (on == 3) u->acc = 1; }          /* 十五、五十五: 平らなら続ける */
      w = u; last = on;
    }
    if (g) {
      if (g == 3 || g == 4) {
        if (last == 1) y_say(w, "イッ", 0);
        if (last == 8) y_say(w, "ハッ", 0);
        if (last == 11) { w->np--; w->pron[w->np++] = 0x23; }
      }
      {
        int a = g == 1 ? w->mora + 1 : g == 2 ? (last == 1 || last == 6 || last == 7 || last == 8 ? 2 : 1) : w->mora + 1;
        y_cat(w, big[g], a);
      }
      last = 13 + g;
    }
  }
  (void)first;
  return last;
}

/* 数の最後の要素 w と、数え方 c の音を合わせる */
static int y_any(const uint16_t *t, const yomi_tok *w, const char *s) {      /* 1 字の数え方の一覧 */
  const uint8_t *p = (const uint8_t *)s;
  if (!w->n) return 0;
  for (; *p; p += 3) if (t[w->s] == ((p[0] & 15) << 12 | (p[1] & 63) << 6 | (p[2] & 63))) return 1;
  return 0;
}
/* alone は数の値。100 以上や小数なら 0。more は、c の後にも語が有るか */
static void y_counter(yomi_tok *w, yomi_tok *c, int last, int alone, int more, const uint16_t *t) {
  int h = c->pron[0], kata = c->n && t[c->s] > 0x30A0 && t[c->s] < 0x30FF, latin = c->n && t[c->s] < 0x100, row, tight = 0;
  int d = last;
  kata |= latin;
  if (y_is(t, c, "月") && !kata) { { y_say(c, "ガツ", 0); h = c->pron[0]; } }
  row = h >= 0x0B && h <= 0x14 ? ((h - 0x0B) % 2 ? 0 : 'k') : h >= 0x15 && h <= 0x1E ? ((h - 0x15) % 2 ? 0 : 's')
      : h == 0x1F || h == 0x21 || h == 0x24 || h == 0x26 || h == 0x28 ? 't' : h >= 0x2F && h <= 0x3D ? ((h - 0x2F) % 3 == 0 ? 'h' : (h - 0x2F) % 3 == 2 ? 'p' : 0) : 0;
  /* 4 7 9 の読み */
  if (y_any(t, c, "年円人時日") && d < 10) {
    if (d == 4) { w->np--; w->mora--; w->acc = 1; }                                      /* ヨン→ヨ */
    if (d == 7 && !y_any(t, c, "年円")) y_say(w, "シチ", 2);
    if (d == 9 && y_any(t, c, "時日")) y_say(w, "ク", 1);
  }
  if (y_is(t, c, "月")) { if (d == 4) y_say(w, "シ", 0); if (d == 7) y_say(w, "シチ", 0); if (d == 9) y_say(w, "ク", 0); }
  /* 日づけ、人、つ */
  if (alone && d && (y_is(t, c, "日|日間")) && alone <= 10) {
    static const char *const day[] = {"", "イチニチ", "フツカ", "ミッカ", "ヨッカ", "イツカ", "ムイカ", "ナノカ", "ヨーカ", "ココノカ"};
    int k = c->n == 2, prevm = w->s > 0 && t[w->s - 1] == 0x6708;
    y_say(w, d == 11 ? "トーカ" : d == 1 && prevm && !k ? "ツイタチ" : day[d], d == 1 ? 4 : 0);
    if (k) { y_cat(w, "カン", w->mora); }
    c->np = c->mora = 0; c->n = 0; c->f = P_NOUN; return;
  }
  if ((y_is(t, c, "日|日間")) && (alone == 20 || alone == 14 || alone == 24)) {
    int k = c->n == 2;
    if (alone == 20) y_say(w, "ハツカ", 0); else y_say(w, "ヨッカ", 0);
    if (alone == 14) w->chain = 1;
    if (k) y_cat(w, "カン", w->mora);
    c->np = c->mora = 0; c->n = 0; c->f = P_NOUN; return;
  }
  if (y_is(t, c, "人") && (alone == 1 || alone == 2)) { y_say(w, d == 1 ? "ヒトリ" : "フタリ", d == 1 ? 2 : 3); c->np = c->mora = 0; c->f = P_NOUN | F_ADVN; return; }
  if (y_any(t, c, "つ") && c->n <= 2 && alone && alone < 10) {
    static const char *const tsu[] = {"", "ヒトツ", "フタツ", "ミッツ", "ヨッツ", "イツツ", "ムッツ", "ナナツ", "ヤッツ", "ココノツ"};
    y_say(w, tsu[d], d == 1 || d == 5 || d == 7 || d == 9 ? 2 : 3);
    if (c->n == 2) { y_say(c, "メ", 0); c->chain = 1; w->acc = (uint8_t)(w->mora + 1); } else c->np = c->mora = 0;
    return;
  }
  if ((alone == 1 || alone == 2) && y_any(t, c, "組晩袋粒切口皿束株通桁言")) {
    static const char *const nat[] = {"クミ", "バン", "フクロ", "ツブ", "キレ", "クチ", "サラ", "タバ", "カブ", "トーリ", "ケタ", "コト"};
    uint8_t k[8]; unsigned i;
    for (i = 0; i < sizeof nat / sizeof *nat; i++) { int m = y_kana(k, nat[i]); if (m <= c->np && !memcmp(k, c->pron, (size_t)m)) { y_say(w, d == 1 ? "ヒト" : "フタ", 0); return; } }
  }
  {
    static const uint8_t head[6] = {0x60, 0x60, 0x60, 0x60, 0x60, 0x60}, own[6] = {0x50, 0x50, 0x50, 0x50, 0x50, 0x50}, none[6] = {0};
    if (y_is(t, c, "人") && d != 20) c->rule = head;                                                 /* 五人: ゴニ'ン */
    if (y_is(t, c, "回") && d != 4 && d != 9 && d != 20) c->rule = head;                             /* 三回: サンカ'イ、四回: ヨ'ンカイ */
    if (y_is(t, c, "番目")) c->rule = own, c->acc = c->mora;                              /* 三番目: サンバンメ' */
    if (y_is(t, c, "日") && d == 1) c->rule = own, c->acc = c->mora;                      /* 三十一日: イチニチ' */
    if (alone && ((alone <= 10 && y_is(t, c, "回")) || (alone <= 2 && y_is(t, c, "度"))) && (!more || (y_pos(c + 1) != P_PART && y_pos(c + 1) != P_AUX && !((c + 1)->f & F_SUF)) || y_is(t, c + 1, "も"))) c->rule = none, w->acc = 0;   /* 一度行く、一度も: 平ら */
  }
  if (y_is(t, c, "分") && t[c->s + 1] == 0x306E && y_digit(t[c->s + 2]) > 0) { y_say(c, "ブン", 1); return; }   /* 三分の一 */
  /* つまる音 */
  switch (row) {
    case 'k': tight = kata ? d == 6 || d == 11 || d == 12 : d == 1 || d == 6 || d == 8 || d == 11 || d == 12; break;
    case 's': case 't': tight = d == 1 || d == 8 || d == 11; break;
    case 'h': tight = !kata && (d == 1 || d == 6 || d == 8 || d == 11 || d == 12); break;
    case 'p': tight = d == 11; break;
  }
  if (tight) { w->pron[w->np - 1] = 0x23; }
  if (row == 'h' && !kata) {
    int b = y_any(t, c, "本匹杯票俵箱針柱");
    if (tight) c->pron[0] = (uint8_t)(h + 2);
    else if (d == 3 || d == 13 || d == 14 || d == 20) c->pron[0] = (uint8_t)(h + (b ? 1 : 2));
    else if (d == 4 && !b && y_any(t, c, "分版敗発拍泊波派犯班品片編報")) c->pron[0] = (uint8_t)(h + 2);
  }
  if ((d == 3 || d == 13 || d == 14 || d == 20) && y_any(t, c, "軒階足尺")) c->pron[0] = (uint8_t)(h + 1);
}

enum { Y_NUMBER = 48 };
/* 訓読みらしいか。音読みは 1 拍か、ー ン イ ク ツ チ で終わる */
static int y_native(const yomi_tok *w) {
  int c = w->np ? w->pron[w->np - 1] : 0;
  return w->mora > 1 && c != 0x5C && c != 0x53 && c != 4 && c != 0x0F && c != 0x24 && c != 0x21;
}
/* 辞書に無い「星々」の 々 を、前の字の繰り返しにする。訓読みなら後ろの頭を濁らせる (ホシ'ボシ) */
static void y_repeat(yomi_tok *w) {
  int i, m = w->np, native = y_native(w), voiced = 0, c = w->pron[0];
  if (m * 2 > YOMI_PRON) return;
  for (i = 0; i < m; i++) { int v = w->pron[i]; voiced |= (v >= 0x0C && v <= 0x22 && !(v & 1)) || v == 0x25 || v == 0x27 || v == 0x29 || (v >= 0x30 && v <= 0x3C && v % 3 == 0); }
  memcpy(w->pron + m, w->pron, (size_t)m);
  if (native && !voiced && ((c >= 0x0B && c <= 0x21 && (c & 1)) || c == 0x24 || c == 0x26 || c == 0x28 || (c >= 0x2F && c <= 0x3B && c % 3 == 2))) w->pron[m] = (uint8_t)(c == 0x21 ? 0x18 : c == 0x24 ? 0x1A : c + 1);
  w->acc = !native ? 0 : w->mora < 3 ? w->mora : w->mora + 1; w->np = (uint8_t)(m * 2); w->mora = (uint8_t)(w->mora * 2); w->n++;
}

/* 数の語の並びを、読める語に作り直す。o は Y_NUMBER 個分の作業場 */
static int y_numbers(yomi_tok *t, int n, int max, const uint16_t *x, yomi_tok *o) {
  int i, k = 0;
  for (i = 0; i < n; i++) {
    int j = i, s, e, a, m = 0, last = -1, val = 0, dig = 1, point = -1, len, lead, phone;
    if (t[i].s > 1 && x[t[i].s] == 0x964D && t[i].n > 1 && x[t[i].s + 1] == 0x308A && (x[t[i].s - 2] == 0x96E8 || x[t[i].s - 2] == 0x96EA)) { t[i].pron[0] = 0x35; t[i].acc = 1; t[i].f &= ~(uint32_t)F_ICHI; }   /* 雨が降り、雪が降り: オリ→フリ */
    if (t[i].s > 1 && x[t[i].s] == 0x7A7A && x[t[i].s - 2] == 0x8179 && t[i].pron[0] == 2) t[i].pron[0] = 0x19;   /* お腹が空く: アク→スク */
    if (t[i].n == 1 && k) {
      yomi_tok *b = &t[k - 1]; int c = x[t[i].s];
      if (c == 0x3005 && !t[i].np && b->n == 1 && b->np && b->mora < 4 && x[b->s] >= 0x4E00 && x[b->s] < 0xA000) { y_repeat(b); continue; }
      if (c == 0x7D19 && t[i].np == 1 && ((x[t[i].s - 1] > 0x3040 && x[t[i].s - 1] < 0x3097 && y_pos(b) == P_NOUN) || ((b->n == 1 || b->f & F_KAN) && y_native(b)))) y_say(&t[i], "ガミ", 2);   /* 飾り紙、青巻紙: 訓読みの後ろの紙は、シでなくガミ */
    }
    if (t[i].n == 1 && t[i].np == 1 && (t[i].pron[0] == 0x4F || t[i].pron[0] == 8)) {          /* はは、へへ: 続いていれば、助詞の ワ と エ ではない */
      int c = x[t[i].s], next = i + 1 < n && t[i + 1].n == 1 && x[t[i + 1].s] == c, back = k && t[i].s && x[t[i].s - 1] == c && t[k - 1].n == 1;
      if ((c == 0x306F || c == 0x3078) && (next || back)) { t[i].pron[0] = (uint8_t)(c - 0x3040); t[i].acc = 0; if (back) t[i].chain = 1; }
    }
    if ((t[i].f & F_NUM) && y_is(x, &t[i], "数") && i + 1 < n && t[i + 1].mora <= 2 && (t[i + 1].f & F_CNT)) { t[i].acc = t[i + 1].acc = 0; t[i + 1].rule = 0; }   /* 数人、数年: 平ら */
    if ((t[i].f & F_NUM) && t[i].n == 1 && x[t[i].s] == 0x4F55 && i + 1 < n && (t[i + 1].f & (F_CNT | F_ADVN))) {   /* 何 + 数え方 */
      t[i].chain = -1; t[i + 1].chain = 1;
      { yomi_tok w = t[i]; y_counter(&w, &t[i + 1], 20, 0, i + 2 < n, x); }
    }
    if (t[i].n == 1 && x[t[i].s] == 0x4F55 && i + 1 < n && t[i].np == 2 && t[i].pron[0] == 0x2A && t[i].pron[1] == 0x2B) {   /* 何の、何で、何と、何だ: ナニ→ナン */
      int c = t[i + 1].np ? t[i + 1].pron[0] : 0;
      if (y_pos(&t[i + 1]) != P_NOUN && (c == 0x2E || c == 0x27 || c == 0x28 || c == 0x20)) t[i].pron[1] = 0x53;
    }
    if ((t[i].f & F_NUM) && t[i].n == 1 && x[t[i].s] == 0x4F55 && i + 1 < n && t[i + 1].n == 1 && (x[t[i + 1].s] == 0x767E || x[t[i + 1].s] == 0x5343)) {   /* 何百、何千 */
      y_say(&t[i], "ナン", 1); y_say(&t[i + 1], x[t[i + 1].s] == 0x767E ? "ビャク" : "ゼン", 0); t[i + 1].chain = 1; t[i + 1].f &= ~(uint32_t)F_NUM; t[i + 1].rule = 0; t[k++] = t[i++]; t[k++] = t[i]; continue;
    }
    if (!(t[i].f & F_NUM) || (y_digit(x[t[i].s]) < 0 && !y_unit(x[t[i].s]))) { t[k++] = t[i]; continue; }
    while (j < n && (t[j].f & F_NUM)) {
      for (a = t[j].s; a < t[j].s + t[j].n; a++) if (y_digit(x[a]) < 0 && !y_unit(x[a]) && x[a] != '.') break;
      if (a < t[j].s + t[j].n) break;
      j++;
    }
    if (j == i) { t[k++] = t[i]; continue; }
    s = t[i].s; e = t[j - 1].s + t[j - 1].n; len = e - s;
    for (a = s; a < e; a++) { if (y_unit(x[a])) dig = 0; if (x[a] == '.' && point < 0) point = a; }
    lead = len > 1 && y_digit(x[s]) == 0 && point != s + 1;
    phone = dig && point < 0 && ((s > 1 && x[s - 1] == '-' && y_digit(x[s - 2]) >= 0) || (x[e] == '-' && y_digit(x[e + 1]) >= 0));
    if (dig && (lead || phone || len > 17)) {                       /* 電話番号など: 1 字ずつ */
      yomi_tok *w = 0;
      for (a = s; a < e && m < 40; a++) {
        int d = y_digit(x[a]); const char *r = d == 2 ? "ニー" : d == 5 ? "ゴー" : d < 0 ? 0 : y_one[d];
        if (!r) continue;
        if (!w || w->mora >= 4) w = y_new(o, &m, r, 1, s, len); else y_cat(w, r, d == 0 || d == 4 || d == 7 || d == 9 || d == 2 || d == 5 || d == 3 ? w->mora + 1 : w->mora + 2);
      }
      last = y_digit(x[e - 1]);
    } else {
      uint64_t v = 0, sec = 0, cur = 0; int have = 0, stop = point < 0 ? e : point;
      for (a = s; a < stop; a++) {
        int d = y_digit(x[a]), u = y_unit(x[a]);
        if (d >= 0) { cur = cur * 10 + (uint64_t)d; have = 1; }
        else if (u && u < 4) { static const int ten[] = {1, 10, 100, 1000}; sec += (have ? cur : 1) * (uint64_t)ten[u]; cur = 0; have = 0; }
        else if (u) { uint64_t p = 1; int q; for (q = 0; q < u; q++) p *= 10; v += (sec + cur ? sec + cur : 1) * p; sec = cur = 0; have = 0; }
      }
      v += sec + cur;
      last = y_value(o, &m, v, s, len);
      val = v < 100 && point < 0 ? (int)v : 0;
      if (point >= 0) {
        yomi_tok *w = &o[m - 1];
        if (last == 0) y_say(w, "レー", 1);
        if (last == 2 || last == 5) y_cat(w, "ー", 1);
        if (last == 1 || last == 8) w->pron[w->np - 1] = 0x23;
        if (last == 11) w->pron[w->np - 1] = 0x23;
        y_cat(w, "テン", last == 3 ? 3 : w->acc ? w->acc : w->mora);
        for (a = point + 1, w = 0; a < e; a++) { int d = y_digit(x[a]); if (w && w->mora >= 8) w = 0; if (d < 0) { if (w) y_cat(w, "テン", w->acc); else w = y_new(o, &m, "テン", 1, s, len); continue; } if (!w) w = y_new(o, &m, d == 2 ? (a + 1 < e ? "ニー" : "ニ") : d == 5 && a + 1 < e ? "ゴー" : y_one[d], y_oneacc[d] ? y_oneacc[d] : 1, s, len); else y_cat(w, y_one[d], w->mora + (y_oneacc[d] ? y_oneacc[d] : 1)); last = d; }
      }
    }
    if (k + m + n - j > max) return -1;
    memmove(t + k + m, t + j, sizeof *t * (size_t)(n - j));
    memcpy(t + k, o, sizeof *t * (size_t)m);
    n = k + m + n - j; k += m; i = k - 1;
    if (k < n && (t[k].f & (F_CNT | F_ADVN) || y_is(x, &t[k], "月|日")) && y_pos(&t[k]) == P_NOUN) {
      y_counter(&t[k - 1], &t[k], last, val, k + 1 < n, x);
      if (t[k].np || !t[k].n) t[k].chain = 1;
      if (y_is(x, &t[k], "月")) { static const uint8_t r5[6] = {0}; t[k].rule = r5; t[k - 1].acc = last == 3 || last == 5 || last == 9 ? 1 : (uint8_t)(t[k - 1].mora + 2); }
      if (t[k].f & F_NUM) t[k].f &= ~F_NUM;
    }
  }
  return k;
}
#endif
