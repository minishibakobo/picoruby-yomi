# frozen_string_literal: true
# 語の表を、試し用のエンジン (make/c/lab.c) が読む形にまとめる。縮めない形。
# 使い方: ruby pack.rb 作業フォルダ matrix.bin 出力 [id の組分け.tsv [alone.rb の出した表]]
b, mat, out, cmap, alone = ARGV
ALONE = alone ? File.readlines(alone, chomp: true).to_h { a = _1.split("\t"); [a[0, 2], a[2].to_i] } : {}
LAMBDA = ENV.fetch("LAMBDA", "0.5").to_f
ids = File.readlines("#{b}/ids.tsv", chomp: true).map { _1.split("\t") }.map { |i, f, n| [i.to_i, f.to_i, n] }
m = File.binread(mat)
rs, ls = m[0, 4].unpack("S<2")
raise unless rs == ls
map = cmap ? File.readlines(cmap, chomp: true).to_h { _1.split("\t").first(2).map(&:to_i) } : (0...rs).to_h { [_1, _1] }
bias = cmap ? File.readlines(cmap, chomp: true).to_h { a = _1.split("\t").map(&:to_i); [a[0], a[2]] } : Hash.new(0)
flags = Array.new(cmap ? map.values.max + 1 : rs, 0)
ids.each { |i, f, _| flags[map[i]] = f if map[i] }
KANA = ->(s) { s.codepoints.map { |c| c - 0x30A0 }.pack("C*") }
CAT = %w[名詞 動詞 形容詞 助詞 助動詞].freeze
def rule(r)
  t = Array.new(6, 0)
  return t if r == "*"
  op = ->(x) { n, a = x.split("@"); [%w[F1 F2 F3 F4 F5 C1 C2 C3 C4 C5 P1 P2 P6 P14 P13 P4].index(n) || 0, (a || 0).to_i].then { |o, v| o << 4 | (v & 15) } }
  if r.include?("%")
    r.scan(%r{(名詞|動詞|形容詞|助詞|特殊助動詞)%?([FCP]\d+(?:@-?\d+)?)}).reverse_each do |p, x|
      CAT.each_with_index { |c, i| t[i] = op[x] if c.include?(p) || (p == "動詞" && c == "助動詞") }
    end
  else t.map! { op[r] }
  end
  t
end
rules = {}
rid = ->(r) { rules[rule(r)] ||= rules.size }
rid["*"]
forms = File.readlines("#{b}/forms.tsv", chomp: true).map { _1.split("\t") }.reject { |g, cf, *| cf =~ /促音便|\A\*|体言接続特殊２|文語基本形|体言接続\z|未然ヌ|命令ｙｏ/ }.group_by(&:first)
gid = forms.keys.each_with_index.to_h
ents = []
FIX = File.readlines("#{__dir__}/fix.tsv", chomp: true).reject { _1.start_with?("#") }.to_h { a = _1.split("\t"); [a[0, 2], a[2].to_i] }
File.foreach("#{b}/words.tsv", chomp: true) do |l|
  s, id, c, pr, a, r, f, pen, two = l.split("\t")
  id = id.to_i
  next if two && !ALONE.key?([s, pr])
  # つなぎの言葉 (id 2) は、は と へ を ワ と エ に読み違える「えへへ」「あはは」の類だけ入れる
  next if (id == 2 && !s.match?(/\A.*[はへ].*[はへっー]|[はへ]ー?\z/)) || (id == 2 && s.size == 1) || s =~ /\A[0-9]\z/ || (s.size > 1 && s =~ /[0-9]/)
  next if s.empty? || s.size > 30 || s.codepoints.max > 0xFFFF || pr.size > 40
  k = pr =~ /\A[ァ-ヴー]+\z/
  ents << [s, 0, map[id], c.to_i + bias[id] + (FIX[[s, pr]] || ALONE[[s, pr]] || 0) + (pen.to_i * LAMBDA).round, k ? pr : "", a.to_i, rid[r], f.to_i, k ? 0 : 1]
end
File.readlines("#{__dir__}/extra.tsv", chomp: true).reject { _1.start_with?("#") }.each do |l|
  s, id, c, pr, a, r = l.split("\t")
  ents.reject! { |e| e[0] == s && e[1].zero? }
  ents << [s, 0, map[id.to_i], c.to_i + bias[id.to_i], pr, a.to_i, rid[r], 1000, 0]
end
File.foreach("#{b}/stems.tsv", chomp: true) do |l|
  s, g, c, pr, a, _, f, pen = l.split("\t")
  next unless gid[g]
  next if s.size > 30 || s.codepoints.max > 0xFFFF
  ents << [s, 1, gid[g], c.to_i + (pen.to_i * LAMBDA).round, pr, a.to_i, 0, f.to_i, 0]
end
ents.sort_by! { |e| [e[0], e[1], e[2], e[3]] }
o = +"".b
o << [flags.size, rules.size, gid.size, ents.size].pack("L<4") << [1345, 5, 1355, 0, 1343].map { map[_1] }.pack("L<5") << flags.pack("L<*")
if cmap then o << File.binread("#{cmap}.mat") else o << m[4..] end
o << rules.keys.flatten.pack("C*")
gid.each_key do |g|
  fs = forms[g]
  o << [fs.size].pack("L<")
  fs.each do |_, _, id, e, ep, d, x, y|
    u = e.codepoints
    o << [map[id.to_i], d.to_i + bias[id.to_i], u.size, *(u + [0] * 4).first(4), ep.size].pack("S<s<S<S<4S<") << KANA[ep].ljust(4, "\0")
  end
end
ents.each do |s, t, k, c, pr, a, r, f, sil|
  u = s.codepoints
  o << [u.size, t, k, c, a, r, [f, 65_535].min, pr.size].then { |x| x[3] = x[3].clamp(-32_000, 32_000); x }.pack("CCS<s<CCS<C") << u.pack("S<*") << KANA[pr]
end
File.binwrite(out, o)
File.write("#{b}/entries.tsv", ents.each_with_index.map { |e, i| [i, *e].join("\t") + "\n" }.join)
warn "#{ents.size} 語, 規則 #{rules.size}, 組 #{gid.size}, 文脈 #{flags.size}"
