# frozen_string_literal: true
# 縮めた辞書を確かめる言葉の一覧を作る。使い方: ruby tests.rb 作業フォルダ mozcの辞書のフォルダ
#   tests.tsv: 見込みの対数 読ませる文 縮めない辞書の答え その時に選ばれた語の番号... 辞書の語ならその番号
#   辞書の語と、辞書には無いが Mozc に有る続いた言葉 (文字化け、市民病院)。縮めない辞書で正しく読める物だけ
#   辞書の名詞は、前後の語を変えて 2 度か 3 度読ませ、見込みを等分する。「小麦」は「この小麦を」では正しくても、「、小麦の」でショームギになることがある
require "open3"
b, mozc = ARGV
LOW = [-1.0, -2.5].freeze     # これより見込みの低い語、続いた言葉は調べない
PART = [Math.log(0.5), Math.log(1 / 3.0)].freeze
ends, gid = {}, {}
File.foreach("#{b}/forms.tsv", chomp: true) { |l| g, cf, _, e, ep = l.split("\t"); gid[g] ||= gid.size; ends[gid[g]] = [e, ep] if cf == "基本形" }
sc = File.readlines("#{b}/score.tsv").to_h { a = _1.split("\t"); [a[0].to_i, a[1].to_f] }
# Mozc の重さと見込みの関係を、ふつうの名詞とサ変の名詞で調べておく
kind = File.readlines("#{b}/c128.tsv").to_h { _1.split("\t").first(2).map(&:to_i) }.values_at(1345, 1343)
place = File.foreach("#{b}/c128.tsv").to_h { _1.split("\t").first(2).map(&:to_i) }.values_at(*File.foreach("#{b}/ids.tsv").filter_map { _1.to_i if _1.include?("固有名詞,地域") })
near = kind.to_h { [_1, Hash.new { |h, k| h[k] = [] }] }
rows, have = [], {}
File.foreach("#{b}/entries.tsv", chomp: true) do |l|
  i, s, t, k, _, pr, _, _, f, = l.split("\t")
  i, k = i.to_i, k.to_i
  e = t == "1" ? ends[k] : ["", ""]
  have[s] = true
  next if e.nil? || pr.empty?
  have[s + e[0]] = true
  near[k][f.to_i / 250] << sc[i] if t == "0" && near[k]
  next if sc[i] < LOW[0] || s.size < 2
  if t == "1" then rows << [sc[i], s + e[0], pr + e[1], i]
  else
    # 漢字で終わる語は、後ろに漢字が続く時も確かめる。「渋谷」は 1 字ずつの読みで正しくても、渋 + 谷区 に切れることがある
    use = ["この#{s}を", "、#{s}の"]
    use << "この#{s}#{place.include?(k) ? "区" : "店"}を" if s.match?(/\p{Han}\z/)
    use.each { rows << [sc[i] + PART[use.size - 2], _1, pr, i] }
  end
end
words = rows.size
mid = near.transform_values { |h| h.transform_values { |v| v.sort[v.size / 2] } }
more = {}
Dir["#{mozc}/dictionary0*.txt"].sort.each do |file|
  File.foreach(file, chomp: true) do |l|
    y, a, z, c, s = l.split("\t")
    next if have[s] || s.size > 12 || !s.match?(/\p{Han}/) || s.match?(/[^\p{Han}々ぁ-んァ-ヶー]/)
    k = z == "1841" || a == "1841" ? kind[1] : a == "1851" ? kind[0] : next
    c = c.to_i
    v = mid[k][c / 250] or next
    more[s] = [v, y, c] if v >= LOW[1] && (!more[s] || more[s][2] > c)
  end
end
more.sort.each { |s, (v, y, _)| rows << [v, "この#{s}を", y.tr("ぁ-ゖ", "ァ-ヶ")] }
text = rows.map { "#{_1[1]}\n" }.join
lab = ["#{b}/lab", "#{b}/k128.lab", "-j", "#{b}/kanji.tsv", "-c", "7000", "1000"]
ans, ids = [[], ["-e"]].map { |x| Thread.new { Open3.capture2(*lab, *x, stdin_data: text, err: File::NULL)[0].force_encoding("UTF-8").lines(chomp: true) } }.map(&:value)
# 「キュウ」と「キュー」のような書き方の違いは、同じとみなす
long = ->(s) { s.tr("ヂヅ", "ジズ").gsub(/(?<=[ウクスツヌフムユルグズブプュオコソトノホモヨロゴゾドボポョ])ウ|(?<=[エケセテネヘメレゲゼデベペェ])イ|(?<=[オコソトノホモヨロゴゾドボポョ])オ/, "ー") }
seen = {}
n = [0, 0]
File.open("#{b}/tests.tsv", "w") do |o|
  rows.each_with_index do |(v, t, pr, own), i|
    k = ans[i].delete("'/_。")
    next if seen[t] || !(i < words ? k.include?(pr.tr("ヂヅ", "ジズ")) : long[k] == long["コノ#{pr}オ"] || long[k] == long["コノ#{pr}ヲ"])
    seen[t] = true
    n[i < words ? 0 : 1] += 1
    o.puts [v.round(3), t, ans[i], ids[i].split.select { _1.to_i >= 0 }.join(" "), own].join("\t")
  end
end
warn "確かめる言葉: 辞書の語 #{n[0]}、続いた言葉 #{n[1]}"
