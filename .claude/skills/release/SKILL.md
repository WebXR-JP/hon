---
name: release
description: honのWindows・macOS・Linux版をGitHub Releasesへ配布する。「リリースして」「配布して」「バージョンを上げて」「タグを打って」などで使う。
---

# リリース

`v*`のタグをpushすると、`.github/workflows/release.yml`がWindows・macOS（Apple Silicon / Intel）・Linuxをビルドしてテストし、Releasesへ公開します。入門書のPDFも添付します。

## 手順

1. `main`のCI（Build and test）が通っていることを確認する。
2. `CMakeLists.txt`の`project(hon VERSION x.y.z …)`を新しいバージョンにする。タグと一致しないとリリースは止まる。
3. `docs/publishing-checklist.md`を確認する。
4. ユーザーの了承を得てから、コミットとタグをpushする。
   ```sh
   git tag v0.4.0
   git push origin main v0.4.0
   ```
5. Actionsの「Release」が終わったら、Releasesのページで5つのファイル（Windows、macOS 2種、Linux、入門書PDF）と`SHA256SUMS.txt`を確認する。

## 配布物の注意

- 署名と公証はしていない。macOSとWindowsでは初回起動時に警告が出る。READMEの手順を案内する。
- QtはLGPLの動的リンク。ライセンス文書を配布物へ同梱している（`docs/third-party.md`）。
- 公開リポジトリのGitHub-hosted runnerは無料枠を消費しない。
