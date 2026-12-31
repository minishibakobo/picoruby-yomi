# PicoRuby (mruby) に yomi を入れるビルドの設定。eval/check/mrbgem.rb が使う
MRuby::Build.new("yomi-mruby") do |conf|
  conf.toolchain :gcc
  conf.cc.defines += %w[PICORB_PLATFORM_POSIX MRB_TICK_UNIT=4 MRB_TIMESLICE_TICK_COUNT=3 MRB_INT64 MRB_NO_BOXING MRB_UTF8_STRING]
  conf.picoruby
  conf.linker.libraries += %w[ssl crypto]
  conf.gembox "mruby-posix"
  conf.gembox "minimum"
  conf.gembox "core"
  conf.gembox "stdlib"
  conf.gem core: "picoruby-bin-picoruby"
  conf.gem core: "picoruby-picotest"
  conf.gem File.expand_path("../..", __dir__) do |spec|
    spec.cc.defines += ENV["YOMI_DEFINES"].to_s.split
  end
  conf.gem File.join(ENV["MIOTTS"], "mrbgems/picoruby-miotts") if ENV["MIOTTS"]   # 声と一緒に確かめる時
end
