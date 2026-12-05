# hon

技術書・チュートリアル・ハンズオン本を高速に作るデスクトップ組版エディターです。Windows、macOS、Linuxで動作します。日本語の本文・明朝・太い見出し・手書きの4書体を同梱しています。

![honの編集画面](docs/images/technical-editor.png)

[15ページの完成技術書](docs/technical-book.md) · [9種類の教材テンプレート](docs/templates/README.md) · [テンプレート・素材を編集する](docs/authoring-library.md)

## できること

- 各操作の実画面と拡大画像で、新規ワールド作成から公開まで進める「はじめてのXRift Studio」15ページを複製して執筆
- XRift入門書のデザインで揃えた9種類のデータ駆動テンプレート。検索と誌面プレビュー
- POINT / TIP / WARNINGや画像付きの説明レイアウトなど22ブロック、43ベクター素材、実画面素材。日英検索、カテゴリ、ドラッグ配置
- ファイル名・行番号・色分け・長い行の折り返しを持つコード枠。元のコードをコピー
- 見開きの表示・2ページテンプレート、上部書式リボン、サイドバーを隠した校正表示
- JSONと素材を外部フォルダーから読み込む `--library`。ビルド後にカタログとサムネイルを自動生成

- 本一冊、表紙、目次、章扉、本文、手順、動画案内を見本付きのテンプレート一覧から選択
- ページのサムネイル一覧、ページの複製・並べ替え。テンプレートのページは現在のページの次に挿入
- 枠のドラッグ移動と右下ハンドルでのリサイズ。操作中に紙面が追従し、1回の操作を1回のUndoで取り消せる
- ホイールでスクロール、Shift＋ホイールで横移動、Ctrl＋ホイールでカーソル位置を中心に拡大縮小。中ボタンのドラッグで紙面を移動
- 内容・書式・配置を分けた編集欄。ダブルクリックですぐ文章を編集。日本語IME、文字数、0.25pt単位のサイズ指定
- 選択文字の太字・斜体・下線・取り消し線・文字色・背景ハイライト。本文を編集しても装飾範囲が追従
- 枠ごとのフォント・サイズ・行間・内側の余白・背景色・揃え。見出し・本文・注釈・メモの書式と、あふれた文章のサイズ調整
- 画像ギャラリーへの一括読み込み、クリップボード貼り付け、ドラッグ配置、画像枠の位置や大きさを保った差し替え。OpenAI APIによる画像生成にも対応（APIキー・通信・料金が必要）
- 拡大しても輪郭が崩れない、ねこ・うさぎ・草花のイラストを紙面へ配置
- 共通ヘッダー・フッターの編集、書名とページ番号の配置、表示を開始するページの指定。表紙を除外できる
- ページの見出しとページ番号から目次を作成。入りきらない目次は複数ページに分割
- 余白ガイド・定規・グリッド・5mm吸着。移動中は他の枠や紙面の目安に揃う位置をガイドで表示し、本文幅や2段組みにもワンクリックで配置
- 高解像度の紙面プレビュー、日本語フォントの自動選択。紙面と同じ配置で全ページPDF・300dpi PNGを書き出し
- JSONと相対パスの画像によるGit管理、Undo / Redo、別名保存、外部変更の自動読込
- アプリ内蔵MCPから、画面と同じ未保存の文書を直接編集・保存・出力。誌面と配置画像をインラインPNGで確認し、フォントの代替も検出

## Windowsで使う

[Releases](https://github.com/WebXR-JP/hon/releases)から `hon-windows-x64.zip` をダウンロードし、ZIPを展開して `hon.exe` を実行します。DLLや`qml`、`plugins`等は削除せず、展開したフォルダごと使ってください。描画にはVulkanを使い、Vulkanが使えない環境（仮想マシン、リモートデスクトップ、古いドライバー）ではDirect3Dで起動します。

1. 「新しい本」で見本を見ながらテンプレートを選びます。「本一冊」から始めると、表紙・目次・本文が揃います。
2. 左側で書名を入力し、「保存」で `.hon.json` を作成します。
3. 紙面の文章枠をダブルクリックすると、右側の「内容」で文章を編集できます。上部のリボンでフォント・縦書き・行間・枠線・寸法・位置を調整します。
4. 枠をドラッグして移動し、選択した枠の右下をドラッグしてサイズを変えます。移動中に枠の端や中央が他の枠や紙面の目安に近づくとガイドが表示され、位置が揃います。上部の「ページ設定」を開くと「自動整列」でこの補助を切り替えられます。枠の選択中は矢印キーで1mm、Shift＋矢印で5mm動かし、Ctrl+Dで複製します。矢印キーの移動量は5mm吸着の設定に影響されません。枠が未選択なら←／↑で前ページ、→／↓で次ページへ移動します。選択を解除するにはEscapeを押します。PageUp／PageDownと紙面上部の‹／›でもページを送れます。見開き表示では見開き単位で進みます。
5. ホイールで紙面を上下へ、Shift＋ホイールで左右へ移動します。Ctrl＋ホイールで拡大縮小、Ctrl+0または「全体」でページ全体を表示します。
6. 「画像・素材」→「画像を読み込む」で写真やイラストをまとめて取り込みます。画像と内蔵イラストは、クリックまたは紙面へのドラッグで配置できます。画像枠を選んで右側の「画像を差し替える」から別の画像を選ぶと、位置や大きさを保ったまま入れ替えられ、Undoで戻せます。Ctrl+Shift+Vでクリップボード画像も使えます。
7. 「＋ ページを追加」から、章扉・解説・本文などを追加します。枠のない場所をクリックすると、このページに目次を作る操作と、柱・ページ番号の配置が表示されます。
8. 共通ヘッダー・フッターでは `{title}` を書名、`{page}` をページ番号、`{pages}` を総ページ数として使えます。表示開始ページを2にすると、表紙には表示しません。初期配置は上10mm、下279mmです。
9. 「見開き」で左右を並べ、「見た目を確認」でサイドバー・書式リボン・枠やガイドを隠して確認し、「書き出す」からPDFまたはPNGを選びます。文章のあふれや画像欠落がある場合は、先に修正箇所を表示します。
10. AIから編集する場合は「MCP」→「MCPを開始」→「接続設定をコピー」を使います。新しいテンプレート・縦書き・内蔵イラスト・ギャラリーも同じ文書形式で編集できます。

枠を選んでリボンの「配置」から「本文の幅に合わせる」「左の段に合わせる」「右の段に合わせる」を選ぶと、本文領域の幅または2段組みの幅と位置をまとめて設定できます。高さや内容は変わらず、操作はUndoで戻せます。段を狭くした後は文章のあふれを確認してください。

[図版と文章を組み合わせた説明ページ](examples/visual-explanation-README.md)は、AI生成の挿絵と編集できる見出し・説明を組み合わせた2ページの見本です。見本を開いたら、まず「名前を付けて保存…」で書き込み可能な場所に保存し、外部の画像生成ツールなどで用意した画像ファイルへの差し替えや文章の編集を始めてください。正確な操作の説明には生成された画面ではなく、実際の画面や正確な図を使ってください。

「画像・素材」でカテゴリを「説明」にすると、図版と要点、画像で変化を比較、画像付き3手順、画面の注目箇所などのブロックを選べます。クリックまたは紙面にドラッグして配置し、画像と文章をそれぞれ編集できます。挿入はUndo一回で取り消せます。

### 画像を生成して配置・差し替える

1. 新しい画像を置く場合は上部の「挿入…」→「画像を生成…」を選びます。既存の画像を入れ替える場合は紙面で画像枠を選び、右側の「画像を生成して差し替える」を押します。画像付きの説明ブロックの画像枠も選べます。
2. 作りたい図版の説明、横長・正方形・縦長を指定し、OpenAI APIキーを入力します。起動時の環境変数 `OPENAI_API_KEY` を使う場合、キー欄は空欄にできます。
3. 「生成して配置する」または「生成して差し替える」を押すと、説明文をOpenAIに送信します。完了すると新しい画像枠が配置されるか、画像枠の位置や大きさを保ったまま生成画像に差し替わります。どちらもUndoで戻せます。生成中は中止できます。生成中に文書や対象の画像枠が変わった場合、結果を別の枠へ適用しません。

この操作にはインターネット接続と画像生成が利用可能なOpenAI APIアカウント・APIキーが必要で、APIの利用料金が発生します。APIの利用料金はChatGPTの契約とは別です。開始後に中止した場合も処理状況により料金が発生することがあります。入力したキーはhonの設定や文書に保存しません。APIキーの取得・利用条件や料金は[OpenAIの画像生成ガイド](https://developers.openai.com/api/docs/guides/image-generation)と[料金表](https://openai.com/api/pricing/)を確認してください。挿絵や背景に活用し、操作画面、正確な図や文字は実画面・ネイティブの図形や文章枠を使います。

目次は作成時点の見出しとページ番号を取り込みます。見出しの変更やページの並べ替え後は、目次ページで再作成してください。「あふれた文章を枠に収める」は文字を8ptまで縮小します。さらに小さくする必要がある場合は、文章を分けるか枠を広げてください。

新規作成・ファイルを開く・終了時には未保存の変更を確認します。既存の別ファイルへの別名保存はできません。新しい名前を指定してください。

## Macで使う

[Releases](https://github.com/WebXR-JP/hon/releases)から `hon-macos-arm64.zip`（Apple Silicon）または `hon-macos-x86_64.zip`（Intel）をダウンロードし、ZIPを展開して `hon.app` を開きます。Qt/QMLライブラリと日本語フォントをアプリ内に同梱した、macOS 12以上向けの開発用配布物です。`hon.app` はフォルダー全体で扱い、`Contents` 内のファイルを削除しないでください。Developer IDによる署名・公証は行っていません。

初回起動がmacOSにブロックされた場合は、入手元を確認したうえで、起動を試した後に「システム設定」→「プライバシーとセキュリティ」→「このまま開く」を使います。表示や手順はmacOSのバージョンにより異なります。[Appleの起動手順](https://support.apple.com/ja-jp/102445)を参照してください。

Macの画面描画には標準でMetalを使います。保存・Undo・コピーなどのショートカットはCommandキーです。Windowsの操作説明にあるCtrl+D、Ctrl+0、Ctrl+Shift+Vは、MacではCommand+D、Command+0、Command+Shift+Vを使います。Command＋ホイールで拡大縮小できます。

コマンドラインから起動する場合はアプリ内の実行ファイルを指定します。PDF/PNGの書き出しとMCPも同じ実行ファイルから利用できます。同梱の見本は `hon.app/Contents/Resources/examples`、ライセンスと説明は `hon.app/Contents/Resources/doc/hon` にあります。アプリ内の見本を開いて編集する場合は、最初に「名前を付けて保存…」で書類フォルダーなど書き込み可能な場所へ保存してください。

```sh
./hon.app/Contents/MacOS/hon ./hon.app/Contents/Resources/examples/first-xrift.hon.json
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  ./hon.app/Contents/MacOS/hon ./hon.app/Contents/Resources/examples/first-xrift.hon.json --export-book ./exported-book --page-images
```

### Macで開発する

C++17、CMake 3.21以上、Ninja、Qt 6.5以上、XcodeのCommand Line Toolsが必要です。CIはQt 6.8.3を使い、Apple SiliconとIntelの両方でビルド・テスト・配布物の確認を行います。[Qt 6.8のmacOS対応条件](https://doc.qt.io/qt-6.8/macos.html)は、ビルド環境がXcode 15以上、実行環境がmacOS 12以上です。

Qt公式SDKを使う場合は、macOS版Qtをインストールして場所を指定します。`HON_QT_PATH` の代わりに `CMAKE_PREFIX_PATH` または `QTDIR` でも指定できます。

```sh
xcode-select --install
export HON_QT_PATH="$HOME/Qt/6.8.3/macos"
bash ./build.sh
open ./build-macos/hon.app
bash ./dev.sh                         # QMLホットリロード
bash ./dev.sh ./examples/first-xrift.hon.json
```

HomebrewのQtを使う場合は `brew install cmake ninja qt` を実行します。スクリプトがHomebrewのQtを検出します。Qt公式SDKとHomebrewのQtが両方ある場合は、使うSDKを `HON_QT_PATH` で指定してください。

npmを使う場合は `npm run build:mac` / `npm run dev:mac`、Debugビルドだけなら `npm run build:mac:debug` です。`npm install` は不要です。通常の出力先は `build-macos/hon.app`、開発用は `build-macos-debug/hon.app` です。C++変更後は本を保存してアプリを終了し、もう一度起動コマンドを実行します。`HON_BUILD_DIR`、`HON_BUILD_TYPE`、`CMAKE_BUILD_PARALLEL_LEVEL` で出力先・構成・並列数を指定できます。初回ビルドは日本語フォントを約30MB取得して検証します。[オフライン用キャッシュ](docs/fonts.md)も利用できます。

Qt/QMLを同梱した配布フォルダーを作るには、次を実行します。CMakeのインストール時に `macdeployqt` が依存ライブラリをアプリへ配置します。

```sh
bash ./build.sh -DHON_DEPLOY_RUNTIME=ON
cmake --install build-macos --prefix "$PWD/dist/hon-macos-$(uname -m)"
ditto -c -k --sequesterRsrc --keepParent "dist/hon-macos-$(uname -m)" "dist/hon-macos-$(uname -m).zip"
```

通常は開発しているMacと同じCPU向けにビルドします。両方のCPUに対応するUniversalアプリを作る場合は、Universal版のQt SDKを使い、ビルド時に `'-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64'` を追加してください。新しいQtを使った配布物の最小macOSバージョンは、そのQtの対応条件に従います。

CMakeを直接使ってテストする場合は、アプリバンドル内の実行ファイルを指定します。

```sh
cmake -S . -B build-macos -G Ninja -DCMAKE_PREFIX_PATH="$HON_QT_PATH" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build-macos --parallel
ctest --test-dir build-macos --output-on-failure
python3 tests/mcp_test.py build-macos/hon.app/Contents/MacOS/hon
python3 tests/hot_reload_test.py build-macos/hon.app/Contents/MacOS/hon
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software python3 tests/layout_test.py build-macos/hon.app/Contents/MacOS/hon
python3 scripts/build-docs.py build-macos/hon.app/Contents/MacOS/hon dist/docs
```

## Linuxで使う

[Releases](https://github.com/WebXR-JP/hon/releases)から`hon-linux-x64.tar.gz`をダウンロードして展開し、`hon-linux-x64/bin/hon`を実行します。Qt/QMLライブラリを同梱したUbuntu 24.04 x86_64向けの開発用配布物です。古いglibcのディストリビューションでは、ソースからビルドしてください。展開したフォルダー内の`lib`、`plugins`、`qml`等を残して使います。同梱の見本は`hon-linux-x64/share/hon/examples/`にあります。見本を編集する場合は、先に「名前を付けて保存…」で書き込み可能な場所へ保存してください。

Ubuntu 24.04で必要なシステムライブラリとドライバー：

```sh
sudo apt-get update
sudo apt-get install libgl1 libxkbcommon-x11-0 libxcb-cursor0 libvulkan1 mesa-vulkan-drivers
./hon-linux-x64/bin/hon
```

Vulkanが標準で、使えない環境ではOpenGLで起動します。GPU・ドライバーやリモートデスクトップとの相性がある場合は、明示的に`QSG_RHI_BACKEND=opengl ./hon-linux-x64/bin/hon`、または`QT_QUICK_BACKEND=software ./hon-linux-x64/bin/hon`を指定できます。ヘッドレスのPDF書き出しには`QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software`を指定します。

### Linuxで開発する

C++17、CMake 3.21以上、Ninja、Qt 6.5以上（CIは6.8.3）が必要です。Qt 6.4のディストリビューション標準パッケージは使えません。Qt公式SDKを使う場合は`CMAKE_PREFIX_PATH`を設定します。Qt 6.5以上の開発パッケージがあるディストリビューションでは、Qt Base / Declarative開発パッケージとQuick Controls / Dialogs / Layouts / Window / Templates / QML WorkerScriptの実行時モジュールが必要です。

```sh
export CMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/gcc_64
bash ./build.sh
./build-linux/hon
bash ./dev.sh                         # QMLホットリロード
bash ./dev.sh ./examples/first-xrift.hon.json
```

npmを使う場合は`npm run build:linux` / `npm run dev:linux`です。C++変更後はアプリを保存して終了し、もう一度起動コマンドを実行します。`HON_BUILD_DIR`、`HON_BUILD_TYPE`、`CMAKE_BUILD_PARALLEL_LEVEL`で出力先・構成・並列数を指定できます。初回ビルドは日本語フォントを約30MB取得して検証します。オフライン用キャッシュは[同梱書体の説明](docs/fonts.md)を参照してください。

Linux配布フォルダーを作るには`patchelf`もインストールし、次を実行します。

```sh
bash ./build.sh -DHON_DEPLOY_RUNTIME=ON -DCMAKE_INSTALL_BINDIR=bin -DCMAKE_INSTALL_LIBDIR=lib
cmake --install build-linux --prefix "$PWD/dist/hon-linux-x64"
tar -C dist -czf dist/hon-linux-x64.tar.gz hon-linux-x64
```

通常のシステムへのインストールでは`HON_DEPLOY_RUNTIME=OFF`（既定）とし、QtをOS側で管理できます。`cmake --install`にはデスクトップエントリーも含まれます。開発中にカタログ生成を省く場合だけ`-DHON_BUILD_CATALOG=OFF`を使い、配布前には既定のONで全カタログを確認してください。

## ファイルと共有

```text
my-book/
  book.hon.json
  assets/
    <画像内容のSHA-256>.png
```

このフォルダ全体をGitで管理・共有してください。ZIPにする場合もフォルダ全体を含めます。受け取った人はJSONを「開く」で読み込めます。本文はJSON内のテキストと、選択文字の装飾を表すspansで保存します。画像は埋め込まず、追加時に`assets`へコピーされます。同じ画像は重複保存しません。

新規テンプレートは同梱のNoto Sans JPを、縦書きや読みものはNoto Serif JPを優先します。Dela Gothic OneとYomogiもフォント一覧の先頭から選べます。[書体の用途とライセンス](docs/fonts.md)を参照してください。既存の本に保存されたフォント指定は維持し、OSにインストールされた書体も引き続き使えます。外部フォントを使う場合は、共有先にも同じ書体が必要です。

## Windowsで開発を始める（JS開発者向け）

普段はリポジトリのルートで、この1コマンドを実行します。

```powershell
npm run dev
```

`npm install` は不要です。npmはコマンドの入り口として使っているだけで、アプリ本体はQt / C++ / QMLです。初回のビルド、起動に必要なQtファイルのコピー、ホットリロード付き起動をまとめて行います。このPCにある `C:/Qt/6.8.3/msvc2022_64` は自動検出します。

### 毎日の操作

| やりたいこと | コマンド／操作 | JS開発でいうと |
|---|---|---|
| 開発用に起動 | `npm run dev` | 開発サーバーを起動 |
| 見本の本で起動 | `npm run dev -- -Book .\examples\first-xrift.hon.json` | 見本データ付きで起動 |
| 画面を変更 | `qml/Main.qml` などを編集して保存 | コンポーネントを変更してHMR |
| 本体の処理を変更 | `src/` を編集→アプリで本を保存→アプリを閉じる | ビルドが必要な処理の変更 |
| 配布向けにビルド | `npm run build` | 本番ビルド |
| 開発用ビルドだけ実行 | `npm run build:debug` | 開発用の出力を作る |
| 開発を終了 | ソースに変更がなければアプリを閉じる。監視だけ止めるならターミナルでCtrl+C | 開発サーバーを止める |

`qml/` は画面・レイアウト・ボタンなどのUIです。QMLはJSONに似た宣言的な書き方で、イベント処理にはJavaScriptが使えます。まず `qml/Main.qml` の色やラベルを変更して保存すると、再ビルドせず画面に反映されます。表示に失敗する変更はステータス欄で知らせ、前の画面を残します。

`src/` は本のデータ、保存、描画、MCPなどのC++処理です。`npm run dev` はC++と `CMakeLists.txt` の変更も監視します。変更があるとターミナルに案内を出し、アプリを閉じた後に自動でビルドして起動し直します。ビルドに失敗したら、修正して保存すると再試行します。再起動では未保存の内容やUndo履歴は引き継げないので、アプリの「保存」を使ってから閉じてください。`-Book` で指定した本を開き直し、指定がなければ新しい本の画面になります。別の本を編集していた場合は「開く」で読み込んでください。

Ctrl+Cは監視を終了します。開いているアプリは残るため、本を保存してからウィンドウを閉じてください。

### 初めてのPCで必要なもの

Windowsでは次のものをインストールし、ターミナルを開き直します。

1. **Visual Studio 2022 Build Tools**：「C++によるデスクトップ開発」を選択。MSVCとWindows SDKが必要です。
2. **Qt 6.5以上**：**MSVC 2022 64-bit**版を選択。このプロジェクトの開発・CIはQt 6.8.3を使っています。
3. **CMake 3.21以上**：インストール時にPATHへ追加します。
4. **Node.js / npm**：`npm run` のショートカットを使う場合に必要です。

スクリプトがCMakeの設定とQtのDLL・プラグインのコピーまで行うので、毎回開発者ターミナルの準備をする必要はありません。Qtは既存のビルド設定、PATH、`C:/Qt` の順で探します。別の場所にインストールした場合は指定できます。

```powershell
npm run dev -- -QtPath D:\Qt\6.8.3\msvc2022_64
```

Node.jsなしでも同じ操作ができます。PowerShellの実行ポリシーで止まる場合は、こちらのコマンドを使ってください。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\dev.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

`npm run build` の出力は `build/Release/hon.exe`、開発用は `build/Debug/hon.exe` です。ビルド中は同じ構成のアプリを閉じておきます。Releaseを他のPCへ渡す際は、QtのDLLやプラグインも含めたフォルダが必要です。配布用ZIPは冒頭のGitHub Actionsの成果物を使えます。

### 困ったとき

| 症状 | 対処 |
|---|---|
| `npm` / `cmake` が見つからない | インストール後にターミナルを開き直す。npmがなければ上のPowerShellコマンドを使う |
| Qtが見つからない | MSVC 2022 64-bit版を確認し、`-QtPath` を指定する |
| CMakeがVisual Studioを見つけられない | Build Toolsの「C++によるデスクトップ開発」を追加する |
| 起動中なのでビルドできない | 本を保存し、同じDebug／Releaseのアプリを閉じる |
| QMLを保存しても画面が変わらない | `npm run dev` で起動しているか確認。IME変換を確定する。ステータス欄に読み込みエラーがあればQMLを修正する |
| 画面が描画されない | グラフィックドライバーを更新する。直らなければ`QT_QUICK_BACKEND=software`を指定して起動する |

### CMakeを直接使う場合

C++17、CMake 3.21以上、Qt 6.5以上（開発・CIは6.8.3）。Qt Core / Gui / Quick / Qml / QuickControls2 / Networkが必要です。テストにはQt Testも必要です。

WindowsではQtのMSVC 2022 64-bit版とVisual Studio C++ Build Toolsをインストールし、Qtの環境が有効な開発者ターミナルで実行します。

```powershell
cmake -S . -B build -A x64 -DBUILD_TESTING=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
python tests/mcp_test.py build/Release/hon.exe
python tests/hot_reload_test.py build/Release/hon.exe
$env:QT_QPA_PLATFORM = 'windows'; $env:QT_QUICK_BACKEND = 'software'
python tests/layout_test.py build/Release/hon.exe
Remove-Item Env:QT_QPA_PLATFORM, Env:QT_QUICK_BACKEND
python scripts/build-docs.py build/Release/hon.exe dist/docs
.\build\Release\hon.exe
```

Qtが見つからない場合は `-DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64` を追加します。

Linuxでもビルド可能です。

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/gcc_64 -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
python3 tests/mcp_test.py build/hon
python3 tests/hot_reload_test.py build/hon
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software python3 tests/layout_test.py build/hon
./build/hon
```

CTestは文書・エディター・画面内ナビゲーションを検証します。Pythonの統合テストは実行ファイルを起動し、MCPの認証と保存、QMLの再読み込み、ネイティブ描画の文字切れを確認します。MCPとホットリロードのテストにはローカルTCP接続が必要です。これらのテストはWindows、macOS、LinuxのCIでも実行します。

### QMLのホットリロード

ビルドしたアプリを、ソースの `qml` ディレクトリを指定して起動します。リポジトリのルートで実行する例です。

```powershell
.\build\Debug\hon.exe --hot-reload .\qml
```

Releaseビルドの場合は `Debug` を `Release` に置き換えてください。既存の本も同時に開けます。

```powershell
.\build\Debug\hon.exe .\examples\first-xrift.hon.json --hot-reload .\qml
```

QML・JavaScript・`qmldir` の変更を監視し、保存から約350ms後に画面を再生成します。ファイルの追加・削除・名前変更にも対応します。本の内容、未保存の変更、Undo / Redo、選択中のページと枠、MCP接続は同じC++オブジェクトに保持します。ウィンドウの位置・サイズ、編集欄と素材欄のタブ、プレビュー表示も引き継ぎます。ズーム・スクロール位置や開いているダイアログは初期状態に戻ります。日本語IMEの変換中は再読み込みを待ちます。

QMLの読み込みに失敗した場合は現在の画面を維持し、ステータス欄に表示します。修正して保存すると再試行します。起動時に読み込めない場合は終了します。通常起動は実行ファイル内のQMLを使用します。

C++の変更には再ビルドとアプリの再起動が必要です。普段は `npm run dev` がアプリを閉じた後のビルドと再起動を担当します。既存の `scripts/watch-build.ps1` はアプリを起動せず、変更時の自動ビルドだけを行いたい場合に使えます。Windowsでは起動中の実行ファイルを上書きできないため、この監視ビルドを使う場合はアプリを閉じておいてください。

## 画面描画と組版の現在地

ウィンドウの描画は **Qt QuickのQRhi経由で、Windows/LinuxではVulkan、macOSではMetal** を標準に選択します。Windows/LinuxでVulkanが使えないときは、Qtの既定（Direct3D・OpenGL）で起動します。`QSG_RHI_BACKEND` や `QT_QUICK_BACKEND` で明示したバックエンドも使えます。テキストのシェーピングと紙面描画はCPU上のQTextDocument / QPainterで行い、その画像をGPUで合成します。PDFは同じ紙面描画処理から文字をベクター出力し、ウィンドウのスクリーンショットをPDFに貼る方式ではありません。

W3Cの日本語組版処理の要件（JLReq）を開発上の参照先としていますが、**W3C完全準拠は未達・未検証**です。現在の改行・フォント処理はQtに依存します。ルビ、OpenTypeの縦書き字形への完全な対応、厳密な禁則・約物調整、ページをまたぐ自動流し込み、段落単位のスタイル、見開き、印刷所向けCMYK・塗り足しは未実装です。縦書きは文字を上から下、行を右から左へ配置し、句読点の位置・括弧と長音の回転・英数字の横倒し・1〜2桁の数字の縦中横・基本的な行頭行末禁則を扱います。縦書きの両端揃え・画像の回り込みには未対応です。ページや文章枠は手動で追加します。画像の周囲の任意形状への回り込みはなく、文章枠の先頭に1枚だけ左右に配置できます。文字装飾は選択範囲と枠全体の両方に対応しています。

次の段階では、JLReqに沿った改行のテスト、文章枠間の連結、自動改ページを優先します。Vulkanを学ぶための直接描画は、共通の版面座標を保ちながら `PageItem` を置き換える方針です。

- [構成と実装範囲](docs/architecture.md)
- [テンプレート・素材の追加とCodex向け手順](docs/authoring-library.md)
- [完成したXRift技術書](docs/technical-book.md)
- [MCP接続と操作](docs/mcp.md)
- [Qtのライセンスについて](docs/third-party.md)
- [画面の文言と翻訳](resources/i18n/README.md)
- [公開前の確認](docs/publishing-checklist.md)

## 画面の文言と翻訳

画面の日本語は`resources/i18n/ja.json`の1ファイルにまとめています。文言を直すときはこのファイルだけを編集します。`resources/i18n/en.json`のように言語のファイルを追加すると翻訳でき、足りない文言は日本語で表示します。`bash ./dev.sh`で起動している間は、保存するとすぐ画面に反映します。

## ライセンス

honのソースコードとオリジナルのテンプレート・アイコンは[MIT License](LICENSE)です。XRift・XRift Studioの名称・ロゴ・画面、同梱フォント、Qt、第三者の素材はそれぞれの条件に従います。


## 更新したXRift入門書と教材テンプレート

[はじめてのXRift Studio](docs/technical-book.md)は15ページ・7章の入門書です。1ページ・2段組の目次、基本操作に対応する公開済み6動画の本文対応、PDFのリンクとしおりを備えています。既存の技術書テンプレートIDを維持して更新し、動画案内も再利用できる形にしました。原稿の再生成とネイティブ書き出しは同ガイドを参照してください。
