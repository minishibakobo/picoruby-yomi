# frozen_string_literal: true

# この mrbgem をパソコンの PicoRuby (mruby と mruby/c) に組み込み、C から読んだ答えと同じかを確かめる。gem は要らない。
# 使い方: ruby eval/check/mrbgem.rb PicoRuby のフォルダー [rubymiotts のフォルダー]   (PicoRuby は submodule まで取ってあるもの)
#   rubymiotts も渡すと、どの答えも MioTTS#say が受け取り、音が最後まで出るかも確かめる
require "fileutils"
require "open3"
require "tempfile"
Encoding.default_external = "UTF-8"
Dir.chdir(File.expand_path("../..", __dir__))
pico, voice = ARGV.map { File.expand_path(_1, ENV["PWD"]) }
abort "PicoRuby のフォルダーを渡してください" unless pico
TEXTS = File.readlines("eval/check/sentences.txt", chomp: true)
ok = true
say = ->(what, good) { puts "#{what}: #{good ? "よい" : "違う"}"; ok &&= good }

# vm と辞書の組ごとに 1 回ずつ組む
bins = %w[mruby mrubyc].product(%w[l s]).to_h do |vm, size|
  out = "build/picoruby-#{size}"
  env = { "MRUBY_CONFIG" => File.expand_path("eval/check/#{vm}.rb"), "MRUBY_BUILD_DIR" => File.expand_path(out),
          "YOMI_DEFINES" => size == "s" ? "YOMI_SMALL" : nil, "MIOTTS" => voice }
  log = "#{out}-#{vm}.log"
  FileUtils.mkdir_p out
  system(env, "rake", "all", chdir: pico, out: File.expand_path(log), err: %i[child out]) || abort("#{vm} を組めなかった。くわしくは #{log}")
  [[vm, size], File.expand_path(Dir["#{out}/yomi-#{vm}/bin/{picoruby,femtoruby}"].fetch(0))]
end
run = lambda do |bin, code|
  Tempfile.create(["yomi", ".rb"]) { |f| f.write("require 'yomi'\n#{code}"); f.flush; Open3.capture2e(bin, f.path)[0].force_encoding("UTF-8") }
end

bins.each do |(vm, size), bin|
  right = File.read("eval/check/yomi-#{size}.txt")
  say.("#{vm} yomi-#{size} #{TEXTS.size} 文、C と同じ", run.(bin, "y = Yomi.new\n#{TEXTS.inspect}.each { |t| puts y.read(t) }\n") == right)
  say.("#{vm} yomi-#{size} 1 文ずつ取り出しても同じ", run.(bin, "y = Yomi.new\n#{TEXTS.inspect}.each { |t| puts y.sentences(t).join }\n") == right)
  next unless voice
  %w[hyo nn].each do |v|
    out = run.(bin, <<~CODE)
      require 'miotts'
      y = Yomi.new
      tts = MioTTS.new(:#{v})
      #{TEXTS.inspect}.each do |t|
        y.sentences(t).each do |kana|
          total = tts.say(kana)
          size = 0
          while pcm = tts.read
            size += pcm.bytesize
          end
          puts size == total * 2 && total > 1000 ? 'ok' : kana
        end
      end
      puts 'end'
    CODE
    lines = out.lines(chomp: true)
    say.("#{vm} yomi-#{size} の答えを MioTTS :#{v} が #{lines.size - 1} 文話す", lines.pop == "end" && lines.uniq == ["ok"])
  end
end

# mrbgem の中の試験を、PicoRuby の試験の道具で動かす
load "#{pico}/mrbgems/picoruby-picotest/mrblib/picotest.rb"
gem = Dir.pwd
bins.each do |(vm, size), bin|
  ENV["RUBY"] = bin
  errors = Picotest::Runner.new("#{gem}/test", tmpdir: "/tmp", require_name: "yomi", load_path: gem).run
  say.("#{vm} yomi-#{size} mrbgem の試験", errors.zero?)
end
# 同じビルドの出力に、小さい辞書を選び直して組んでも、切り替わるか
out = "build/picoruby-l"
env = { "MRUBY_CONFIG" => File.expand_path("eval/check/mruby.rb"), "MRUBY_BUILD_DIR" => File.expand_path(out), "YOMI_DEFINES" => "YOMI_SMALL", "MIOTTS" => voice }
system(env, "rake", "all", chdir: pico, out: File::NULL, err: File::NULL) || abort("組み直せなかった")
say.("組んだ後に YOMI_SMALL を付けて組み直すと、小さくなる", File.size(Dir["#{out}/yomi-mruby/mrbgems/picoruby-yomi/src/mrbgem.o"].fetch(0)) < 300_000)
exit(ok)
