# frozen_string_literal: true
# 人が付けた正解と比べる。使い方: ruby measure.rb 正解のフォルダ コマンド...   辞書を調整する時に見ていない文だけを使う
require "open3"
require_relative "score"
dir, *cmd = ARGV
{ "jsut" => [1000, 4000], "rohan" => [4000, 600], "ita" => [0, 424] }.each do |name, (from, count)|
  rows = File.readlines("#{dir}/#{name}.tsv", chomp: true)[from, count].map { _1.split("\t") }
  got = Open3.capture2(*cmd, stdin_data: rows.map { _1[1] + "\n" }.join)[0].force_encoding("UTF-8").lines(chomp: true)
  abort "#{name}: 行の数が違う #{got.size} #{rows.size}" if got.size != rows.size
  puts "#{name.ljust(5)} #{count} 文 | #{Score.show(Score.run(rows.map(&:last).zip(got)), accent: name == "jsut")}"
end
