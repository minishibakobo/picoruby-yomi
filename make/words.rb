# frozen_string_literal: true
# NAIST-JDIC と UniDic-CSJ (Open JTalk 1.11 の辞書) を、活用しない語、活用する語の幹、活用の表に分ける。
# 使い方: ruby words.rb 辞書のフォルダ mozcの辞書のフォルダ 出す先
#   words0.tsv: 表記 id コスト 発音 下がり目 結合の規則 目安の頻度(小さいほどよく出る) 別の読みに負ける度合い 二語を続けて書いた語なら j
#   stems0.tsv: 幹 組 コスト 発音 下がり目(基本形での位置。0 は無し) 規則 目安の頻度
#   forms.tsv: 組 活用形 id 語尾 語尾の発音 コストの差 下がり目の有る語での位置 無い語での位置 (幹の拍数からの差。- は無し)
src, mozc, out = ARGV
Z2H = ->(s) { s.unicode_normalize(:nfkc) }
mora = ->(p) { p.count("ァ-ヴー") - p.count("ァィゥェォャュョヮ") }

# Mozc の語の重さ (BSD)。表記ごとに一番小さいもの
seen = {}
yomi = {}
Dir["#{mozc}/dictionary0*.txt"].each do |f|
  File.foreach(f, chomp: true) do |l|
    y, _, _, c, s = l.split("\t")
    c = c.to_i
    seen[s] = c if (seen[s] ||= c) > c
    k = s + "\t" + y
    yomi[k] = c if (yomi[k] ||= c) > c
  end
end
warn "mozc #{seen.size}"
# 同じ表記の別の読みより、どれだけ使われないか。Mozc に無い読みは 3000
pen = ->(s, read) { m = seen[s]; m ? [((yomi[s + "\t" + read.tr("ァ-ヶ", "ぁ-ゖ")] || m + 3000) - m), 6000].min : 0 }
# 「昔々 ムカシ:ムカシ 0/3:0/3」のように、語を続けて書いた項目を 1 語にする。下がり目は、前の語にあればそこ、無ければ次の語の目 (C2 なら次の語の頭)
join = lambda do |pron, acc, rule|
  ps, as = pron.split(":"), acc.split(":").map(&:to_i)
  done = 0
  a = 0
  ps.zip(as).each_with_index { |(p, x), i| a = done + (i.positive? && rule == "C2" ? 1 : x) if a.zero? && (x.positive? || (i.positive? && rule == "C2")); done += mora[p] }
  [ps.join, a.to_s]
end
joined = {}
IRREG = /カ変|サ変・スル|ラ変|文語|特殊|不変化|得|クレル|ラ行特殊|往/
best = {}
infl = Hash.new { |h, k| h[k] = {} }
%w[naist-jdic.csv unidic-csj.csv].each do |f|
  File.foreach("#{src}/#{f}", chomp: true) do |l|
    two = false
    s, id, _, cost, pos, g1, _, g3, ct, cf, orig, read, pron, acc, rule = l.split(",", -1)
    pron = pron.delete("’")
    if pron.include?(":")
      next if pos == "名詞" && cost.to_i == 49          # 英首相を「イギリス首相」と読むような、手で足された項目
      pron, acc = join[pron, acc, rule]
      rule = "*"
      read = read.delete(":")
      orig = orig.delete(":")
      two = true
    end
    next if pos != "記号" && pron !~ /\A[ァ-ヴー]+\z/
    next if s =~ /[，．＊]/ && s.size > 1
    s = Z2H[s].upcase
    id, cost = id.to_i, cost.to_i
    rule = "*" if rule.to_s !~ /[A-Z]/ || rule =~ /\A-?1\z/
    a = pron =~ /\A[ァ-ヴー]+\z/ ? acc.to_i : 0
    a = 0 if a > mora[pron]
    if ct == "*" || ct =~ IRREG || pos == "助動詞"
      k = [s, id, pron]
      joined[k] = true if two && !best[k]
      best[k] = [cost, a, rule, read] if !best[k] || best[k][0] > cost
    else
      # 幹と語尾に分けるため、見出し語 (原形、発音の幹の候補は後で決める) ごとに集める
      e = (infl[[pos + g1, ct, Z2H[orig].upcase]][cf] ||= [])
      e << [s, id, cost, pron, a, rule, read]
    end
  end
end
warn "活用しない #{best.size}, 見出し #{infl.size}"

# 活用の表。基本形の語尾の 1 字 (サ変は 2 字) を取ったものを幹とする
cut = ->(ct) { ct =~ /サ変/ ? 2 : 1 }
forms = Hash.new { |h, k| h[k] = Hash.new { |x, y| x[y] = Hash.new(0) } }
stems = {}
accs = Hash.new { |h, k| h[k] = Hash.new(0) }
diff = Hash.new { |h, k| h[k] = [] }
lost = Hash.new(0)
infl.each do |(p, ct, orig), fs|
  g = "#{p}:#{ct}"
  n = cut[ct]
  (fs["基本形"] || []).each do |s, _, cost, pron, a, rule, read|
    next unless s == orig && s.size > n
    st, sp = s[0...-n], pron[0...-n]
    next lost[:短い] += 1 if sp.empty?
    m = mora[pron]
    k = [st, g, sp]
    next if stems[k] && stems[k][0] <= cost
    stems[k] = [cost, a, rule, read]
    fs.each do |cf, es|
      es.each do |s2, id, c2, p2, a2, _|
        next unless s2.start_with?(st) && p2.start_with?(sp)
        e, ep = s2[n && st.size..], p2[sp.size..]
        next unless ep.size <= 4 && (e.empty? || e =~ /\A[ぁ-ゖー]+\z/)
        forms[g][cf][[id, e, ep]] += 1
        diff[[g, cf]] << c2 - cost
        kind = a.zero? ? 0 : (a == m - 1 ? 1 : 2)
        accs[[g, cf, kind]][a2.zero? ? nil : a2 - mora[sp]] += 1 if kind < 2
      end
    end
  end
end
warn "幹 #{stems.size}, 組 #{forms.size}, #{lost}"
top = ->(h) { h.max_by { _2 }&.first }
File.open("#{out}/forms.tsv", "w") do |o|
  forms.each do |g, cfs|
    cfs.each do |cf, h|
      id, e, ep = top[h]
      d = diff[[g, cf]].sort
      o.puts [g, cf, id, e, ep, d[d.size / 2], *[1, 0].map { |k| top[accs[[g, cf, k]]] || "-" }].join("\t")
    end
  end
end
hira = ->(s) { s.tr("ァ-ヶ", "ぁ-ゖ") }
# 頻度の目安。Mozc に表記と読みの組があればその重さ、表記だけなら +2000、無ければ辞書のコストから
fr = ->(s, read, cost) { yomi[s + "\t" + hira[read]] || (seen[s] && seen[s] + 2500) || 9000 + cost / 2 }
# 送り仮名の付いた語のうち、活用した形か、それに助詞の付いた形と同じ表記で、違う読みのものは、Mozc に無ければ除く (「食べに」をショクベニと読む名詞など)
PARTICLE = { "" => "", "に" => "ニ", "て" => "テ", "た" => "タ", "で" => "デ", "を" => "オ", "は" => "ワ", "が" => "ガ", "も" => "モ", "の" => "ノ", "と" => "ト", "ば" => "バ" }.freeze
used = Hash.new { |h, k| h[k] = {} }
stems.each_key { |st, g, sp| forms[g].each_value { |h| h.each_key { |_, e, ep| used[st + e][sp + ep] = true if (st + e).match?(/[ぁ-ん]\z/) } } if st.match?(/\p{Han}/) }
odd = lambda do |s, pron, read|
  next false if !s.match?(/\A\p{Han}.*[ぁ-ん]\z/) || yomi[s + "\t" + hira[read]]
  same = PARTICLE.filter_map { |p, pp| s.end_with?(p) && used.key?(b = s[0, s.size - p.size]) && used[b].keys.map { _1 + pp } }.flatten
  same.any? && !same.include?(pron)
end
before = best.size
best.delete_if { |(s, id, pron), (_, _, _, read)| id < 1378 && odd[s, pron, read] }
warn "変わった読みで除いた語 #{before - best.size}"
File.open("#{out}/words0.tsv", "w") { |o| best.sort.each { |(s, id, pron), (c, a, r, read)| o.puts [s, id, c, pron, a, r, fr[s, read, c], pen[s, read], joined[[s, id, pron]] ? "j" : ""].join("\t") } }
stem_end = forms.to_h { |g, h| [g, h["基本形"].empty? ? "" : top[h["基本形"]][1]] }
END_OF = forms.to_h { |g, h| [g, h.filter_map { |cf, x| i, e, = top[x]; [e, cf] if %w[基本形 連用形 連用タ接続 連用テ接続 未然形].include?(cf) }] }
File.open("#{out}/stems0.tsv", "w") do |o|
  stems.sort.each do |(s, g, sp), (c, a, r, read)|
    base = s + (g =~ /サ変・−(..)/ ? hira[$1] : "")
    f = END_OF[g].map { |e, _| seen[s + e] || 99_999 }.min
    f = 99_999 if f.nil?
    f = 9000 + c / 2 if f > 90_000
    o.puts [s, g, c, sp, a, r, f, pen[s + (stem_end[g] || ""), read]].join("\t")
  end
end
