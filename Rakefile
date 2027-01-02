# frozen_string_literal: true

# rake test    C、ブラウザ用の wasm、記録した答えの 3 つが同じかと、変な文で壊れないかを確かめる
# rake mrbgem PICORUBY=フォルダー [MIOTTS=rubymiotts のフォルダー]   mrbgem を PicoRuby に組み込んで確かめる
# rake dic     辞書を作り直す。元になる物は build/src に取り寄せる
# rake score   人が付けた正解と比べる
# rake wasm    examples/browser/yomi.wasm を作り直す
# 要る物: Ruby、C のコンパイラー、git。test は node も、wasm は clang と lld も
require "fileutils"
Encoding.default_external = "UTF-8"
ENV["RUBYOPT"] = "-EUTF-8 #{ENV["RUBYOPT"]}"
B = "build"
SRC = "#{B}/src"
DICS = { "l" => "dic/yomi-l.dic", "s" => "dic/yomi-s.dic" }.freeze
C = %w[cc -O2 -std=gnu11 -ffp-contract=off -Wall -Wno-unused-result -Wno-unused-variable].freeze
REPOS = {
  "open_jtalk" => %w[r9y9/open_jtalk 462fc38e7520aa89e4d32b2611749208528c901e],
  "mozc" => %w[google/mozc 83e3c2bc7dd937cdfaeefc12dffce68a1e4a58bb],
  "chibi-tts" => %w[simulacra-inc/chibi-tts 3434ee5d6ce0ce844a524ae7e73387c321b34867],
  "rohan4600" => %w[mmorise/rohan4600 98082649e1e0d36e950fda1dbc862705acdee6f2],
  "jsut-label" => %w[sarulab-speech/jsut-label 1978271ca6212e1ea742da8f149160f5679e8971],
  "ita-corpus" => %w[mmorise/ita-corpus 994844bcac6925c900fd4ab45beab11b0b9ea7bd]
}.freeze
# UniDic 2.1.2 が入っている配布物。中の辞書のファイルだけを読む (何も入れない)
UNIDIC = ["https://files.pythonhosted.org/packages/55/2b/8cf7514cb57d028abcef625afa847d60ff1ffbf0049c36b78faa7c35046f/unidic-lite-1.0.8.tar.gz", "db9d4572d9fdd4d00a97949d4b0741ec480ee05a7e7e2e32f547500dae27b245"].freeze
SMALL = 42_850   # 小さい辞書の語の数。170 KB に収まるだけ入れる
directory B

def out(to, *cmd, from: File::NULL) = system(*cmd, in: from, out: to, err: File::NULL) || abort("失敗: #{cmd.join(" ")}")

task default: :test

# ---- 確かめる ----
file "#{B}/yomi" => ["examples/yomi.c", *FileList["src/*"], B] do |t|
  sh(*C, "-Wextra", "-o", t.name, "examples/yomi.c")
end

desc "C と wasm と記録した答えを比べる"
task test: ["#{B}/yomi"] do
  FileUtils.mkdir_p "#{B}/test"
  here = ->(name) { "#{B}/test/#{name}" }
  sh "cc", "-g", "-std=gnu11", "-fsanitize=address,undefined", "-fno-sanitize-recover", "-o", here["checked"], "examples/yomi.c"
  random = Random.new(1)
  odd = Array.new(300) { Array.new(random.rand(1..200)) { [random.rand(0x20..0x7e), random.rand(0x3041..0x30ff), random.rand(0x4e00..0x9fff), 0x1f600].sample(random: random).chr("UTF-8") }.join }
  odd += ["W" * 96, "9" * 200, "承" * 200, "ー" * 200, "1兆2345億6789万1234円" * 9, "、" * 300, "あ" * 300]
  File.write(here["in"], File.read("eval/check/sentences.txt") + odd.join("\n") + "\n")
  sh "cc", "-O2", "-std=gnu11", "-DYOMI_NODES=320", "-DYOMI_TOKENS=48", "-o", here["small"], "examples/yomi.c"
  DICS.each do |size, dic|
    out here["a"], "#{B}/yomi", dic, from: here["in"]
    out here["b"], here["checked"], dic, from: here["in"]
    out here["c"], "node", "eval/check/wasm.mjs", dic, here["in"]
    %w[b c].each { |x| FileUtils.identical?(here["a"], here[x]) or abort "#{dic}: 作り方で答えが違う (#{x})" }
    got = File.readlines(here["a"], chomp: true)
    bad = File.readlines("eval/check/yomi-#{size}.txt", chomp: true).zip(got).reject { |a, b| a == b }
    bad.empty? or abort "#{dic}: 記録と違う\n#{bad.map { _1.join("\n  -> ") }.join("\n")}"
    got.each { |l| l.match?(/\A(?:(?:'?[ァ-ヴー]'?[\/_]?)+[。？])*\z/) or abort "#{dic}: 読みに使わない字がある: #{l}" }
    # 作業場を小さくしても、文の一部が消えない
    out here["d"], here["small"], dic, from: "eval/check/sentences.txt"
    kana = ->(l) { l.count("ァ-ヴー") }
    got.zip(File.readlines(here["d"], chomp: true)).each { |a, b| b.nil? || (kana[a] - kana[b]).abs <= 3 or abort "#{dic}: 作業場を小さくすると消える\n#{a}\n#{b}" }
    # 後ろの欠けた辞書は開かない
    File.binwrite(here["cut"], File.binread(dic)[0...-1])
    system(here["checked"], here["cut"], in: File::NULL, err: File::NULL) and abort "#{dic}: 欠けた辞書が開いた"
    puts "#{dic}: よい"
  end
end

desc "mrbgem を PicoRuby (mruby と mruby/c) に組み込んで確かめる"
task :mrbgem do
  ruby "eval/check/mrbgem.rb", *[ENV.fetch("PICORUBY"), ENV["MIOTTS"]].compact
end

desc "ブラウザ用の yomi.wasm を作り直す"
task :wasm do
  sh(*%w[clang --target=wasm32-unknown-unknown -Oz -mbulk-memory -nostdlib -Iexamples/browser/libc -fvisibility=hidden
         -Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -o examples/browser/yomi.wasm examples/browser/wasm.c])
  chmod 0o644, "examples/browser/yomi.wasm"   # wasm-ld は実行権限を付ける
end

# ---- 辞書を作る ----
REPOS.each do |name, (repo, rev)|
  file "#{SRC}/#{name}" => B do |t|
    part = "#{t.name}.part"
    FileUtils.rm_rf part
    FileUtils.mkdir_p part
    sh "git", "-C", part, "init", "-q"
    sh "git", "-C", part, "fetch", "-q", "--depth", "1", "https://github.com/#{repo}", rev
    sh "git", "-C", part, "checkout", "-q", "FETCH_HEAD"
    FileUtils.mv part, t.name
  end
end
%w[lab encode cluster align].each do |name|
  file "#{B}/#{name}" => ["make/c/#{name}.c", *FileList["src/*.h"], B] do |t|
    sh(*C, "-o", t.name, "make/c/#{name}.c", "-lm")
  end
end
JDIC = "#{SRC}/open_jtalk/src/mecab-naist-jdic"
file "#{B}/matrix.bin" => ["#{SRC}/open_jtalk", "make/matrix.rb"] do |t|
  ruby "make/matrix.rb", "#{JDIC}/matrix.def", t.name
end
file "#{B}/jsut.tsv" => %w[jsut-label rohan4600 ita-corpus].map { "#{SRC}/#{_1}" } + ["eval/gold.rb"] do
  ruby "eval/gold.rb", SRC, B
end
# 語の出た回数を数える文: chibi-tts の例文集と、ROHAN4600 の始めの 4,000 文 (どちらも CC0)
file "#{B}/plain.txt" => ["#{B}/jsut.tsv", "#{SRC}/chibi-tts"] do |t|
  require "json"
  a = File.readlines("#{SRC}/chibi-tts/src/chibi_tts/corpus/texts.jsonl").map { JSON.parse(_1)["text"] }
  File.write(t.name, (a + File.readlines("#{B}/rohan.tsv", chomp: true).first(4000).map { _1.split("\t")[1] }).join("\n") + "\n")
end
file "#{SRC}/unidic-lite.tar.gz" => B do |t|
  require "open-uri"
  require "digest"
  FileUtils.mkdir_p SRC
  data = URI.parse(UNIDIC[0]).open(&:read)
  Digest::SHA256.hexdigest(data) == UNIDIC[1] or abort "UniDic の中身が、決めた版と違う"
  File.binwrite(t.name, data)
end
file "#{B}/unidic.tsv" => ["#{SRC}/unidic-lite.tar.gz", "make/unidic.rb"] do |t|
  ruby "make/unidic.rb", t.prerequisites[0], t.name
end
file "#{B}/words0.tsv" => ["#{SRC}/open_jtalk", "#{SRC}/mozc", "make/words.rb"] do
  ruby "make/words.rb", JDIC, "#{SRC}/mozc/src/data/dictionary_oss", B
end
file "#{B}/words.tsv" => ["#{B}/words0.tsv", "#{B}/unidic.tsv", "make/accent.rb"] do
  ruby "make/accent.rb", B, "#{JDIC}/_left-id.def"
end
file "#{B}/ids.tsv" => ["#{SRC}/open_jtalk", "make/ids.rb"] do |t|
  out t.name, RbConfig.ruby, "make/ids.rb", "#{JDIC}/_left-id.def"
end
multitask first: %W[#{B}/words0.tsv #{B}/unidic.tsv]   # 時間のかかる 2 つを同時に作る
tables = %w[words.tsv ids.tsv matrix.bin].map { "#{B}/#{_1}" } + %w[make/pack.rb make/fix.tsv make/extra.tsv]
# 品詞などの種類 1,377 個を、実際の文での並び方を見て 128 組にまとめる
file "#{B}/c128.tsv" => tables + ["#{B}/plain.txt", "#{B}/lab", "#{B}/cluster"] do |t|
  ruby "make/pack.rb", B, "#{B}/matrix.bin", "#{B}/full.lab"
  out "#{B}/seq.txt", "#{B}/lab", "#{B}/full.lab", "-b", from: "#{B}/plain.txt"
  sh "#{B}/cluster", "#{B}/ids.tsv", "#{B}/matrix.bin", "#{B}/seq.txt", "128", t.name
end
# 語をそれだけで読ませ、違う読みになる語は、選ばれるまで選ばれやすくする
file "#{B}/alone.tsv" => tables + ["#{B}/c128.tsv", "#{B}/lab", "make/alone.rb"] do |t|
  ruby "make/pack.rb", B, "#{B}/matrix.bin", "#{B}/k0.lab", "#{B}/c128.tsv"
  ruby "make/alone.rb", B, t.name
end
file "#{B}/k128.lab" => tables + ["#{B}/alone.tsv"] do |t|
  ruby "make/pack.rb", B, "#{B}/matrix.bin", t.name, "#{B}/c128.tsv", "#{B}/alone.tsv"
end
# 語の読みを、漢字 1 字ずつの読みに分ける
file "#{B}/aligned.txt" => ["#{B}/k128.lab", "#{B}/align"] do |t|
  File.write("#{B}/pairs.txt", File.foreach("#{B}/entries.tsv", chomp: true).filter_map { a = _1.split("\t"); "#{a[1]}\t#{a[5]}\n" unless a[5].to_s.empty? }.join)
  out t.name, "#{B}/align", from: "#{B}/pairs.txt"
end
# 語をよく出る順に並べ、消しても答えが変わらない語を探す
file "#{B}/kept.txt" => ["#{B}/aligned.txt", "#{B}/lab", "make/score.rb", "make/kanji.rb"] do |t|
  out "#{B}/used.txt", "#{B}/lab", "#{B}/k128.lab", "-e", from: "#{B}/plain.txt"
  ruby "make/score.rb", B
  ruby "make/kanji.rb", B
  order = File.readlines("#{B}/score.tsv", chomp: true).map { |l| a = l.split("\t"); [-a[1].to_f, l.b, a[0]] }.sort.map(&:last)
  File.write("#{B}/order.txt", order.join("\n") + "\n")
  File.write("#{B}/all.txt", order.map { "#{_1} 0\n" }.join)
  out t.name, "#{B}/lab", "#{B}/k128.lab", "-j", "#{B}/kanji.tsv", "-c", "7000", "1000", "-p", "#{B}/order.txt", "250000"
end
multitask both: %w[dic:l dic:s]
desc "辞書を作り直す"
task dic: %w[first both]
ENV["STEP"] = "512"
ENV["ENCODE"] = "#{B}/encode"
task "dic:l" => ["#{B}/kept.txt", "#{B}/encode"] do
  sh({ "KEPT" => "all.txt" }, RbConfig.ruby, "make/make.rb", B, "128", "200000", DICS["l"], "0")
end
# 小さい辞書は、できた辞書に言葉を読ませて確かめながら、残す語を選ぶ
file "#{B}/tests.tsv" => ["#{B}/kept.txt", "make/tests.rb"] do
  ruby "make/tests.rb", B, "#{SRC}/mozc/src/data/dictionary_oss"
end
task "dic:s" => ["#{B}/tests.tsv", "#{B}/encode", "#{B}/yomi"] do
  sh({ "KANJI" => "0.5" }, RbConfig.ruby, "make/settle.rb", B, "128", SMALL.to_s, DICS["s"])
end

# ---- 測る ----
desc "人が付けた正解と比べる。COMMAND に、文を 1 行ずつ読んで読みを返すほかのプログラムも渡せる"
task score: ["#{B}/jsut.tsv", "#{B}/yomi"] do
  if ENV["COMMAND"] then ruby "eval/measure.rb", B, *ENV["COMMAND"].split
  else DICS.each_value { |dic| puts dic; ruby "eval/measure.rb", B, "#{B}/yomi", dic } end
end
