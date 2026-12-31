# frozen_string_literal: true
# 辞書の語を、それだけと、名詞の後ろに置いた形で読ませ、違う読みになる語を探す。使い方: ruby alone.rb 作業フォルダ 出力
#   出力: 表記 発音 選ばれやすさに足す数。漢字を 1 字ずつに分けた読みに負ける語 (包み紙→ツツミシ) を、勝つまで 500 ずつ下げる
b, out = ARGV
STEP, MOST, MARGIN = 500, 6000, 300
lab = File.binread("#{b}/k0.lab")
nk, nr, ng, ne = lab.unpack("L<4")
at = 36 + nk * 4 + nk * nk * 2 + nr * 6
ng.times { at += 4 + lab[at, 4].unpack1("L<") * 20 }
place = Array.new(ne) { u, p = lab.getbyte(at), lab.getbyte(at + 10); at += 11 + u * 2 + p; at - 7 - u * 2 - p }   # 重さの置き場
raise "k0.lab の形が違う" unless at == lab.bytesize
index = Hash.new { |h, k| h[k] = [] }
File.foreach("#{b}/entries.tsv", chomp: true) { |l| i, s, t, _, _, pr, = l.split("\t"); index[[s, pr]] << i.to_i if t == "0" }
words = Hash.new { |h, k| h[k] = [] }
File.foreach("#{b}/words.tsv", chomp: true) { |l| a = l.split("\t"); words[a[0]] << a if a[0].size > 1 && a[0].match?(/\p{Han}/) }
verbs = {}
ends = Hash.new { |h, k| h[k] = [] }
File.foreach("#{b}/forms.tsv", chomp: true) { |l| a = l.split("\t"); ends[a[0]] << a[3] }
File.foreach("#{b}/stems.tsv", chomp: true) { |l| s, g, = l.split("\t"); ends[g].each { verbs[s + _1] = true } }
# 「十分」「何分」のように、数と数え方でも読める語は、文によるので動かさない
count = words.values.flatten(1).filter_map { _1[0] if _1[1] == "1360" }.to_h { [_1, true] }
File.foreach("#{b}/words.tsv", chomp: true) { |l| a = l.split("\t", 3); count[a[0]] = true if a[1] == "1360" }
count["つ"] = true
number = ->(s) { s.match?(/\A[一二三四五六七八九十百千万億何数]./) && (count[s[1..]] || count[s[1..].delete_suffix("目")]) }
# 「キュウ」と「キュー」のような書き方の違いは、同じとみなす
long = ->(s) { s.gsub(/(?<=[ウクスツヌフムユルグズブプュオコソトノホモヨロゴゾドボポョ])ウ|(?<=[エケセテネヘメレゲゼデベペェ])イ/, "ー") }
two, one = words.values.flatten(1).partition { _1[8] == "j" }
# よく使われる名詞と副詞で、その表記の一番ふつうの読みのもの。活用した形と同じ表記 (怒り、入り) は、文による
one = one.select { |s, id, _, _, _, _, f, pen, _| %w[1340 1343 1345 1347 1375].include?(id) && pen == "0" && f.to_i < 9000 && s.match?(/\A[\p{Han}々]/) && !verbs[s] && !number[s] }.uniq { [_1[0], _1[3]] }
read = lambda do |texts|
  File.binwrite("#{b}/alone.lab", lab)
  File.write("#{b}/alone.txt", texts.join("\n") + "\n")
  IO.popen(["#{b}/lab", "#{b}/alone.lab"], in: "#{b}/alone.txt", err: File::NULL) { _1.read.force_encoding("UTF-8") }.lines(chomp: true).map { |l| l.delete("'/_。") }
end
bad = lambda do |ws|
  got = read[ws.flat_map { |w| [w[0], "テスト#{w[0]}"] }].each_slice(2)
  ws.zip(got).reject { |w, (x, y)| rs = words[w[0]].map { long[_1[3]] }; rs.include?(long[x]) && rs.include?(long[y.delete_prefix("テスト")]) }.map(&:first)
end
need = bad[two].to_h { |w| [w, 0] }
left = bad[one]
first = left.size
delta = Hash.new(0)
won = {}
until left.empty?
  left.each { |w| delta[w] -= STEP; index[[w[0], w[3]]].each { |i| lab[place[i], 2] = [lab[place[i], 2].unpack1("s<") - STEP].pack("s<") } }
  still = bad[left].to_h { [_1, true] }
  left.each { |w| won[w] = delta[w] - MARGIN unless still[w] }
  left = left.select { still[_1] && delta[_1] > -MOST }
end
File.write(out, need.merge(won).map { |w, d| "#{w[0]}\t#{w[3]}\t#{d}\n" }.join)
warn "続けて書いた語 #{need.size}/#{two.size}、選ばれやすくした語 #{won.size}/#{first}"
