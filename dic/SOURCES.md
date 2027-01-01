# 辞書の元

| 物 | 版 | ライセンス | 使った所 |
| --- | --- | --- | --- |
| NAIST-JDIC、UniDic-CSJ | [r9y9/open_jtalk](https://github.com/r9y9/open_jtalk) 462fc38 の `src/mecab-naist-jdic` | BSD 3-Clause | 語、読み、アクセント、語の並びやすさ |
| UniDic 2.1.2 | [unidic-lite](https://pypi.org/project/unidic-lite/1.0.8/) 1.0.8 に入っている `sys.dic` | BSD 3-Clause (GPL、LGPL、BSD から選べる) | 語のアクセントと、つながった時に移る規則 |
| Mozc の辞書 | [google/mozc](https://github.com/google/mozc) 83e3c2b の `src/data/dictionary_oss` | BSD 3-Clause など | 語の出やすさ、読みが 2 つある語のどちらが多いか、小さい辞書に残す語を確かめるための続いた言葉 |
| chibi-tts の例文集 | [simulacra-inc/chibi-tts](https://github.com/simulacra-inc/chibi-tts) 3434ee5 | CC0 1.0 | 17,575 文で、語が出た回数を数えた |
| ROHAN4600 | [mmorise/rohan4600](https://github.com/mmorise/rohan4600) 9808264 | CC0 1.0 | 始めの 4,000 文で、語が出た回数を数えた |

`make/fix.tsv` と `make/extra.tsv`、`make/accent.rb` の中の表は、この repo で書いた物です。語をそれだけで読ませて違う読みになる時は、`make/alone.rb` がその語を選ばれやすくします。

正しさを測る時と、規則の間違いを探す時には、次の物も使いました。辞書には入っていません。

| 物 | 版 | ライセンス |
| --- | --- | --- |
| JSUT basic5000 の文と、[jsut-label](https://github.com/sarulab-speech/jsut-label) の読みとアクセント | 1978271 | CC BY-SA 4.0 |
| [ITA コーパス](https://github.com/mmorise/ita-corpus) | 994844b | パブリックドメイン |

著作権表示とライセンスの全文は [NOTICE](NOTICE) にあります。
