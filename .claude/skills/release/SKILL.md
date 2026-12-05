---
name: release
description: honのWindows・macOS・Linux版をGitHub Releasesへ配布する。「リリースして」「配布して」「バージョンを上げて」「タグを打って」などで使う。
---

# リリース

`v*`のタグをpushすると、`.github/workflows/release.yml`がWindows・macOS（Apple Silicon / Intel）・Linuxをビルドしてテストし、Releasesへ公開します。入門書のPDFも添付します。

## 手順

1. `main`のCI（Build and test）が通っていることを確認する。
2. `CMakeLists.txt`の`project(hon VERSION x.y.z …)`を新しいバージョンにする。タグと一致しないとリリースは止まる。
3. 下の「公開前の確認」を済ませる。
4. ユーザーの了承を得てから、コミットとタグをpushする。
   ```sh
   git tag v0.4.0
   git push origin main v0.4.0
   ```
5. Actionsの「Release」が終わったら、Releasesのページで5つのファイル（Windows、macOS 2種、Linux、入門書PDF）と`SHA256SUMS.txt`を確認する。

## 配布物の注意

- 署名と公証はしていない。macOSとWindowsでは初回起動時に警告が出る。READMEの手順を案内する。
- QtはLGPLの動的リンク。ライセンス文書を配布物へ同梱している（`licenses/THIRD-PARTY.txt`）。
- 公開リポジトリのGitHub-hosted runnerは無料枠を消費しない。

## 公開前の確認

- **秘密情報**：APIキー、トークン、パスワード、`.env`を含めない。
- **個人情報**：実画面の画像に、OSのユーザー名を含むパス、実アカウントの表示名・アイコン、他の人のワールドや訪問履歴、限定公開の情報が写っていないこと。入力例は`example@example.com`、`xrift_sk_...`などの見本の値にする。画像を追加・撮り直したら、`resources/`、`examples/`、`docs/`の画像を一覧で見直す。
- **権利と出典**：追加した素材の出典・ライセンス・加工内容をprovenanceのJSONか`SOURCES.txt`へ記録する。XRift・XRift Studioのロゴと画面はMITの対象外（`resources/assets/xrift-studio/README.md`）。ブランドロゴを画像生成で作らない。
- **内容**：`hon --check-layout examples/first-xrift.hon.json`と`hon --check-i18n`が通ること。本文の項目名が対象のStudioのバージョンと一致していること。未公開の教材・動画へのリンクがないこと。READMEとAGENTSのページ数・テンプレート数・配布方法が現状と合っていること。

