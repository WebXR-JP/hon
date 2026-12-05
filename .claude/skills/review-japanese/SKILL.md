---
name: review-japanese
description: 入門書の本文とhonの画面の文言を、Gemini（Neon）で校正して一括で直す。「日本語をチェック」「校正して」「Neonで見直して」「文言を直して」などで使う。
---

# 日本語の校正（Antigravity CLI / Neon）

校正はNeonに依頼し、採否はこちらで決めて原稿へ反映する。出力をそのまま上書きしない。

## 手順

1. 材料を1つのフォルダーへ置く。
   - 入門書：`resources/technical-book/pages/*.json`の`text`を「番号｜本文」にした一覧と、`hon <本> --export-book <dir> --page-images`のページ画像
   - 画面：`resources/i18n/ja.json`を「キー｜文言」にした一覧と、`hon --capture <png>`の画面
   - 手順や構成を相談するときは、Studioの`docs/guide/`も置く
2. そのフォルダーで依頼する。`--mode plan`は読むだけで、ファイルを変更させない。
   ```sh
   agy -p "（依頼文）" --model gemini-4-neon-high --mode plan
   ```
3. 指摘を1件ずつ原文と照合する。手順・数値・項目名を変える提案は、Studioの実画面かソースで確かめてから採用する。
4. 入門書はStudioの操作ページなら`scripts/make-studio-pages.py`の本文（直したら`update-xrift-tutorial`の手順で作り直す）、それ以外は`pages/<key>.json`、画面は`ja.json`だけを直し、`python3 scripts/make-tech-book.py`、`hon --check-layout`、`hon --check-i18n`を実行して、ページ画像であふれがないか見る。

## 依頼文に入れること

- 役割と読者（初めて使う人）。画像も必ず見ること。
- 変えてはいけないもの：「」内の項目名、英語のUI名、数値、URL、`{p:xxx}`、`{page}`、`%1`、`\n`。
- 枠の大きさは固定。文字数は元の文以下、増やしても3文字以内。
- 出力は「番号｜書き直した全文｜理由」の表と、置き換えでは直せない指摘。問題のない行は出さない。

## 表記

- 本文は「です・ます」。「このページの目標」は「〜する。」、「確認：」は状態で終える。
- 画面の文言の方針は`resources/i18n/README.md`にある。
