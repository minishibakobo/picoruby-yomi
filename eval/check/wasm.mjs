// yomi.wasm の答えを 1 行ずつ出す。使い方: node eval/check/wasm.mjs 辞書 文のファイル
import fs from "node:fs";
import { Yomi } from "../../examples/browser/yomi.js";
const file = (name) => fs.readFileSync(name), [dic, texts] = process.argv.slice(2);
const yomi = await Yomi.open(file(new URL("../../examples/browser/yomi.wasm", import.meta.url)), file(dic));
for (const line of file(texts).toString().trimEnd().split("\n")) console.log(yomi.read(line));
