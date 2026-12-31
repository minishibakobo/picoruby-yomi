# frozen_string_literal: true
# 人が付けた正解を、1 行に「番号 タブ 文 タブ 読み」でそろえる。使い方: ruby gold.rb 元のフォルダ 出す先
require "yaml"
src, out = ARGV
t = YAML.load_file("#{src}/jsut-label/text_kana/basic5000.yaml")
y = YAML.load_file("#{src}/jsut-label/e2e_symbol/katakana.yaml")
rows = y.map do |id, s|
  k = s.delete("[$^").gsub("]", "'").gsub("#", "/")
  [id, t[id]["text_level2"], (k.end_with?("?") ? k : k + "。").tr("?", "？")]
end
bad = rows.reject { _1[2] =~ %r{\A[ァ-ヴー'/_。？]+\z} }
warn "JSUT 使えない行 #{bad.size}: #{bad.first(3)}"
rows -= bad
File.write("#{out}/jsut.tsv", rows.map { _1.join("\t") + "\n" }.join)
[["rohan", "#{src}/rohan4600/Rohan4600_transcript_utf8.txt"], ["ita", "#{src}/ita-corpus/emotion_transcript_utf8.txt"], ["ita", "#{src}/ita-corpus/recitation_transcript_utf8.txt"]].group_by(&:first).each do |name, fs|
  rs = fs.flat_map { |_, f| File.readlines(f, chomp: true, encoding: "bom|utf-8") }.filter_map do |l|
    m = l.match(/\A(\w+):(.*),([^,]+)\z/) or next
    [m[1], m[2].gsub(/\([ぁ-ゖァ-ヺー]+\)/, ""), m[3].gsub(/[、，]/, "_").gsub(/[。？！?!]/, "").sub(/_\z/, "") + "。"]
  end
  b = rs.reject { _1[2] =~ /\A[ァ-ヴー_。]+\z/ }
  warn "#{name}: #{rs.size}, 使えない行 #{b.size}: #{b.first(3)}"
  File.write("#{out}/#{name}.tsv", (rs - b).map { _1.join("\t") + "\n" }.join)
end
