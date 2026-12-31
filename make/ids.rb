# frozen_string_literal: true
# 文脈 id ごとの品詞の札。使い方: ruby ids.rb left-id.def > ids.tsv (id, 札の数, 品詞)
POS = %w[記号 名詞 動詞 形容詞 副詞 接続詞 連体詞 助動詞 助詞 接頭詞 感動詞 フィラー その他].freeze
BIT = %w[接尾 非自立 副詞可能 形容動詞語幹 サ変接続 姓 名 数 助数詞 連用 接続助詞 一段 スル 代名詞 固有名詞 終助詞 タテ].freeze
File.foreach(ARGV[0], chomp: true) do |l|
  id, f = l.split(" ", 2)
  p, g1, g2, g3, ct, cf, w = f.split(",")
  p = "その他" unless POS.include?(p)
  b = []
  b << g1 if BIT.include?(g1)
  b << "接尾" if g1 == "接尾"
  b << g2 if %w[助数詞].include?(g2)
  b << g3 if p == "名詞" && %w[姓 名].include?(g3)
  b << "副詞可能" if g2 == "副詞可能"
  b << "連用" if cf.to_s.start_with?("連用")
  b << "一段" if ct.to_s.start_with?("一段")
  b << "スル" if ct == "サ変・スル"
  b << "タテ" if (ct == "特殊・タ" || (g1 == "接続助詞" && %w[て].include?(w)))
  puts [id, POS.index(p) | b.uniq.sum { 1 << (4 + BIT.index(_1)) }, f].join("\t")
end
