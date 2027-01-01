# frozen_string_literal: true
# UniDic 2.1.2 (BSD) の辞書から、語ごとの下がり目と結合の規則を取り出す。使い方: ruby unidic.rb unidic-lite の tar.gz 出力
#   出力: 表記 発音 種類 下がり目 規則 (動詞と形容詞は終止形だけ)
#   同じ表記と発音の語が 2 つ有る時や、下がり目がいくつか有る時は、選ばれやすい語の、始めに書いてある方から順に、コンマで並べる
require "rubygems/package"
require "zlib"
src, out = ARGV
dic = nil
Zlib::GzipReader.open(src) { |z| Gem::Package::TarReader.new(z) { |t| t.each { |e| dic = e.read if e.full_name.end_with?("/dicdir/sys.dic") } } }
abort "sys.dic が無い" unless dic
# MeCab の辞書: 72 バイトの頭、探す表、語 (16 バイトずつ)、説明の文字
_, _, _, count, _, _, tree, words, texts = dic.unpack("L<9")
text = dic.byteslice(72 + tree + words, texts)
KIND = { "名詞" => "名", "代名詞" => "名", "形状詞" => "名", "接尾辞" => "尾", "接頭辞" => "頭", "動詞" => "動", "形容詞" => "形", "副詞" => "副", "連体詞" => "体", "接続詞" => "接", "感動詞" => "感", "助詞" => "助", "助動詞" => "動助" }.freeze
seen = {}
count.times.map { |i| dic.byteslice(72 + tree + i * 16 + 6, 6).unpack("s<L<") }.uniq(&:last).sort.each do |_, at|
  l = text.byteslice(at, text.index("\0".b, at) - at).force_encoding("UTF-8")
  # 下がり目が "0,2" のような語は、引用符で囲んである
  a = l.scan(/"[^"]*"|[^,]+/)
  k = KIND[a[0]] or next
  k = "固" if a[1] == "固有名詞"
  k = "数" if a[1] == "数詞"
  k = "助数" if a[2] == "助数詞"
  next if %w[動 形].include?(k) && a[5] != "終止形-一般"
  acc = a[23].to_s.scan(/\d+/)
  rule = a[24].to_s.delete('"')
  s = a[8].unicode_normalize(:nfkc).upcase
  next if s.empty? || a[9] !~ /\A[ァ-ヴー]+\z/ || (acc.empty? && rule == "*")
  e = (seen[[s, a[9], k]] ||= [[], []])
  e[0] |= acc
  e[1] |= [rule] unless rule == "*"
end
File.open(out, "w") { |o| seen.each { |k, v| o.puts [*k, v[0].empty? ? "-" : v[0].join(","), v[1].empty? ? "*" : v[1].join(";")].join("\t") } }
warn "UniDic #{seen.size} 語"
