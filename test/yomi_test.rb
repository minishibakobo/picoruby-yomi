class YomiTest < Picotest::Test
  def test_read
    assert_equal("キョ'ーワ/イ'イ/テ'ンキデスネ。", Yomi.new.read("今日はいい天気ですね。"))
  end

  def test_read_keeps_every_sentence
    assert_equal("ア'サデスヨ。オ'キテ/クダサ'イ。", Yomi.new.read("朝ですよ。起きてください。"))
  end

  def test_sentences
    assert_equal(["ア'サデスヨ。", "オ'キテ/クダサ'イ。"], Yomi.new.sentences("朝ですよ。起きてください。"))
    assert_equal(["ゲ'ンキ？"], Yomi.new.sentences("元気？"))
  end

  def test_nothing_to_read
    yomi = Yomi.new
    assert_equal("", yomi.read(""))
    assert_equal("", yomi.read("★！"))
    assert_equal([], yomi.sentences("\n"))
  end

  def test_two_readers_and_reuse
    a = Yomi.new
    b = Yomi.new
    first = a.read("橋の上。")
    b.read("雨が降りそうです。")
    assert_equal(first, a.read("橋の上。"))
  end

  def test_long_text
    text = "今日はいい天気ですね。" * 50
    assert_equal(50, Yomi.new.sentences(text).size)
  end

  def test_bad_argument
    assert_raise(TypeError) { Yomi.new.read(1) }
  end
end
