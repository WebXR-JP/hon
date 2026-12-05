# 構成と実装範囲

`Hon::document` が文書検証、画像取込、保存、文字レイアウト、PDF・PNG出力を担当します。GUIとMCPはこの処理を共有します。保存に成功するまではメモリ中の編集内容と保存済みの版を分けて持ちます。

| ファイル | 役割 |
|---|---|
| src/document.cpp | A4版面、QTextDocument、日本語・画像の描画、共通出力 |
| src/document_storage.cpp | JSON文書の検証・保存、版識別、画像の取り込みと参照 |
| src/templates.cpp | 日本語フォントの選択と旧テンプレートの互換フォールバック |
| src/library.cpp / resources/ | JSONテンプレート・ブロック・素材と外部ライブラリ |
| src/codeframe.cpp | 等幅コード、行番号、軽量な色分け、折り返しとあふれ判定 |
| src/technicalbook.cpp | 完成本とテンプレート素材のインストール |
| src/typography.cpp | 縦書きレイアウト、あふれ判定、書名・ページ番号の展開 |
| src/illustrations.cpp | ねこ・うさぎ・草花のベクター描画 |
| src/editor.cpp | GUIの選択・編集・Undo・ファイル監視 |
| src/pageitem.cpp | 紙面をQQuickPaintedItemへ描画 |
| src/main.cpp | OSに応じた描画バックエンド選択、GUI起動、macOSのファイルOpenイベント |
| src/qmlhost.cpp | QMLエンジンの管理、開発時のホットリロード |
| src/mcpserver.cpp | アプリ内蔵のMCP Streamable HTTP。GUIと同じEditorにアクセス |
| qml/Main.qml / FormatRibbon.qml / AssetLibrary.qml | ページ、見開き、上部書式、分類・検索できる素材 |

## 文書モデル

`version: 5`、`title`、`pageSize: "A4"`、`pages`からなります。ページは一意の`id`と`frames`、必要に応じて短い`title`を持ちます。`firstPageSide`はright（省略時）またはleftで、見開きの組み合わせを指定します。旧version 1〜4の文書も読み込めます。文書直下の`header`・`footer`は全ページ共通の枠配列です。GUIで領域を切り替えると同じ配置操作で編集できます。枠の`id`も文書内で一意です。バージョン違い・未知のフィールドは、情報を落として上書きしないようエラーにします。

文書直下の`assets`はギャラリーに読み込んだ画像の`source`と`name`、任意の`category`・`tags`の配列です。未配置の画像も保存・別名保存時にコピーします。配置した画像を削除してもギャラリーから再利用できます。`masterStartPage`は共通部分の表示を始める1始まりのページ番号です。

各枠には`background`で背景色を指定できます。ヘッダー・フッターを先に描き、その上に各ページの枠を描きます。配列の後ろほど前面になります。

各枠は`type: "text" | "image" | "illustration"`、`x`・`y`・`width`・`height`（mm）を持ちます。座標の原点は紙面左上です。最小寸法は5mm、紙面外への配置は禁止です。

文章枠には`writingMode`（horizontal-tb / vertical-rl）、`padding`（内側の余白、mm）、`text`、`fontFamily`、`fontSize`（pt）、`lineHeight`（倍率）、`color`（Qtが解釈できる色）、`bold`、`italic`、`underline`、`strikeOut`、`highlight`、`align`（left / center / right / justify）を指定できます。`floatImage`・`floatSide`・`floatWidth`（mm）で文章先頭の回り込み画像を指定します。画像枠は`source`を持ち、縦横比を維持して枠内に収まるように描画します。

内蔵イラストの枠は`type: "illustration"`、`illustration: "cat" | "rabbit" | "plant"`、`color`（アクセント色）を持ちます。QPainterのパスで描画し、PDFにはベクターとして出力します。外部画像ファイルは不要です。

本文・共通ヘッダー・フッターにある`{title}`・`{page}`・`{pages}`は描画時に展開します。文字数が変わるため、変数を含む枠では選択文字のspansを適用せず、枠全体の書式を使用します。

画像パスは`assets/`から始まる相対パスのみ。リモートURL・絶対パス・親ディレクトリ参照を読み込まない設計です。JSONの本文はHTMLとして解釈しません。

## 選択文字の装飾

文章枠の`spans`は、重複しない昇順の文字範囲です。`start`と`length`はUTF-16コード単位で、Qtの選択位置と一致します。絵文字のサロゲートペアを分割する範囲は受け付けません。各範囲に`bold`・`italic`・`underline`・`strikeOut`・`color`・`highlight`を指定でき、枠全体の書式に上書きします。

```json
"spans": [
  {"start": 0, "length": 3, "bold": true, "highlight": "#fff2a8"}
]
```

本文の編集では共通する前後部分から挿入・削除箇所を求め、範囲を更新します。範囲内への挿入は直前の装飾を引き継ぎます。「装飾を解除」は範囲に指定された上書きを除き、枠全体の書式へ戻します。本文欄はプレーンテキスト、装飾結果は紙面に表示します。

## 表示と出力

レイアウトは1ptの4倍の座標で文字を配置して、pt単位へ縮小します。横書きの`lineHeight`はフォントサイズ（em）に対する行送りの倍率です。CJKフォントの大きなメトリクスへ二重に倍率を掛けないよう、QTextBlockFormatのFixedHeightで指定します。フォントはピクセルサイズとdesign metricsを用い、ディスプレイDPIに依存した改行の変化を避けます。同じpaintPageをプレビュー・PDF・PNGから使用します。紙面プレビューは論理ピクセルの最大2倍でラスタライズし、OSのdevicePixelRatioはQtが別途反映します。拡大時にはテクスチャの高さを2400論理ピクセルに制限します。縮小時のミップマップとアンチエイリアスを有効にしています。

縦書きはQTextBoundaryFinderの書記素単位で配置します。右から左の行送り、基本的な禁則、句読点・括弧・長音、英字の横倒し、1〜2桁数字の縦中横、文字装飾を扱います。OpenTypeのvert/vrt2字形、ルビ、厳密なJLReq対応は未実装です。縦書きの回り込み画像は検証時に拒否します。

GUIのドラッグ・リサイズはPageItemの一時プレビューだけを更新し、リリース時に1回だけ文書を更新します。枠移動時は現在の編集領域の他の枠と紙面の目安を使って吸着位置を計算し、ガイド線と確定位置を一致させます。本文幅・左右の段への配置も1回の文書変更です。キャンセルでは一時プレビューを破棄します。選択の変更は文書の変更と別の通知にし、押下中に枠のdelegateを作り直さないようにしています。あふれ判定は文書・領域・ページ単位でキャッシュし、サムネイル更新は220msにまとめます。

QQuickPaintedItemの紙面はCPUでラスタライズしたテクスチャです。Qt QuickのQRhiがmacOSではMetal、Windows・LinuxではVulkanのコマンド発行・同期・リソース管理を担当します。起動時にVulkanのローダーへ問い合わせ、使えるドライバーがなければQtの既定（Direct3D・OpenGL）のままにします。`QSG_RHI_BACKEND`・`QT_QUICK_BACKEND`を指定した場合は、その選択を優先します。文字ごとのGPU描画やGPU組版は未実装です。PDFにはQPainterのテキスト描画を使うため、画像だけのPDFにはなりません。フォント埋め込みの可否・字形は使用するフォントにも依存します。

## 保存と同時編集

QSaveFileで原子的に保存します。QLockFileと保存元ファイルのSHA-256を確認し、外部で更新された版に古い編集を上書きしません。MCPは同一プロセスのEditorからメモリ上の文書を読み書きします。変更はGUIと共通のUndo履歴に入ります。get_documentが返す版識別子は、文書インスタンスと編集内容を含みます。MCPの変更と保存は別操作です。GUIはディレクトリを監視し、未保存の編集がなければ外部更新を読み直します。未保存なら警告して保持します。自動マージはしません。

## 参照先

- [W3C JLReq](https://www.w3.org/TR/jlreq/)：日本語組版処理の要件。現状のQtによる改行をJLReq適合と同一視しません。
- [Qt Quick Scene Graph Default Renderer](https://doc.qt.io/qt-6/qtquick-visualcanvas-scenegraph-renderer.html)：QRhiと描画バックエンド。
- [QTextDocument](https://doc.qt.io/qt-6/qtextdocument.html)：文字と画像のレイアウト。
- [MCP Streamable HTTP transport](https://modelcontextprotocol.io/specification/2025-03-26/basic/transports)：ローカルHTTP、JSONレスポンス、認証・Host/Originの検証。

ブラウザのCSS Paged MediaエンジンやTeXは初期版の依存に含めません。完全なCSS・TeX対応が必要な場合は、現在のJSONの任意枠配置との対応を設計してから追加します。

## 画像の取り込み

保存前は一時フォルダに画像を保持し、保存時に本文・ヘッダー・フッターの参照画像を保存先のassetsへコピーします。別名保存も同様です。クリップボード画像はPNGへ変換してから取り込みます。画像の外部アップロードは行いません。アプリを保存せず閉じると一時画像は削除されます。

## 技術書のライブラリ

テンプレート・本文内ブロック・統一アイコンはresourcesのJSONから発見します。--library / HON_LIBRARY_PATHで外部パックを追加でき、同じIDは外部定義を優先します。詳細な定義と追加手順は[authoring-library.md](authoring-library.md)を参照してください。

version 5では`type: "code"`と`type: "vector"`を追加しました。コードはfile name、language、lineNumbers、wrapを持ち、画面とPDFで同じ描画処理です。`borderColor`と`borderWidth`（0〜3mm）はすべての枠に使えます。枠線は外側へはみ出さず内側に描画します。PDFにコードの本文を出力し、コピーには行番号を含めません。コード内の本の変数は展開しません。

GUIの見開きは隣のページを同時に描画し、クリックで編集対象を切り替えます。左右をまたぐ単一枠、ノドや裁ち落としの自動補正、右綴じへの反転は未実装です。通常の横書き・縦書きは継続して使えます。
