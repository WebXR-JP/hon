---
name: release
description: honのWindows・macOS・Linux版をGitHub Releasesへ配布する。「リリースして」「配布して」「バージョンを上げて」「タグを打って」などで使う。
---

# リリース

`v*`のタグをpushすると、`.github/workflows/release.yml`が4環境でビルドとテストを行い、Releasesへ公開する。入門書のPDFも添付する。

## 手順

1. `main`のCI（Build and test）が通っていることを確認する。
2. `CMakeLists.txt`の`project(hon VERSION x.y.z …)`を新しいバージョンにする。タグと一致しないとリリースは止まる。
3. 下の「公開前の確認」を済ませる。
4. ユーザーの了承を得てから、コミットとタグをpushする（`git tag v0.4.0 && git push origin main v0.4.0`）。
5. Releasesのページで、5つのファイル（Windows、macOS 2種、Linux、入門書PDF）と`SHA256SUMS.txt`を確認する。

## 公開前の確認

- APIキー、トークン、パスワード、`.env`を含めない。
- 実画面の画像に、OSのユーザー名を含むパス、実アカウントの表示名・アイコン、他の人のワールドが写っていない。
- 追加した素材の出典とライセンスを記録している。ブランドロゴを画像生成で作っていない。
- `hon --check-layout examples/first-xrift.hon.json`と`hon --check-i18n`が通る。
- 未公開の教材・動画へのリンクがない。

配布物は署名していない。QtはLGPLの動的リンクで、ライセンス文書を同梱している（`licenses/THIRD-PARTY.txt`）。
