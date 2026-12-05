# 画面の文言（i18n）

honの画面に表示する文言は、すべてこのフォルダーのJSONにあります。C++とQMLには日本語を直接書きません。

| ファイル | 役割 |
|---|---|
| `ja.json` | 日本語。基準になる言語で、すべてのキーを持ちます |
| `<言語>.json` | 追加の言語。例：`en.json`。足りないキーは日本語で表示します |

## 形式

```json
{
  "language": "ja",
  "name": "日本語",
  "strings": {
    "editor": { "saved": "保存しました" },
    "status": { "pageOf": "%1 / %2 ページ" },
    "image": { "floatSides": ["右側", "左側"] }
  }
}
```

- キーは`strings`以下の階層を`.`でつないだ名前です（`editor.saved`）。
- `%1`〜`%5`は実行時に値へ置き換わります。数と番号を変えないでください。
- `\n`は改行、`{title}` `{page}` `{pages}`は紙面に書く記号の説明なので、そのまま残します。
- 配列は選択肢の一覧です。順番と個数が処理と対応しているので、並べ替えや増減はしません。

## 使い方

| 場所 | 書き方 |
|---|---|
| QML | `i18n.t("editor.saved")`、`i18n.t("status.pageOf", page, count)`、`i18n.list("image.floatSides")` |
| C++ | `Hon::msg("editor.saved")`、`Hon::msg("fit.adjusted").arg(size)`、`Hon::msgList("image.floatSides")` |

新しい文言は、`ja.json`にキーを追加してから参照します。同じ意味の文言は既存のキーを使います。

## 書き方の方針

- 1文の通知・状態表示・ボタンには句点を付けません。2文以上の説明と、対処を伴うエラーには句点を付けます。
- エラーは「何が起きたか」と「次にすること」を書きます。
- 用語をそろえます：書き出す（出力としない）、差し替える、中止、枠、別の名前で保存。

## 確認

```sh
hon --check-i18n                      # 各言語に足りないキーを一覧
bash ./dev.sh                         # このフォルダーを保存すると画面へすぐ反映
hon --i18n resources/i18n --lang en   # ビルドし直さずに外部のJSONと言語を指定
```

言語は`--lang`、環境変数`HON_LANG`、OSの言語、日本語の順に決まります。

## このフォルダーにない日本語

テンプレート・ブロック・素材の名前と見本の文章は`resources/templates/`、`resources/blocks/`、`resources/assets/`のJSONにあります。素材のカテゴリ名（「説明」「基本図形」など）はカタログのデータで、文書にも保存される値です。入門書の本文は`resources/technical-book/pages/`にあります。
