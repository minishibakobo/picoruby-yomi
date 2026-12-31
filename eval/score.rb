# frozen_string_literal: true
# 読みとアクセントの採点。読みは拍の列にそろえてから、正解と比べる。
module Score
  Phrase = Struct.new(:mora, :core)
  VOWEL = {}
  { "ア" => "アカサタナハマヤラワガザダバパァャヮ", "イ" => "イキシチニヒミリギジヂビピィ", "ウ" => "ウクスツヌフムユルグズヅブプゥュヴ",
    "エ" => "エケセテネヘメレゲゼデベペェ", "オ" => "オコソトノホモヨロヲゴゾドボポォョ" }.each { |v, s| s.each_char { VOWEL[_1] = v } }

  module_function

  # 片仮名を拍に分ける。ヴの行はバ行、ヂヅはジズと同じ音として扱う
  def morae(kana)
    kana.gsub("ヴァ", "バ").gsub("ヴィ", "ビ").gsub("ヴェ", "ベ").gsub("ヴォ", "ボ").gsub("ヴュ", "ビュ").tr("ヲヂヅヴ", "オジズブ").scan(/[^ァィゥェォャュョヮ][ァィゥェォャュョヮ]?/)
  end

  # 長い音の書き方の違い (オー/オウ、エー/エイ、イウ/ユー) を、文全体の拍の列でそろえる
  def smooth(m)
    v = nil
    m.each_with_index.map do |x, i|
      if x == "ー" then x = v || "ー"
      elsif x == "ウ" && v == "オ" then x = "オ"
      elsif x == "イ" && v == "エ" then x = "エ"
      elsif x == "イ" && m[i + 1] == "ウ" then x = "ユ"
      end
      v = VOWEL[x[-1]]
      x
    end
  end

  # rubymiotts の書き方 -> 句の列。句の最後の拍の下がり目は、下がらないのと同じに扱う
  def parse(s)
    s.delete("。？！").split(%r{[/_]}).reject(&:empty?).map do |t|
      n = t.index("'")
      m = morae(t.delete("'"))
      core = n ? t[0, n].scan(/[^ァィゥェォャュョヮ][ァィゥェォャュョヮ]?/).size : 0
      Phrase.new(m, core >= m.size ? 0 : core)
    end
  end

  def pitch(p) = p.mora.each_index.map { |i| p.core == 1 ? i.zero? : i.positive? && (p.core.zero? || i < p.core) }

  # 編集距離と、そろった拍の組
  def align(a, b)
    d = Array.new(a.size + 1) { |i| [i] + [0] * b.size }
    d[0] = (0..b.size).to_a
    a.each_index { |i| r, q = d[i], d[i + 1]; b.each_index { |j| x = r[j] + (a[i] == b[j] ? 0 : 1); y = r[j + 1] + 1; z = q[j] + 1; x = y if y < x; q[j + 1] = z < x ? z : x } }
    i, j, pairs = a.size, b.size, []
    while i.positive? && j.positive?
      if d[i][j] == d[i - 1][j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1)
        i -= 1; j -= 1
        pairs << [i, j] if a[i] == b[j]
      elsif d[i][j] == d[i - 1][j] + 1 then i -= 1
      else j -= 1 end
    end
    [d[-1][-1], pairs.reverse]
  end

  # rows: [[正解, 答え], ...] -> 数の Hash
  def run(rows)
    return part(rows) if rows.size < 400
    rows.each_slice((rows.size / 4.0).ceil).map { |r| i, o = IO.pipe(binmode: true); fork { i.close; o.write(Marshal.dump(part(r).to_a)); o.close; exit!(0) }; o.close; i }
        .map { |i| Marshal.load(i.read).to_h }.reduce { |x, y| x.merge(y) { |_, p, q| p + q } }.tap { Process.waitall }
  end

  def part(rows)
    s = Hash.new(0)
    rows.each do |g, h|
      gp, hp = parse(g), parse(h)
      gm, hm = smooth(gp.flat_map(&:mora)), smooth(hp.flat_map(&:mora))
      e, pairs = align(gm, hm)
      s[:n] += 1; s[:mora] += gm.size; s[:err] += e; s[:sent] += 1 if e.zero?
      gh, hh = gp.flat_map { pitch(_1) }, hp.flat_map { pitch(_1) }
      s[:pair] += pairs.size
      s[:hl] += pairs.count { |i, j| gh[i] == hh[j] }
      to = pairs.to_h
      at = 0
      ends = {}
      hp.each { |p| ends[at] = [p.core, hm[at, p.mora.size]]; at += p.mora.size }
      at = 0
      ok = gp.all? do |p|
        q = ends[to[at]]
        same = q && q[1] == gm[at, p.mora.size] && q[0] == p.core
        s[:ph] += 1
        s[:phok] += 1 if same
        at += p.mora.size
        true
      end
      # 下がり目の位置
      cores = ->(ps) { at = 0; ps.filter_map { |p| r = p.core.positive? ? at + p.core - 1 : nil; at += p.mora.size; r } }
      gc, hc = cores.(gp), cores.(hp)
      s[:gc] += gc.size; s[:hc] += hc.size
      s[:cc] += gc.count { hc.include?(to[_1]) }
    end
    s
  end

  def show(s, accent: true)
    pr, rc = s[:cc] / s[:hc].to_f, s[:cc] / s[:gc].to_f
    read = format("間違えた音 %5.2f%% 全部合った文 %5.1f%%", 100.0 * s[:err] / s[:mora], 100.0 * s[:sent] / s[:n])
    return read unless accent
    read + format(" | 高低の一致 %5.1f%% アクセントが合った句 %5.1f%% 下がる所 F1 %5.1f%%", 100.0 * s[:hl] / s[:pair], 100.0 * s[:phok] / s[:ph], 200 * pr * rc / (pr + rc))
  end
end
