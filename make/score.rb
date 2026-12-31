# frozen_string_literal: true
# 語ごとに、文に出る回数の見込みを付ける。使い方: ruby score.rb 作業フォルダ
#   score.tsv: 番号 見込みの対数。Mozc の語の重さを、品詞ごとに手元の文 (CC0 の例文) での出方に合わせ、実際に出た回数を足したもの
b = ARGV[0]
# 有名な地名や人名は、手元の文に出なくても残す。単位の記号と、手で足した語も残す
EXTRA = File.readlines("#{__dir__}/extra.tsv", chomp: true).to_h { [_1.split("\t")[0], true] }
n = Hash.new(0)
File.foreach("#{b}/used.txt") { |l| l.split.each { |i| n[i.to_i] += 1 if i.to_i >= 0 } }
fl = File.readlines("#{b}/ids.tsv", chomp: true).to_h { a = _1.split("\t"); [a[0].to_i, a[2].split(",").first(4).join(",")] }
cm = File.readlines("#{b}/c128.tsv", chomp: true).group_by { _1.split("\t")[1].to_i }.transform_values { |v| fl[v.first.to_i] }
ent = File.readlines("#{b}/entries.tsv", chomp: true).map { |l| a = l.split("\t"); [a[0].to_i, a[1], a[2] == "1" ? "幹#{a[3]}" : cm[a[3].to_i], a[8].to_i] }
out = []
ent.group_by { _1[2] }.each do |g, es|
  tot = es.sum { n[_1[0]] }
  best = [300, 400, 500, 650, 800, 1000, 1300, 1700].map do |tau|
    z = es.sum { Math.exp(-_1[3] / tau.to_f) }
    [es.sum { |e| n[e[0]] * (-e[3] / tau.to_f - Math.log(z)) }, tau, z]
  end.max
  _, tau, z = best
  tau, z = 500, es.sum { Math.exp(-_1[3] / 500.0) } if tot < 20
  warn format("%-28s 語 %6d 出た %7d tau %d", g, es.size, tot, tau) if es.size > 1500
  es.each { |i, s, _, f| m = (tot + 0.5) * Math.exp(-f / tau.to_f) / z; m = [m, 6 * Math.exp((2200 - f) / 600.0)].max if g.include?("固有名詞"); m = [m, 2.0].max if g.include?("助数詞") && s =~ /\A[A-Z%℃°]+\z/; m = 1000 if EXTRA[s]; out << [i, Math.log(m + 0.5 * n[i]).round(3), s] }
end
File.write("#{b}/score.tsv", out.map { _1.join("\t") + "\n" }.join)
