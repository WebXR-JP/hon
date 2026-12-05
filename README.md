# hon

技術書・チュートリアルを作るデスクトップ組版エディターです。Windows、macOS、Linuxで動きます。

![honの編集画面](docs/images/technical-editor.png)

[入門書の見本（PDF）](examples/first-xrift.pdf) · [9種類のテンプレート](docs/templates/README.md)

## できること

- テンプレートから本を作り、文章枠・画像枠・コード枠をドラッグで配置する
- 入門書「はじめてのXRift Studio」（15ページ）を複製して、自分のチュートリアルを書く
- 日本語フォント4書体（Noto Sans JP、Noto Serif JP、Dela Gothic One、Yomogi）を同梱
- PDF（全ページ）とPNG（300dpi）を書き出す
- 本はJSONと画像のフォルダーとして保存するので、Gitで管理できる
- 内蔵のMCPサーバーから、AIが開いている本を直接編集できる

## 使う

[Releases](https://github.com/WebXR-JP/hon/releases)からダウンロードして展開します。

| OS | ファイル | 起動 |
|---|---|---|
| Windows | `hon-windows-x64.zip` | `hon.exe`（フォルダーごと使う） |
| macOS | `hon-macos-arm64.zip` / `hon-macos-x86_64.zip` | `hon.app` |
| Linux（Ubuntu 24.04） | `hon-linux-x64.tar.gz` | `hon-linux-x64/bin/hon` |

- 署名していないため、初回の起動でOSの警告が出ることがあります。macOSは「システム設定」→「プライバシーとセキュリティ」→「このまま開く」で起動します。
- Linuxは先に`sudo apt-get install libgl1 libxkbcommon-x11-0 libxcb-cursor0 libvulkan1 mesa-vulkan-drivers`を実行します。
- 画面が描画されないときは、環境変数`QT_QUICK_BACKEND=software`を指定して起動します。

基本の流れ：

1. 「新しい本を作成」でテンプレートを選び、「保存」で`.hon.json`を作る。
2. 文章枠をダブルクリックして書く。枠はドラッグで移動し、右下の角で大きさを変える。
3. 「画像・素材」から画像や図を配置する。
4. 「書き出す」でPDFまたはPNGにする。
5. AIに編集させるときは「MCP」→「MCPを開始」→接続設定をコピーして、MCPクライアントへ貼り付ける。

## コマンドライン

```sh
hon book.hon.json                                    # 本を開く
hon book.hon.json --export-book out --page-images    # PDFとページ画像を書き出す
hon --check-layout book.hon.json                     # 文章のあふれと画像の欠落を検査
hon --check-i18n                                     # 画面の文言の欠落を検査
```

画面なしで書き出すときは`QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software`を付けます。

## 開発

C++17、CMake 3.21以上、Qt 6.5以上が必要です（CIはQt 6.8.3）。

| OS | 準備 | ビルド | 開発用に起動（QMLは保存で反映） |
|---|---|---|---|
| macOS | `brew install cmake ninja qt` | `bash ./build.sh` | `bash ./dev.sh` |
| Linux | Qtとninja-build | `bash ./build.sh` | `bash ./dev.sh` |
| Windows | Visual Studio 2022 Build Tools、Qt（MSVC 2022 64-bit）、CMake | `npm run build` | `npm run dev` |

- Qtの場所は`HON_QT_PATH`（Windowsは`-QtPath`）で指定できます。
- 初回のビルドでフォントを約30MB取得します。
- テストは`-DBUILD_TESTING=ON`でビルドし、ビルド先で`ctest`を実行します。

| 場所 | 内容 |
|---|---|
| `qml/` | 画面 |
| `src/` | 本のデータ、保存、描画、MCP |
| `resources/templates/`、`resources/blocks/`、`resources/assets/` | テンプレート、本文内ブロック、素材 |
| `resources/i18n/ja.json` | 画面の文言（[書き方](resources/i18n/README.md)） |
| `resources/technical-book/` | 入門書の原稿 |
| `.claude/skills/` | 入門書の更新、日本語の校正、リリースの手順 |

## 入門書「はじめてのXRift Studio」

原稿は`resources/technical-book/pages/`にあります。編集したら次で作り直します。

```sh
python3 scripts/make-tech-book.py
hon --check-layout examples/first-xrift.hon.json
```

## ライセンス

honのソースコードとオリジナルのテンプレート・アイコンは[MIT License](LICENSE)です。XRift・XRift Studioの名称・ロゴ・画面、同梱フォント、Qt、第三者の素材はそれぞれの条件に従います（[Qtとフォント](licenses/THIRD-PARTY.txt)）。
