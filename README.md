# hon

技術書・チュートリアルを作るデスクトップ組版エディターです。Windows、macOS、Linuxで動きます。

![honの編集画面](docs/images/technical-editor.png)

[ダウンロード](https://github.com/WebXR-JP/hon/releases) · [入門書の見本（PDF）](examples/first-xrift.pdf) · [9種類のテンプレート](docs/templates/README.md)

テンプレートを選んで文章・画像・コードの枠を配置し、PDFかPNGに書き出します。本はJSONと画像のフォルダーとして保存するので、Gitで管理できます。内蔵のMCPサーバーを使うと、AIが開いている本を直接編集できます。

## 開発

C++17、CMake 3.21以上、Qt 6.5以上が必要です。

```sh
bash ./build.sh   # ビルド（Windowsは npm run build）
bash ./dev.sh     # 開発用に起動（Windowsは npm run dev）
```

## ライセンス

honのソースコードとオリジナルのテンプレート・アイコンは[MIT License](LICENSE)です。XRift・XRift Studioの名称・ロゴ・画面、同梱フォント、Qt、第三者の素材はそれぞれの条件に従います（[Qtとフォント](licenses/THIRD-PARTY.txt)）。
