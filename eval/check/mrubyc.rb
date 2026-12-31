# PicoRuby の mruby/c 版 (FemtoRuby) に yomi を入れるビルドの設定。eval/check/mrbgem.rb が使う
MRuby::Build.new("yomi-mrubyc") do |conf|
  conf.toolchain
  conf.cc.defines += %w[PICORB_PLATFORM_POSIX PICORB_INT64 MRBC_TICK_UNIT=4 MRBC_TASK_SCHEDULER_HOOK MRBC_TIMESLICE_TICK_COUNT=3 MRBC_USE_STRING_UTF8 MAX_SYMBOLS_COUNT=2000]
  conf.femtoruby
  conf.linker.libraries += %w[ssl crypto]
  conf.gembox "minimum"
  conf.gembox "core"
  conf.gem core: "picoruby-picotest"
  conf.gem core: "picoruby-metaprog"
  conf.gem core: "picoruby-pack"
  conf.gem File.expand_path("../..", __dir__) do |spec|
    spec.cc.defines += ENV["YOMI_DEFINES"].to_s.split
  end
  conf.gem File.join(ENV["MIOTTS"], "mrbgems/picoruby-miotts") if ENV["MIOTTS"]   # 声と一緒に確かめる時
end
