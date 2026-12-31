// 漢字の文を読みにする。使い方:
//   const yomi = await Yomi.load("yomi.wasm", "yomi-l.dic");
//   yomi.sentences("朝ですよ。起きてください。");   // ["ア'サデスヨ。", "オ'キテ/クダサ'イ。"]
export class Yomi {
  static async load(wasm, dic) {
    const [code, data] = await Promise.all([wasm, dic].map(async (url) => {
      const response = await fetch(url);
      if (!response.ok) throw new Error(`${url}: ${response.status}`);
      return response.arrayBuffer();
    }));
    return Yomi.open(code, data);
  }

  static async open(code, data) {
    const yomi = new Yomi();
    yomi.c = (await WebAssembly.instantiate(code)).instance.exports;
    new Uint8Array(yomi.c.memory.buffer).set(new Uint8Array(data), yomi.c.dic());
    if (!yomi.c.open(data.byteLength)) throw new Error("辞書を開けません");
    return yomi;
  }

  sentences(text) {
    const memory = new Uint8Array(this.c.memory.buffer), list = [];
    const bytes = new TextEncoder().encode(text.replaceAll("\0", "") + "\0");
    if (bytes.length > 65536) throw new RangeError("文が長すぎます");
    memory.set(bytes, this.c.text());
    this.c.start();
    for (let at; (at = this.c.next());) list.push(new TextDecoder().decode(memory.subarray(at, memory.indexOf(0, at))));
    return list;
  }

  read(text) { return this.sentences(text).join(""); }
}
