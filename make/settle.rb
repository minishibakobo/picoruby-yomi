# frozen_string_literal: true
# 小さい辞書に残す語を、できた辞書で読ませて確かめながら選ぶ。使い方: ruby settle.rb 作業フォルダ 組分けの数 語の数 出力 [アクセントだけの違いの重み]
#   kept.txt は、ほかの語で同じに読める語を省いてある。その後で、代わりの語が消えたり、別の語が先に選ばれたりすると、省いた語は違う読みになる。
#   1. 抜いても答えの変わらない語を抜く  2. 辞書を作り、tests.tsv の言葉を全部読ませる
#   3. 違う答えになった言葉の見込みを、その言葉に要る語に足し、見込みの高い順に選び直す。入れ替わりが無くなるまでくり返す
#   4. 語は有るのに違う答えになる言葉は、重さを粗くしたせいなので、その語の重さの端数を軽い方へ丸める。ほかの言葉が困るなら戻す
require "open3"
b, kn, n, out, wa = ARGV
n, wa = n.to_i, (wa || -1).to_f
sc = File.readlines("#{b}/score.tsv").to_h { a = _1.split("\t"); [a[0].to_i, a[1].to_f] }
tests = File.readlines("#{b}/tests.tsv", chomp: true).map { |l| v, t, a, ids, own = l.split("\t"); [Math.exp(v.to_f), t, a, ids.to_s.split.map(&:to_i), own&.to_i] }
value = File.readlines("#{b}/kept.txt").to_h { i, o = _1.split.map(&:to_i); [i, sc[i] + o * wa] }
best = -> { value.max_by(n) { |i, v| [v, -i] }.to_h }
flat = ->(s) { s.delete("'/_。") }
need = {}      # 抜いたら違う答えになる言葉が有った語
nudge = Hash.new(0)
thin = lambda do |pick|
  8.times do
    File.write("#{b}/thin.txt", pick.keys.reject { need[_1] }.sort_by { [sc[_1], -_1] }.map { "#{_1}\n" }.join)
    File.write("#{b}/stay.txt", pick.keys.select { need[_1] }.map { "#{_1}\n" }.join)
    gone = Open3.capture2("#{b}/lab", "#{b}/k#{kn}.lab", "-q", ENV.fetch("STEP", "256"), "-j", "#{b}/kanji.tsv", "-c", "7000", "1000", "-u", "#{b}/stay.txt", "-t", "#{b}/thin.txt", err: File::NULL)[0].split.map(&:to_i)
    gone.each { value.delete(_1) }
    pick = best[]
    break if gone.size < 20
  end
  pick
end
# 辞書を作って、言葉を全部読ませる。返り値: 言葉ごとの違いの重み (合っていれば 0)
try = lambda do |pick|
  File.write("#{b}/pick.txt", pick.keys.sort.map { "#{_1} 0\n" }.join)
  File.write("#{b}/nudge.txt", nudge.select { _2 != 0 }.sort.map { "#{_1.join(" ")}\n" }.join)
  system(ENV.to_h.merge("KEPT" => "pick.txt", "NUDGE" => "nudge.txt"), RbConfig.ruby, "#{__dir__}/make.rb", b, kn, n.to_s, out, "0", err: File::NULL) or abort "辞書を作れない"
  got = tests.each_slice((tests.size / 4.0).ceil).map { |s| Thread.new { Open3.capture2("#{b}/yomi", out, stdin_data: s.map { "#{_1[1]}\n" }.join)[0].force_encoding("UTF-8").lines(chomp: true) } }.flat_map(&:value)
  tests.zip(got).map { |(v, _, want), a| a == want ? 0 : flat[a] == flat[want] ? v * Math.exp(wa) : v }
end
say = ->(head, loss) { warn "#{head}: 違う言葉 #{loss.count(&:positive?)} / #{tests.size}、重み #{loss.sum.round(1)}、#{File.size(out)} B" }
pick = thin[best[]]
loss = nil
10.times do |x|
  loss = try[pick]
  lack = Hash.new(0.0)
  tests.zip(loss) do |(_, _, _, ids, own), v|
    next if v.zero?
    less = ids.reject { pick.key?(_1) }
    less = [own] if less.empty? && own && !pick.key?(own)
    less.each { lack[_1] += v }
  end
  # 外にある語の見込みは、今の辞書で困る言葉の分だけ
  edge = pick.values.min - 1
  value.select! { |i, _| pick.key?(i) || lack.key?(i) || sc[i] + wa < edge }
  lack.each { |i, v| value[i] = Math.log(v) }
  best[].each_key { need[_1] = true unless pick.key?(_1) }
  now = thin[best[]]
  enter = now.keys.count { !pick.key?(_1) }
  say["#{x + 1} 回目 入れ替え #{enter}、境目 #{now.values.min.round(3)}", loss]
  break if enter < 20
  pick = now
end
letters = File.readlines("#{b}/entries.tsv", chomp: true).map { _1.split("\t", 3)[1] }
tried = Hash.new(0)
4.times do |x|
  moved = Hash.new(0.0)
  tests.zip(loss) do |(_, _, _, ids, own), v|
    next if v.zero? || (own && !pick.key?(own)) || !ids.all? { pick.key?(_1) }
    # 続いた言葉では、あまり使わない方の語だけを動かす。よく使う語は、この一覧に無い使い方が多い
    i = own || ids[1...-1].select { letters[_1].size > 1 && sc[_1] < 2.5 }.min_by { sc[_1] }
    moved[i] += v if i && tried[i] < 2
  end
  moved.each_key { nudge[_1] -= 1; tried[_1] += 1 }
  after = try[pick]
  # 動かした語を含む言葉の損得を、語ごとに足す
  by = moved.keys.group_by { letters[_1] }
  sum = Hash.new(0.0)
  tests.each_index do |j|
    d = after[j] - loss[j]
    next if d.zero?
    t = tests[j][1]
    (0...t.size).each { |p| (1..[12, t.size - p].min).each { |q| by[t[p, q]]&.each { |i| sum[i] += d } } }
  end
  back = moved.keys.select { sum[_1] >= 0 }
  back.each { nudge[_1] += 1; tried[_1] = 9 }
  loss = try[pick]
  say["丸め #{x + 1} 回目 動かした語 #{moved.size} 戻した語 #{back.size}", loss]
  break if moved.size == back.size
end
