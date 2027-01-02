# frozen_string_literal: true
# 残す語を決めて、縮めた辞書 yomi.dic を作る。
# 使い方: ruby make.rb 作業フォルダ 組分けの数 語の数 出力 [アクセントだけの違いの重み]
b, kn, n, out, wa = ARGV
n = n.to_i; wa = (wa || -1).to_f
lab = File.binread("#{b}/k#{kn}.lab")
nk, nr, ng, = lab.unpack("L<4")
ids = lab[16, 20].unpack("L<5")
at = 36
STEP = (ENV["STEP"] || 256).to_i
flags = lab[at, nk * 4].unpack("L<*"); at += nk * 4
mat = lab[at, nk * nk * 2].unpack("s<*"); at += nk * nk * 2
rules = lab[at, nr * 6]; at += nr * 6
forms = Array.new(ng) { m = lab[at, 4].unpack1("L<"); at += 4; Array.new(m) { x = lab[at, 20].unpack("S<s<S<S<4S<C4"); at += 20; x } }
raise "組が多い" if nk + ng > 256 || nr > 64

sc = File.readlines("#{b}/score.tsv").to_h { a = _1.split("\t"); [a[0].to_i, a[1].to_f] }
kept = File.readlines("#{b}/#{ENV["KEPT"] || "kept.txt"}").map { _1.split.map(&:to_i) }.sort_by { |i, o| -(sc[i] + o * wa) }.first(n).to_h { |i, _| [i, true] }
al = File.readlines("#{b}/aligned.txt", chomp: true)
j = -1
KJ = ->(o) { o >= 0x4E00 && o <= 0x9FFF }
MORA = ->(s) { s.count("^ァィゥェォャュョヮ") }
# settle.rb が決めた、重さの端数をどちらへ丸めるかの直し
NUDGE = ENV["NUDGE"] ? File.readlines("#{b}/#{ENV["NUDGE"]}").to_h { _1.split.map(&:to_i) } : {}
SOFT = ->(s) { s.tr("ヂヅ", "ジズ") }
ents = []
File.foreach("#{b}/entries.tsv", chomp: true) do |l|
  i, s, t, k, c, pr, a, r, = l.split("\t")
  seg = pr.empty? ? nil : al[j += 1].split("\t", 2)[1].split("|", -1)
  next unless kept[i.to_i]
  next if s.size > 15 || s.codepoints.any? { |o| o >= 0x3400 && o < 0x4E00 }
  ents << [s, t.to_i, k.to_i, c.to_i, pr, a.to_i, r.to_i, seg, NUDGE[i.to_i] || 0]
end
# 漢字の読みの一覧
base = File.readlines("#{b}/kanji.tsv", chomp: true).map { _1.split("\t") }.to_h { |c, x, y, w, f, l, m| [c.to_i, [x, y, w.to_f, f, l, m.to_i]] }
use = Hash.new { |h, k| h[k] = Hash.new(0) }
ents.each { |e| e[7]&.each_with_index { |r, i| o = e[0][i].ord; use[o][r] += 1 if KJ[o] } }
limit = (ENV["KANJI"] || 0.02).to_f
all = (use.keys + base.select { |c, x| KJ[c] && x[2] >= limit }.keys).uniq.sort
KID = all.each_with_index.to_h
yomi = all.to_h do |c|
  x, y, = base[c]
  x = x[0, 5]; y = y[0, 5]
  l = [x, y] + use[c].sort_by { |r, q| [-q, r] }.map(&:first).first(11) + base[c][3, 2].compact
  [c, (l[0, 1] + l[1..].uniq.reject { |r| r == x && l[1] != x }).then { |z| z[1] == x ? z : z }.select { _1.size <= 5 }.first(15)]
end
OTHER = ents.flat_map { |e| e[0].codepoints.reject { |o| KJ[o] || (o >= 0x3041 && o <= 0x3096) || (o >= 0x30A1 && o <= 0x30FC && o != 0x30FB) } }.tally.sort_by { -_2 }.first(127).map(&:first).sort
OI = OTHER.each_with_index.to_h
CH = lambda do |o|
  if o >= 0x3041 && o <= 0x3096 then [1, o - 0x3040]
  elsif o >= 0x30A1 && o <= 0x30FC && o != 0x30FB then [2, o - 0x30A0]
  elsif KJ[o] then [3, KID[o]]
  else [4, OI[o]] end
end
KN = ->(s) { s.codepoints.map { _1 - 0x30A0 } }
esc = irr = 0
rows = ents.filter_map do |s, t, k, c, pr, a, r, seg, nudge|
  cs = s.codepoints.map { CH[_1] }
  next if cs.any? { _2.nil? }
  m = MORA[pr]
  kata = cs[0][0] == 2 && cs[-1][0] == 2
  # 対する のように、幹の次の拍で下がる動詞は 14 と書く (0 は、下がらない語)
  acc = a.zero? ? 0 : (t == 1 || kata ? m - a + 1 : a)
  acc = 14 if t == 1 && a == m + 1
  acc = 0 if acc > 14 || acc.negative?
  q = ((c + 2048) / STEP.to_f).round.+(nudge).clamp(0, 63)
  seg = nil if seg && seg.size != s.size
  bad = seg.nil? && !pr.empty?
  rk = seg.nil? ? cs.map { [0] } : s.each_char.with_index.map do |x, i|
    g = seg[i]
    case cs[i][0]
    when 1
      z = SOFT[x.tr("ぁ-ゖ", "ァ-ヶ")]
      if g == z then [0]
      elsif g == "ー" && "うい".include?(x) && i.positive? then [1]
      elsif { "は" => "ワ", "へ" => "エ", "を" => "オ" }[x] == g then [1]
      else bad = true end
    when 2 then g == SOFT[x] ? [0] : (bad = true)
    when 3
      y = yomi[s[i].ord].index(g)
      y ? [y] : (esc += 1; [15, g.size, *KN[g]])
    else bad = true
    end
  end
  irr += 1 if bad && !pr.empty?
  # 発音の無い語 (記号) は、長さ 0 の直書き
  tail = pr.empty? || bad ? [1, pr.size, *KN[pr]] : [0, *rk.flatten]
  next if pr.size > 31
  [cs, [cs.size, *cs.flatten, t == 1 ? nk + k : k, q, acc, r, *tail]]
end
rows.sort_by! { |cs, v| [cs, v[1 + cs.size * 2 + 1]] }
pos = ->(f) { p = f & 15; p == 1 ? (f[4 + 14] == 1 || f[4 + 5] == 1 || f[4 + 6] == 1 ? 1 : 0) : 3 }
# 下の 2 ビットは語の種類、上の 6 ビットは、その組でいちばん多い重さ
usual = rows.group_by { |_, v| v[1 + v[0] * 2] }.transform_values { |x| x.map { |_, v| v[2 + v[0] * 2] }.tally.max_by { |q, m| [m, -q] }[0] }
kg = (flags.map { pos[_1] } + [2] * ng).each_with_index.map { |x, i| x | (usual[i] || 0) << 2 }
at = all.to_h { |c| [c, base[c][3, 2].map { |r| yomi[c].index(r) || 0 } << base[c][5]] }
txt = [kg.size, *kg, all.size, *all.flat_map { |c| y = yomi[c]; [y.size, *y.flat_map { |r| [r.size, *KN[r]] }, *at[c]] }, rows.size].join(" ") + "\n" + rows.map { _2.join(" ") + "\n" }.join

T = "#{b}/enc#{$$}"
File.write("#{T}.txt", txt)
system(ENV.fetch("ENCODE"), "#{T}.txt", "#{T}.bin", ENV["BLOCK"] || "60") or abort
warn "直書きの読み #{irr} 語, 一覧に無い漢字の読み #{esc}"
# 頭: "YOMI" 版 組 群 規則 ids[4] ほかの字の数、全体の大きさ
fl = flags.uniq
o = +"YOMI".b
o << [4, nk, ng, nr, fl.size, OTHER.size, *ids, STEP / 64].pack("C12")
o << "\0" * 4   # 全体の大きさ。最後に入れる
o << fl.pack("L<*") << flags.map { fl.index(_1) }.pack("C*") << kg.pack("C*")
m8 = mat.map { ((_1) / 64.0).round.clamp(-127, 127) }
warn "重さの表で切った数 #{mat.count { _1.abs > 127 * 64 }}"
o << m8.pack("c*") << rules
# 活用: 組ごとの数と、語尾 (仮名の番号)、語尾の発音、文脈、重さの差
fb = +"".b
fo = forms.map do |fs|
  s = fb.bytesize
  fs.each do |k, d, sn, *r|
    e = r[0, sn]; pn = r[4]; ep = r[5, pn]
    fb << [k, (d / 64.0).round.clamp(-128, 127), sn << 4 | pn, *e.map { _1 - 0x3040 }, *ep].pack("CcC*")
  end
  [s, fs.size]
end
o << fo.flat_map { |s, c| [s & 255, s >> 8, c] }.pack("C*") << [fb.bytesize].pack("S<") << fb
o << OTHER.pack("S<*")
bits = Array.new((0xA000 - 0x4E00) / 8, 0)
all.each { |c| x = c - 0x4E00; bits[x >> 3] |= 1 << (x & 7) }
o << bits.pack("C*")
acc = 0
o << bits.each_slice(32).map { |x| v = acc; acc += x.sum { _1.digits(2).sum }; v }.pack("S<*")
head = o.bytesize
o << "\0" * (-o.bytesize % 4)
o << File.binread("#{T}.bin") << "\0" * 4   # 終わりの 4 つは、最後の塊を読む時の先読みの分
o[16, 4] = [o.bytesize].pack("L<")
File.binwrite(out, o)
warn "#{out}: 全部で #{o.bytesize} B (うち品詞、規則、字の表 #{head} B)"
File.delete("#{T}.txt", "#{T}.bin")
