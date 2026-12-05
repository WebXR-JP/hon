# hon

技術書・チュートリアルを作るデスクトップ組版エディターです。Windows、macOS、Linuxで動きます。

![honの編集画面](docs/images/technical-editor.png)

[入門書の見本（PDF）](examples/first-xrift.pdf) · [9種類のテンプレート](docs/templates/README.md)

- テンプレートから本を作り、文章枠・画像枠・コード枠をドラッグで配置できます。
- 日本語フォント4書体を同梱しており、PDF（全ページ）とPNG（300dpi）を書き出せます。
- 本はJSONと画像のフォルダーとして保存するので、Gitで管理できます。
- 内蔵のMCPサーバーから、AIが開いている本を直接編集できます。

## 使う

[Releases](https://github.com/WebXR-JP/hon/releases)からダウンロードして展開し、起動します。

1. 「新しい本を作成」でテンプレートを選び、「保存」で`.hon.json`を作ります。
2. 文章枠をダブルクリックして書きます。枠はドラッグで移動し、右下の角で大きさを変えます。
3. 「画像・素材」から画像や図を配置し、「書き出す」でPDFまたはPNGにします。
4. AIに編集させるときは「MCP」→「MCPを開始」→接続設定をコピーして、MCPクライアントへ貼り付けます。

## 開発

C++17、CMake 3.21以上、Qt 6.5以上が必要です。

```sh
bash ./build.sh   # ビルド（Windowsは npm run build）
bash ./dev.sh     # 開発用に起動（Windowsは npm run dev）
```

テストは`-DBUILD_TESTING=ON`でビルドし、ビルド先で`ctest`を実行します。

## ライセンス

honのソースコードとオリジナルのテンプレート・アイコンは[MIT License](LICENSE)です。XRift・XRift Studioの名称・ロゴ・画面、同梱フォント、Qt、第三者の素材はそれぞれの条件に従います（[Qtとフォント](licenses/THIRD-PARTY.txt)）。
