MRuby::Gem::Specification.new('picoruby-yomi') do |spec|
  spec.licenses = ['MIT', 'BSD-3-Clause']
  spec.author   = 'Toshiaki "bash" KOSHIBA'
  spec.summary  = 'Japanese text to kana with pitch accent'

  # dic/ の辞書を C の配列にしておく。どちらを使うかは src/yomi.c が YOMI_SMALL で選ぶ
  made = "#{build.gem_clone_dir}/picoruby-yomi-dic"
  mkdir_p made
  %w[l s].each do |size|
    dic = File.expand_path("dic/yomi-#{size}.dic", dir)
    header = "#{made}/yomi-#{size}.h"
    next if File.exist?(header) && File.mtime(header) >= File.mtime(dic) && File.mtime(header) >= File.mtime(__FILE__)
    rows = File.binread(dic).bytes.each_slice(64).map { |row| row.join(',') }
    File.write(header, "/* 元にした物の著作権表示は dic/NOTICE */\nstatic const uint8_t yomi_data[] = {\n#{rows.join(",\n")}\n};\n")
  end
  spec.cc.include_paths << made
end
