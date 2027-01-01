# frozen_string_literal: true
# 語の下がり目と結合の規則を、UniDic に同じ表記、発音、種類の語があれば、そちらに替える。使い方: ruby accent.rb 作業フォルダ left-id.def
#   今の下がり目が UniDic の書いている中に有れば、そのままにする。平仮名だけの語は、別の語と取り違えやすいので、接尾と接頭のほかは替えない
#   words0.tsv, stems0.tsv -> words.tsv, stems.tsv
b, ids = ARGV
mora = ->(p) { p.count("ァ-ヴー") - p.count("ァィゥェォャュョヮ") }
ud = {}
File.foreach("#{b}/unidic.tsv", chomp: true) { |l| s, pr, k, a, r = l.split("\t"); ud[[s, pr, k]] = [a.split(","), r.split(";")] }
kind = File.foreach(ids, chomp: true).to_h do |l|
  id, f = l.split(" ", 2)
  p, g1, g2, = f.split(",")
  ks = case p
       when "名詞" then { "固有名詞" => %w[固 名], "接尾" => g2 == "助数詞" ? [] : %w[尾 名], "数" => [], "非自立" => [] }[g1] || %w[名 副 固]
       when "副詞" then %w[副 名]
       else { "接頭詞" => %w[頭], "連体詞" => %w[体], "接続詞" => %w[接], "感動詞" => %w[感], "動詞" => %w[動], "形容詞" => %w[形] }[p] || [] end
  [id, ks]
end
# 接尾の規則のうち、2 つの辞書のどちらも実際の言い方と違うもの。C5 は前の語のまま、C2 は接尾の頭、C3 は接尾の直前で下がり、C4 は下がらない
HAND = { %w[さん サン] => "C5", %w[さま サマ] => "C5", %w[様 サマ] => "C5", %w[くん クン] => "C5", %w[君 クン] => "C5", %w[ちゃん チャン] => "C5", %w[チャン チャン] => "C5",
         %w[ごろ ゴロ] => "C2", %w[頃 ゴロ] => "C2", %w[後 ゴ] => "C3", %w[前 マエ] => "C2", %w[語 ゴ] => "C4", %w[腺 セン] => "C4", %w[代 ダイ] => "C4", %w[そう ソー] => "C2", %w[よう ヨー] => "C2" }.freeze
# 下がり目が、2 つの辞書のどちらも、ふつうの言い方と違うもの
HAND_ACC = { %w[うまく ウマク] => 1, %w[皆 ミンナ] => 3, %w[おやすみなさい オヤスミナサイ] => 6, %w[お休みなさい オヤスミナサイ] => 6, %w[おかえりなさい オカエリナサイ] => 6, %w[お帰りなさい オカエリナサイ] => 6 }.freeze
changed = Hash.new(0)
File.open("#{b}/words.tsv", "w") do |o|
  File.foreach("#{b}/words0.tsv", chomp: true) do |l|
    v = l.split("\t", -1)
    k = (kind[v[1]] || []).find { ud.key?([v[0], v[3], _1]) }
    if k && (%w[尾 頭].include?(kind[v[1]][0]) || !v[0].match?(/\A[ぁ-んー]+\z/))
      a, r = ud[[v[0], v[3], k]]
      was = v[4, 2]
      v[4] = a[0] if a[0] != "-" && !a.include?(v[4]) && a[0].to_i <= mora[v[3]]
      v[5] = r[0] if r[0] != "*" && !r.include?(v[5])
      changed[kind[v[1]][0]] += 1 if v[4, 2] != was
    end
    v[5] = HAND[[v[0], v[3]]] if kind[v[1]]&.first == "尾" && HAND.key?([v[0], v[3]])
    v[4] = HAND_ACC[[v[0], v[3]]] if HAND_ACC.key?([v[0], v[3]])
    o.puts v.join("\t")
  end
end
base = {}
File.foreach("#{b}/forms.tsv", chomp: true) { |l| g, cf, _, e, ep, = l.split("\t"); base[g] = [e, ep] if cf == "基本形" }
File.open("#{b}/stems.tsv", "w") do |o|
  File.foreach("#{b}/stems0.tsv", chomp: true) do |l|
    v = l.split("\t", -1)
    e, ep = base[v[1]]
    k = v[1].start_with?("形容詞") ? "形" : "動"
    a, = ud[[v[0] + e, v[3] + ep, k]] if e
    if a && a[0] != "-" && !v[0].match?(/\A[ぁ-んー]+\z/) && !a.include?(v[4]) && a[0].to_i <= mora[v[3] + ep]
      changed[k] += 1 if v[4] != a[0]
      v[4] = a[0]
    end
    o.puts v.join("\t")
  end
end
warn "UniDic で変えた語 #{changed}"
