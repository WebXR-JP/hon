---
name: update-xrift-tutorial
description: 入門書「はじめてのXRift Studio」をXRift Studioの新しいバージョンに合わせて更新する。「チュートリアルを更新」「Studioの新バージョンに合わせて」「画面を撮り直して」「入門書を直して」などで使う。
---

# XRift Studio入門書の更新

入門書の範囲は「置く → 空と光 → 歩いて確かめる → 色 → モデル → アップロード」まで。絵や、ボタンなどの仕掛けは扱わない。

## どこを直すか

| 直したいもの | 場所 |
|---|---|
| 本文（見出し・手順・目標・確認・章名） | `resources/technical-book/manuscript.json` |
| 画像の切り抜きと赤枠、ページの並び | `scripts/make-studio-pages.py` |
| 撮影の手順と、赤枠が指す場所 | `scripts/capture-studio-screens.mjs` |

`pages/`、`book.hon.json`、`examples/first-xrift.*`は生成物なので、直接編集しない。参照ページは`{p:ページkey}`と書く。

## 手順

1. **撮影する**（約6分。Studioのチェックアウトの`node_modules`にあるPlaywrightを使う）。
   ```sh
   cd <xrift-studioのチェックアウト>
   node <hon>/scripts/capture-studio-screens.mjs --studio . \
     --url https://webxr-jp.github.io/xrift-studio/editor.html --out <撮影先>
   node <hon>/scripts/capture-xrift-login.mjs <撮影先>
   ```
   項目名や手順が変わって止まったら、`<撮影先>/failure.png`を見て、撮影スクリプトと本文の両方を直す。
2. **ページを作る。**
   ```sh
   python3 scripts/make-studio-pages.py <撮影先>
   python3 scripts/make-tech-book.py
   bash ./build.sh
   hon --check-layout examples/first-xrift.hon.json
   python3 scripts/export-learning-book.py --hon <honの実行ファイル> --output <出力先>
   cp "<出力先>/はじめてのXRift Studio.pdf" examples/first-xrift.pdf
   hon --export-catalog docs/templates
   ```
   撮影で入力した数値と本文の数値が違うと、`make-studio-pages.py`が止まって知らせる。Pillow（`make-studio-pages.py`）とPyMuPDF（`export-learning-book.py`）が必要。
3. **全ページを目で確認する。** `<出力先>/native/page-*.png`を1ページずつ見て、赤枠のずれ・あふれ・古い画面・個人情報がないか確かめる。
4. **評価と校正。** 難易度と手順は`review-japanese`スキルの方法でNeonに評価させ、指摘はStudioの実画面で確かめてから反映する。ユーザーに確認を頼むときはPDFを渡す。

## 守ること

- アセットストアは下のAssetsパネルの「アセットストア」から開く。右上の「素材を追加」は使わない。
- 撮影では、サインインしない・APIキーを入力しない・アップロードを押さない。入力例は見本の値にする。
- XRift本体（app.xrift.net）のログイン後の画面は撮らない。アカウント名が写る画像はリポジトリに置かない。
- 内蔵テンプレートの9 IDと誌面のデザインを変えない。未公開の教材へ公開リンクを作らない。
- ページ数や章を変えたら、`AGENTS.md`の記述も合わせる。
