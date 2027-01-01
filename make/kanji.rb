# frozen_string_literal: true
# 漢字 1 字ごとの、辞書に無い時の読み。使い方: ruby kanji.rb 作業フォルダ -> kanji.tsv: 字 熟語での読み 1 字だけの時の読み 重み
b = ARGV[0]
# 手で足した語は、必ず残すために見込みを大きくしてあるので、数えない (「時間前」で、霊前 や 前人 の 前 までマエになる)
HAND = File.readlines("#{__dir__}/extra.tsv", chomp: true).to_h { [_1.split("\t")[0], true] }
w = File.readlines("#{b}/score.tsv", chomp: true).to_h { a = _1.split("\t"); [a[0].to_i, Math.exp(a[1].to_f)] }
al = File.readlines("#{b}/aligned.txt", chomp: true)
i = -1
c = [Hash.new { |h, k| h[k] = Hash.new(0.0) }, Hash.new { |h, k| h[k] = Hash.new(0.0) }]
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
  if a[2] == "0" && s.size == 2 && kj[s[0]] && kj[s[1]] then m = a[5].count("^ァィゥェォャュョヮ"); acc[[2, m]][a[6].to_i] += q end
  if a[2] == "0" && s.size > 2 && s =~ /\A[ァ-ヴー]+\z/ then m = a[5].count("^ァィゥェォャュョヮ"); acc[["カ", m]][a[6].to_i - m] += q end
end
acc.sort_by { _1.join }.each { |k, v| t = v.values.sum; warn "#{k} #{v.sort_by { -_2 }.first(4).map { |x, y| "#{x}:#{(100 * y / t).round}%" }.join(" ")}" }
File.open("#{b}/kanji.tsv", "w") do |o|
  (c[0].keys | c[1].keys).each do |x|
    a, z = c[0][x].max_by { _2 }&.first, c[1][x].max_by { _2 }&.first
    o.puts [x.ord, a || z, z || a, (c[0][x].values.sum + c[1][x].values.sum).round(3)].join("\t")
  end
end
