# アプリ内蔵MCP

MCPサーバーはhonアプリの中で動きます。別のサーバーexeやPython/Node.jsの起動は不要です。画面とMCPは同じEditorオブジェクトを使い、未保存の文章・画像・ヘッダー・フッターも共有します。MCPによる変更は画面に反映され、GUIの「元に戻す」で取り消せます。

## 接続

1. honアプリ（Windowsは`hon.exe`、Macは`hon.app`）を開き、上部の「MCP」を押します。
2. 「MCPを開始」を押します。
3. 「接続設定をコピー」で設定をコピーし、同じPCのMCPクライアントへ登録します。

Streamable HTTPに対応したクライアントが必要です。設定の形式はクライアントに合わせて調整してください。アプリがコピーする設定は以下の構造です。

```json
{
  "mcpServers": {
    "hon": {
      "url": "http://127.0.0.1:39177/mcp",
      "headers": {
        "Authorization": "Bearer <アプリが生成した接続トークン>"
      }
    }
  }
}
```

接続トークンはユーザーごとに保持し、再起動後も同じ接続設定を使えます。Windowsではユーザー設定に、macOS・Linuxではユーザー設定ディレクトリ内の所有者だけが読み書きできる`mcp-token`ファイルに保存します。以前の設定がある場合は同じトークンを移行して旧設定から削除します。保存先を安全に扱えない場合、MCPは開始しません。「停止する」またはアプリ終了でサーバーを停止します。アプリはMCPを自動開始しません。起動時に開始したい場合はWindowsで`hon.exe --mcp`、Macで`hon.app/Contents/MacOS/hon --mcp`、Linuxで`hon --mcp`を使います。ポート変更は`--mcp --mcp-port 39178`です。

移行は接続設定の互換性を優先するため、移行前に第三者へ漏れたトークンも引き続き有効です。macOS・Linuxでトークンを更新するには、すべてのhonを終了してからユーザー設定ディレクトリの`hon/mcp-token`を削除し、honを再起動して接続設定をコピーし直してください。Linuxの標準的な保存先は`~/.config/hon/hon/mcp-token`です（`XDG_CONFIG_HOME`を設定した場合はその配下）。クライアント側の古い接続設定も更新してください。

サーバーは127.0.0.1だけで待ち受け、Bearerトークン・Host・Originを確認します。インターネットへ公開するサーバーではありません。トークンにはローカル画像の読み込みや編集中の本の変更権限があるため、他人に渡さないでください。

## 操作

| ツール | 引数と用途 |
|---|---|
| get_document | document・revision・dirty・path・page・scope・selection・warningsを取得。未保存の編集も含む |
| preview_page | page（0始まり、省略時は現在のページ）、dpi（72〜180、既定120）、expectedRevision（任意）。未保存の誌面をインラインPNGで返す。フォントの指定・解決結果、文書全体の警告、revisionを付記 |
| preview_image | source（現在の文書が参照するassets/内の画像）、maxDimension（128〜2048、既定1280）、expectedRevision（任意）。配置画像をインラインPNGで返す。拡大はせず、大きい画像だけ縮小 |
| list_templates | XRift入門書のデザインに揃えた9種類のテンプレート文書を取得。book-tech・cover-tech・toc-tech・toc-editorial・chapter-tech・chapter-soft・body-tech・steps・video-guide |
| list_template_catalog | 軽量なテンプレートの名前・用途・カテゴリ・日英タグ |
| get_template | id。1種類の編集可能なテンプレートを取得 |
| list_blocks | 15種類の補足ブロックと編集可能なframes |
| list_assets | ベクターID・実画面素材・検索語・外部ブランド素材の出典 |
| place_block / place_asset | id、page（0始まり）、x/y、expectedRevision。本文へブロック・アイコン・実画面を一回のUndoで配置 |
| set_document | document、expectedRevision。編集中の文書全体を変更。保存はしない |
| save_document | expectedRevision、path（初回のみ必須、絶対パスの.hon.json）。編集中の本を保存 |
| place_image | path（ローカル画像）、scope（page/header/footer）、page（0始まり）、x/y（mm）、expectedRevision。画像を取り込み配置 |
| replace_image | path（ローカル画像の絶対パス）、scope（page/header/footer）、page（0始まり）、frameId、expectedRevision。指定した画像枠の位置・大きさ・書式を保って画像を差し替える |
| export_pdf | filename（book.pdf等）。保存済みプロジェクトのフォルダへ、未保存の編集も含めて全ページ出力 |
| export_png | filename、page（0始まり）、dpi（72〜600）。現在の文書の指定ページを出力 |

`get_document`のrevisionはファイルのハッシュではなく、開いている本とメモリ上の編集状態を識別します。変更系ツールにはこのrevisionを渡してください。GUIで別の本を開いたり、文章を編集した場合、古いrevisionでの変更は失敗します。再読込して変更を適用してください。

文字装飾は各文章枠の`spans`、ヘッダー・フッターは文書直下の`header`・`footer`で操作できます。縦書きは文章枠の`writingMode: "vertical-rl"`、内側の余白は`padding`（mm）、内蔵イラストは`type: "illustration"`と`illustration: "cat" | "rabbit" | "plant"`で指定します。新しい文書は`version: 5`を使用してください。ギャラリー画像の一覧は文書直下の`assets`、共通部分の表示開始ページは`masterStartPage`です。`{title}`・`{page}`・`{pages}`の変数はPDF・PNG出力時も展開されます。詳細は[構成と実装範囲](architecture.md)を参照してください。

## 誌面を見て編集する

`check_layout`は、編集中の文章・コードをHONの描画処理で測ります。文章枠には使用できる幅と高さ、必要な高さ、文字輪郭の上下左右（mm）、行数、あふれの有無を返します。`page`と`frame`は0始まり、`scope`はpage/header/footerです。ヘッダーの変数も各ページで展開します。任意の`expectedRevision`で古い状態の測定を拒否でき、測定は保存・選択・Undo履歴を変えません。

`get_document` → `check_layout` → `set_document` → `preview_page`の順に、枠を広げる、配置を変える、文章を分ける調整ができます。文字を縮めるだけでは、図版との重なりやページ全体の読みやすさは解決しません。数値の確認後も誌面を見て判断します。

保存した本はGUIを開かず、Pythonから同じ基準で確認できます。

```powershell
python scripts/hon-layout.py examples/first-xrift.hon.json --output layout.json
```

内部では`hon --check-layout <本の.hon.json>`を呼びます。終了コードは0が警告なし、1がレイアウト・素材の警告あり、2が文書の読込失敗です。Windowsでは通常のフォントが使える描画環境で実行してください。文字の輪郭を取得できない環境は検証成功にしません。縦書き・コードの計測結果はあふれ判定を返し、横書き文章のような輪郭寸法は返しません。

PythonスクリプトはOSごとの既定ビルド先を使います。Macは`build-macos/hon.app/Contents/MacOS/hon`、Linuxは`build-linux/hon`、Windowsは`build/Release/hon.exe`です。`HON_BUILD_DIR`または`--hon <実行ファイル>`で別のビルドを指定できます。GUIを表示せず実行する場合は`QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software`を指定します。

`get_document` → `preview_page`で誌面を確認します。プレビューの`content`には説明テキストと`image/png`の画像ブロックが入り、`structuredContent`にも寸法・revision・フォント情報が入ります。保存やファイル出力は不要で、ページ・選択・Undo履歴を変えません。文字があふれている誌面も表示し、文書全体の警告を返すため、修正前後の比較に使えます。図版の元画像を確認するときは文書の`source`を`preview_image`へ渡します。

例えば「現在のページを見て、コラムの見出しとポイント欄の余白を揃え、修正後の画像を確認して」と依頼できます。変更前のrevisionで編集し、変更後に再取得したrevisionでプレビューしてください。画像を表示できるMCPクライアントで利用します。

外部の画像生成ツールなどで画像ファイルを用意した場合は、`get_document`で対象の画像枠の`id`とrevisionを取得し、`replace_image`に画像の絶対パス、対象ページ・scope・frameIdとrevisionを渡します。画像枠の位置や大きさを保って差し替え、表示中のページや選択は変えません。変更後は新しいrevisionで`preview_page`と`check_layout`を実行し、画像と説明文の対応や文字のあふれを確認してください。操作画面の説明には実際の画面を使います。編集可能な画像と文章の配置例は[図版と文章を組み合わせた説明ページ](../examples/visual-explanation-README.md)を参照してください。

## プロトコル

MCP `2025-03-26`のStreamable HTTPを使用します。POSTには`Content-Type: application/json`と`Accept: application/json, text/event-stream`を送信します。JSONレスポンスを返し、通知は202で受け付けます。GETのSSEストリームやHTTPセッションは持たず、GET/DELETEは405を返します。`initialize`、`ping`、`tools/list`、`tools/call`、JSON-RPCバッチに対応します。

自動検証では`--mcp --mcp-port 0 --mcp-config <接続設定ファイル>`を使用して、同じアプリのサーバーを動的ポートで開始します。`--mcp-config`の出力にはトークンが含まれるため、Gitには追加しないでください。

## 技術書を増やす

最初は`list_template_catalog`で用途を探し、`get_template`で必要な1種類だけを読みます。`list_templates`は旧クライアント向けに全文の一覧を維持しています。`list_blocks`と`list_assets`のIDを使えば、補足と図版を既存の本文へ配置できます。`set_document`はversion 5のコード枠・ベクター・見開き開始位置・枠線を受け付けます。永続的なテンプレート追加はリポジトリまたは外部ライブラリのJSONに行い、[追加手順](authoring-library.md)に沿ってカタログを再生成します。
