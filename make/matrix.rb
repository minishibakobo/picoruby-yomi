# frozen_string_literal: true
# 語のつながりやすさの表を、MeCab が使う形 (大きさ 2 つと、数の並び) にまとめる。使い方: ruby matrix.rb matrix.def 出力
a = File.read(ARGV[0]).split.map(&:to_i)
n = a[0]
m = Array.new(n * a[1], 0)
2.step(a.size - 1, 3) { |i| m[a[i] + n * a[i + 1]] = a[i + 2] }
File.binwrite(ARGV[1], [n, a[1], *m].pack("s<*"))
