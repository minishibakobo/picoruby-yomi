# frozen_string_literal: true
# 漢字 1 字ごとの、辞書に無い時の読み。使い方: ruby kanji.rb 作業フォルダ -> kanji.tsv: 字 熟語での読み 1 字だけの時の読み 重み 2 字の名詞の始めでの読み 終わりでの読み 相手を 1 字での読みにするか (1 始めの字の時、2 終わりの字の時)
# 熟語での読みは、辞書の語の読みを書く時の 1 番目。辞書に無い 2 字の熟語は、始めと終わりで別の読みにできる (板塀 の 板 はイタ、鉄板 の 板 はバン)
b = ARGV[0]
# 手で足した語は、必ず残すために見込みを大きくしてあるので、数えない (「時間前」で、霊前 や 前人 の 前 までマエになる)
HAND = File.readlines("#{__dir__}/extra.tsv", chomp: true).to_h { [_1.split("\t")[0], true] }
w = File.readlines("#{b}/score.tsv", chomp: true).to_h { a = _1.split("\t"); [a[0].to_i, Math.exp(a[1].to_f)] }
al = File.readlines("#{b}/aligned.txt", chomp: true)
i = -1
c = [Hash.new { |h, k| h[k] = Hash.new(0.0) }, Hash.new { |h, k| h[k] = Hash.new(0.0) }]
pair = [Hash.new { |h, k| h[k] = Hash.new(0.0) }, Hash.new { |h, k| h[k] = Hash.new(0.0) }]
two = []
acc = Hash.new { |h, k| h[k] = Hash.new(0.0) }
kj = ->(x) { x && x.ord.then { |o| (o >= 0x3400 && o <= 0x9FFF) || o == 0x3005 } }
File.foreach("#{b}/entries.tsv", chomp: true) do |l|
  a = l.split("\t")
  next if a[5].empty?
  s, r = al[i += 1].split("\t", 2)
  next if s == "々" || HAND[s]
  r = r.split("|", -1)
  q = w[a[0].to_i]
  s.each_char.with_index { |x, j| next unless kj[x]; k = kj[s[j + 1]] || (j.positive? && kj[s[j - 1]]) ? 0 : 1; c[k][x][r[j]] += q }
  # よく使う語は辞書に入るので、1 語の重みは 3 まで
  if a[2] == "0" && s.size == 2 && kj[s[0]] && kj[s[1]] && q > 0.08 then pair.each_index { |x| pair[x][s[x]][r[x]] += [q, 3].min unless r[x].empty? }; two << [s, r.join, [q, 3].min] end
  if a[2] == "0" && s.size == 2 && kj[s[0]] && kj[s[1]] then m = a[5].count("^ァィゥェォャュョヮ"); acc[[2, m]][a[6].to_i] += q end
  if a[2] == "0" && s.size > 2 && s =~ /\A[ァ-ヴー]+\z/ then m = a[5].count("^ァィゥェォャュョヮ"); acc[["カ", m]][a[6].to_i - m] += q end
end
acc.sort_by { _1.join }.each { |k, v| t = v.values.sum; warn "#{k} #{v.sort_by { -_2 }.first(4).map { |x, y| "#{x}:#{(100 * y / t).round}%" }.join(" ")}" }
read = (c[0].keys | c[1].keys).to_h do |x|
  a, z = [0, 1].map { |i| c[i][x].max_by { _2 }&.first }
  usual = [a, z].compact.find { !_1.empty? }
  [x, [a || z, z || a, *pair.map { |h| r, n = h[x].max_by { _2 }; r && n > h[x][usual] + 0.3 ? r : usual }]]
end
# src/number.h の y_join と同じ、つなぎ目の音
join = lambda do |x, y|
  next x + y if x.size < 2
  if x[-1] == "ツ" && "ハヒフヘホ".include?(y[0]) then x[..-2] + "ッ" + y.sub(/\A./) { _1.tr("ハヒフヘホ", "パピプペポ") }
  elsif (x[-1] == "ツ" || x[-1] == "チ") && "カキクケコサシスセソタチツテト".include?(y[0]) || x[-1] == "ク" && "カキクケコ".include?(y[0]) then x[..-2] + "ッ" + y
  else x + y end
end
gain = [Hash.new(0.0), Hash.new(0.0)]
two.each do |s, r, q|
  f, l = read[s[0]], read[s[1]]
  next if (f + l).any? { _1.to_s.empty? }
  now = join[f[2], l[3]] == r ? 1 : 0
  gain[0][s[0]] += q * ((join[f[2], l[1]] == r ? 1 : 0) - now)
  gain[1][s[1]] += q * ((join[f[1], l[3]] == r ? 1 : 0) - now)
end
File.open("#{b}/kanji.tsv", "w") do |o|
  read.each { |x, r| o.puts [x.ord, *r[0, 2], (c[0][x].values.sum + c[1][x].values.sum).round(3), *r[2, 2], (gain[0][x] > 0.3 ? 1 : 0) + (gain[1][x] > 0.3 ? 2 : 0)].join("\t") }
end
