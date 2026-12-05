---
name: update-xrift-tutorial
description: 入門書「はじめてのXRift Studio」をXRift Studioの新しいバージョンに合わせて更新する。「チュートリアルを更新」「Studioの新バージョンに合わせて」「画面を撮り直して」「入門書を直して」などで使う。
---

# XRift Studio入門書の更新

入門書は「XRift Studioのチュートリアルを公開するためのテンプレート」です。Studioが更新されたら、原稿・実画面・誌面をこの手順でそろえます。

## 原稿の場所

| 対象 | 場所 |
|---|---|
| ページの順番・章・目次 | `resources/technical-book/book.json` |
| 各ページの本文と枠 | `resources/technical-book/pages/<key>.json` |
| 実画面の画像 | `resources/technical-book/assets/`（`live/`は切り抜き） |
| 章・教材・公開動画の対応 | `resources/technical-book/lesson-manifest-source.json` |
| 出典と加工の記録 | `resources/technical-book/*provenance*.json` |
| 生成物（直接編集しない） | `examples/first-xrift.hon.json`、`examples/first-xrift.pdf`、`resources/technical-book/book.hon.json` |

参照ページは`{p:ページkey}`と書きます。ページ番号を直接書きません。

## 手順

1. **対象のバージョンを決める。** Studioのリポジトリ（`WebXR-JP/xrift-studio`）のタグを確認し、対象のバージョンを`docs/technical-book.md`に記録する。
2. **画面の項目名を照合する。** 本文の「」内の項目名を取り出し、Studioのソースに同じ文字列があるか検索する。`${name}をシーンへ追加`のように組み立てる文言は型で確認する。XRift本体（app.xrift.net）の項目名はStudioのソースにないので、実画面で確認する。
3. **Studioで手順を通す。** xrift-studio MCPがあれば、新しいプロジェクトで本の手順を1ページずつ実行し、数値と結果が本文と一致するか確かめる（`get_editor_context` → 編集 → `capture_scene_view`）。本文と違う点は、Studioに合わせて原稿を直す。
4. **実画面を撮り直す。** 項目名・配置・見た目が変わった画面だけ撮り直す。撮影前に次を必ず守る。
   - 新しいプロジェクトとブラウザー版を使い、プロジェクト一覧・保存先のパス・アカウント名・アイコン・訪問履歴・他の人のワールドを写さない。
   - 入力例は`example@example.com`、`xrift_sk_...`などの見本の値にする。
   - 拡大図は元の画素を切り抜く。生成画像で画面を作らない。ぼやける倍率まで拡大しない。
   - 出典・撮影日・Studioのバージョン・加工内容をprovenanceへ記録する。
5. **原稿を直す。** `pages/<key>.json`の`text`を編集する。枠の大きさは固定なので、文字数を大きく増やさない。
6. **誌面を生成する。**
   ```sh
   python3 scripts/make-tech-book.py
   bash ./build.sh
   hon --check-layout examples/first-xrift.hon.json
   hon examples/first-xrift.hon.json --export-book <出力先> --page-images
   # 目次リンク付きのPDF。PyMuPDFが必要（pip install -r requirements-authoring.txt）
   python3 scripts/export-learning-book.py --hon <honの実行ファイル> --output <出力先>
   cp "<出力先>/はじめてのXRift Studio.pdf" examples/first-xrift.pdf
   hon --export-catalog docs/templates
   ```
7. **全ページを目で確認する。** 書き出したPNGを1ページずつ見て、あふれ・重なり・ぼやけ・古い画面・個人情報がないか確認する。
8. **日本語を校正する。** `review-japanese`スキルを使う。
9. **記録をそろえる。** ページ数や章を変えたら、`README.md`、`AGENTS.md`、`docs/technical-book.md`、`lesson-manifest-source.json`を合わせる。未公開の教材へ公開リンクを作らない。

## 守ること

- 内蔵テンプレートの9 IDと誌面のデザインを変えない。別デザインのテンプレートを追加しない。
- 保存済みの文書、コード枠、図形、補足ブロックを壊さない。
- 公開前に`docs/publishing-checklist.md`を確認する。
