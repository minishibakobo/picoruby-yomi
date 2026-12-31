# picoruby-yomi

漢字の入ったふつうの日本語の文を、**アクセント付きの片仮名の読み**に変える、PicoRuby の mrbgem です。C で書いてあるので、マイコンの C のプログラムや、ブラウザの JavaScript からも使えます。ネットにはつなぎません。

| 渡す文 | 返る読み |
| --- | --- |
| 今日はいい天気ですね。 | `キョ'ーワ/イ'イ/テ'ンキデスネ。` |
| 橋の上から見た夕焼け。 | `ハシ'ノ/ウエカラ/ミ'タ/ユーヤケ。` |

`'` は、声が下がる所です。マイコンに載るような小さな音声合成は、漢字の文ではなく、こういう読みを受け取って話します。picoruby-yomi を前に置くと、漢字の文をそのまま話せるようになり、声の高さの上がり下がりも付きます。

同じ声で聴き比べられます: [アクセントなし](examples/flat.wav?raw=true) / [picoruby-yomi のアクセント付き](examples/accent.wav?raw=true)

picoruby-yomi が返すのは文字だけで、声は出しません。声にするには、この読みをそのまま受け取れる [rubymiotts](https://github.com/minishibakobo/rubymiotts) などの音声合成を使います。

## 組み込む

PicoRuby をビルドする設定ファイル (`build_config/` の中の、自分のボード用のファイル) に足して、いつもどおりビルドし直します (例: `MRUBY_CONFIG=設定ファイル rake`)。

```ruby
conf.gem github: "minishibakobo/picoruby-yomi"
```

```ruby
require "yomi"

yomi = Yomi.new
yomi.read("今日はいい天気ですね。")   # => "キョ'ーワ/イ'イ/テ'ンキデスネ。"
```

声も出すなら、rubymiotts の mrbgem も足します。

```ruby
conf.gem github: "minishibakobo/rubymiotts", path: "mrbgems/picoruby-miotts"
```

mruby 版と mruby/c 版の、どちらの PicoRuby でも使えます。言葉の読みとアクセントを集めた辞書は、プログラムと一緒にフラッシュ (プログラムやデータを置いておくメモリ) へ入ります。別に書き込む物はありません。

| | そのまま | `YOMI_SMALL` を付けた時 |
| --- | --- | --- |
| フラッシュ | 約 680 KB | 約 190 KB |
| 動いている間の RAM | 約 16 KB と、スタック約 1 KB | 同じ |
| 声も入れた時のフラッシュ | 約 710 KB | 約 220 KB |
| 声も入れた時の RAM (下の例の `:hyo`) | 約 25 KB | 同じ |

フラッシュが足りなければ、`YOMI_SMALL` を付けて小さい方の辞書に替え、もう 1 度ビルドします。違いは[辞書を選ぶ](#辞書を選ぶ)にあります。

```ruby
conf.gem github: "minishibakobo/picoruby-yomi" do |spec|
  spec.cc.defines << "YOMI_SMALL"
end
```

1 文に読みを付ける時間は、240 MHz のマイコン ESP32-S3 で数十ミリ秒の見込みです。ESP32 の命令をパソコンで数えて見積もった値で、マイコンの実機では確かめていません。

## 話す

```ruby
require "yomi"
require "miotts"

yomi = Yomi.new
tts = MioTTS.new(:hyo)

yomi.sentences("お風呂が沸きました。冷めないうちに入ってください。").each do |kana|
  tts.say(kana)
  while pcm = tts.read(256)
    speaker.write(pcm)
  end
end
```

`:hyo` は、picoruby-miotts の 2 つの声のうち、軽い方の名前です。`speaker` は、ボードのスピーカーへ音を送る、自分で用意する物です。つなぎ方がボードごとに違うので、この部品には入っていません。`pcm` は、16 ビット、1 チャンネル、1 秒 16,000 個の音のデータが入った `String` です。

パソコンの PicoRuby で先に試すなら、`speaker` を `File.open("out.pcm", "w")` にして、最後に `speaker.close` とすると、音のデータがファイルに入ります。Linux なら `aplay -f S16_LE -r 16000 out.pcm`、ffmpeg があれば `ffplay -f s16le -ar 16000 out.pcm` で聴けます。

`sentences` で 1 文ずつに分けるのは、`MioTTS#say` が 1 度に受け取れる長さに限りがあるからです。長すぎる 1 文 (96 字が目安) は、読点などで分け、それぞれの終わりに `。` を付けて返ります。

## メソッド

| メソッド | 返る物 |
| --- | --- |
| `Yomi.new` | 読みを付ける物。1 つ作って、何度でも使う |
| `read(text)` | 全部の読みをつないだ `String`。`"ア'サデスヨ。オ'キテ/クダサ'イ。"` |
| `sentences(text)` | 1 文ずつの読みの `Array`。`["ア'サデスヨ。", "オ'キテ/クダサ'イ。"]` |

どちらも、記号だけのように読む字が無い時は、空の `String` か空の `Array` を返します。

## 返る読みの書き方

| 書き方 | 意味 |
| --- | --- |
| 片仮名 | 発音のとおりの読み。「今日は」は `キョーワ` |
| `'` | ここで声が下がる。`ハ'シ` は箸、`ハシ'` は橋。無いまとまりは、下がらずに読む |
| `/` | 続けて読むまとまりの切れ目 |
| `_` | 短い休み。文の途中の「、」 |
| `。` `？` | 文の終わり。`？` は語尾を上げる |

ほかの音声合成に渡す時は、その音声合成の書き方に置き換えます。片仮名だけ欲しい時は、`'` と `/` と `_` を消します。`キョーワ` のような発音どおりの読みなので、ふりがなには向きません。

## 辞書を選ぶ

| | [yomi-l.dic](dic/yomi-l.dic) | [yomi-s.dic](dic/yomi-s.dic) |
| --- | --- | --- |
| 大きさ | 659 KB | **170 KB** |
| 入っている言葉 | **20 万** | 4 万 |
| 読みの正しさ | **98.6%** | 98.0% |
| アクセントが正解と全く同じだった割合 | **66%** | 64% |

置ける場所があるなら `yomi-l`、フラッシュの少ないマイコンなら `yomi-s` です。`yomi-s` は、名字や地名の間違いが `yomi-l` より多めです。PicoRuby ではそのままなら `yomi-l`、`YOMI_SMALL` を付けると `yomi-s` が入ります。C とブラウザでは、渡すファイルを替えます。

アクセントは、切れ目と下がる所の両方が、人の付けた正解とぴったり同じ時だけ合ったと数えました。付け方は人によっても違うので、残りが全部おかしく聞こえるわけではありません。広く使われているパソコン用の音声合成 Open JTalk は、同じ文で、読みが 98.6%、アクセントが 59% です。測り方は [eval/results.md](eval/results.md) にあります。

## 読み間違える言葉

- 読み方が 2 つある言葉は、よく使われる方で読みます。「カレーが辛い」は「ツライ」になります。
- 辞書にない名前や地名、新しい言葉は、漢字 1 字ずつの読みをつなぎます。珍しい名字や町の名前は、間違えることがあります。
- 辞書にない英単語は、`hello` を「エイチイーエルエルオー」のように、1 文字ずつ読みます。
- 絵文字と、`★` のような読み方の決まっていない記号は、読みません。文の途中にあれば、短い休みになります。
- `2026-12-31` のようにハイフンの入った数字は、電話番号のように 1 字ずつ読みます。

渡す前に、その言葉を平仮名や片仮名に書き換えておくと、確実に読めます。「カレーが辛い」なら「カレーがからい」、「hello」なら「ハロー」にします。

辞書そのものに言葉を足すには、[make/extra.tsv](make/extra.tsv) に 1 行書き、`rake dic` で辞書を作り直します。書き方は、そのファイルの始めにあります。Ruby と C のコンパイラーと git、700 MB ほどの空きが要り、元の辞書は自動で取り寄せます。

## PicoRuby のほかで使う

[パソコンのコマンド](#パソコンのコマンド) / [マイコンなどの C](#マイコンなどの-c) / [ブラウザ](#ブラウザ)

### パソコンのコマンド

C のコンパイラーがあれば、すぐに試せます。

```sh
git clone https://github.com/minishibakobo/picoruby-yomi
cd picoruby-yomi
cc -O2 -o yomi examples/yomi.c
echo "今日はいい天気ですね。" | ./yomi dic/yomi-l.dic
```

`キョ'ーワ/イ'イ/テ'ンキデスネ。` と出ます。続けて、声にしてみます。

```sh
git clone https://github.com/minishibakobo/rubymiotts
cc -O2 -o player rubymiotts/examples/player.c -lm
echo "今日はいい天気ですね。" | ./yomi dic/yomi-l.dic > yomi.txt
./player rubymiotts/voices/mio-hyo.hyo "$(cat yomi.txt)" > out.wav
```

`out.wav` を再生すると、話します (macOS なら `afplay out.wav`、Linux なら `aplay out.wav`)。

### マイコンなどの C

`src/` の `yomi.c` と 4 つの `.h` を自分のプロジェクトに写し、`yomi.c` をコンパイルに加えます。ほかのライブラリーは要りません。メモリの確保 (`malloc`) もしません。プログラムは 17〜19 KB です。

```c
#include <stdio.h>
#include "yomi.h"

static yomi_dic d;
static uint32_t work[YOMI_WORDS];            /* 約 16 KB の作業場 */

/* dic は辞書の中身、size はそのバイト数 */
void speak(const void *dic, uint32_t size) {
  if (yomi_open(&d, dic, size)) { puts("辞書を開けない"); return; }
  const char *text = "朝ですよ。起きてください。", *kana;
  while ((kana = yomi_next(&d, work, &text))) puts(kana);   /* 1 文ずつ返る */
}
```

辞書は、フラッシュに置いたまま読めます。RAM に写す必要はありません。

- **ESP-IDF:** `CMakeLists.txt` の `idf_component_register` に `EMBED_FILES "yomi-l.dic"` を足すと、次の名前で使えます。

  ```c
  extern const uint8_t dic[] asm("_binary_yomi_l_dic_start"), dic_end[] asm("_binary_yomi_l_dic_end");
  speak(dic, dic_end - dic);
  ```

- **そのほか:** 辞書を C の配列に変えて、コードに含めます。

  ```sh
  cc -o rom examples/rom.c
  ./rom < dic/yomi-s.dic > yomi-s.h
  ```

  ```c
  #include "yomi-s.h"
  speak(yomi_data, sizeof yomi_data);
  ```

読む字が無い時 (空の文、記号や絵文字だけの文) は、`yomi_next` が最初から `NULL` を返します。長い文章も渡せますが、長すぎる 1 文 (96 字が目安) は、読点などで分け、それぞれの終わりに `。` を付けて返ります。

RAM は、コンパイラーに `-DYOMI_NODES=320 -DYOMI_TOKENS=48` を渡すと約 9 KB に減ります。50 文に 1 文ほど、読みやアクセントが少し変わります。

全部を 1 つのバッファーに受け取る関数、エラーの番号、複数のタスクから使う時の書き方は、[src/yomi.h](src/yomi.h) にあります。

### ブラウザ

[examples/browser](examples/browser) の `yomi.js` と `yomi.wasm`、`dic/` の辞書 1 つを、自分のページと同じ場所に置きます。

```html
<script type="module">
  import { Yomi } from "./yomi.js";
  const yomi = await Yomi.load("yomi.wasm", "yomi-l.dic");
  console.log(yomi.read("今日はいい天気ですね。"));   // キョ'ーワ/イ'イ/テ'ンキデスネ。
</script>
```

HTML ファイルを直接開くと読み込めないので、Web サーバーから開きます。読み込むファイルは、辞書のほかに 25 KB ほどです。

長い文章や声にする時は、1 文ずつの配列を返す `yomi.sentences(文)` を使います。読む字が無ければ、空の配列です。1 度に渡せるのは UTF-8 で 64 KB までで、超えると `RangeError` になります。

声にするには、[rubymiotts のブラウザの見本](https://github.com/minishibakobo/rubymiotts/tree/main/examples/browser) と組み合わせます。その `index.html` にある `bytes` と `speak` の 2 つの関数を自分のページに写し、同じ場所の `files.js` も `<script src="files.js"></script>` で読み込みます。`files.js` には、声と、声を作るプログラムが入っています。`speak` に 1 文ずつの読みを渡し、返った音を順につないで鳴らします。

```js
const audio = new AudioContext();
let at = 0;                                             // 次の文を鳴らし始める時刻

async function talk(text) {                             // ボタンを押した時などに呼ぶ
  await audio.resume();
  for (const kana of yomi.sentences(text)) {
    const sound = await speak("mio-hyo.hyo", kana);     // mio-hyo は、rubymiotts の声の名前
    if (!sound) continue;                               // 読めない文なら null が返る
    const buffer = audio.createBuffer(1, sound.samples.length, sound.rate), source = audio.createBufferSource();
    buffer.copyToChannel(sound.samples, 0);
    source.buffer = buffer;
    source.connect(audio.destination);
    at = Math.max(at, audio.currentTime);
    source.start(at);
    at += buffer.duration;
  }
}
```

## 何を元にしたか

言葉と読みとアクセントは、音声合成で広く使われている辞書 NAIST-JDIC と UniDic から取りました。どの言葉がよく使われるかは、日本語入力 Mozc の辞書から取りました。言葉がつながった時にアクセントが移る規則は、音声合成 Open JTalk の規則を C で書き直し、足りない所を足したものです。くわしくは [dic/SOURCES.md](dic/SOURCES.md) にあります。

## ライセンス

[MIT License](LICENSE)。辞書とアクセントの規則は、BSD ライセンスの物を元にしています。それぞれの表示は [NOTICE](NOTICE) にあります。
