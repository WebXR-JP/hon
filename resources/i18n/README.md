# 画面の文言

honの画面に出る文言は、すべて`ja.json`にあります。C++とQMLには日本語を直接書きません。`en.json`のように言語のファイルを足すと翻訳でき、足りないキーは日本語で表示します。

## 書き方

- キーは`strings`以下の階層を`.`でつないだ名前です（`editor.saved`）。
- `%1`〜`%5`は実行時に値へ置き換わります。数と番号を変えません。`\n`は改行です。
- 配列は選択肢の一覧です。順番と個数を変えません。
- 1文の通知・ボタンには句点を付けません。2文以上の説明とエラーには付けます。
- エラーは「何が起きたか」と「次にすること」を書きます。

## 使い方

| 場所 | 書き方 |
|---|---|
| QML | `i18n.t("editor.saved")`、`i18n.t("status.pageOf", page, count)`、`i18n.list("image.floatSides")` |
| C++ | `Hon::msg("editor.saved")`、`Hon::msg("fit.adjusted").arg(size)`、`Hon::msgList("image.floatSides")` |

```sh
hon --check-i18n                      # 足りないキーを一覧
hon --i18n resources/i18n --lang en   # ビルドし直さずに確認
```

テンプレート・ブロック・素材の名前は`resources/templates/`、`resources/blocks/`、`resources/assets/`のJSONにあります。
