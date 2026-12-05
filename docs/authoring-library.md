# 技術書のテンプレートと素材を増やす

内蔵誌面はXRift入門書のデザインに揃えた9種類です。22種類の本文内ブロック、43種類の共通ベクター素材、3種類のマスコット、実画面素材、18件のブランド素材の出典を保持しています。保存済み文書、縦書きの編集、ギャラリー、共通部分、MCPは引き続き利用できます。

[全テンプレートとサムネイル](templates/README.md) · [完成したXRift本](technical-book.md)

## 本を作りながらエディターを改善する

完成した本の読みやすさを、HONの改善の基準にします。原稿をその場だけで調整せず、他の本でも使える誌面・ブロック・素材としてライブラリへ戻します。

- 同じ用途の誌面が読みにくい場合は、既存テンプレートの余白、文字の階層、図版の大きさを改善します。
- 既存の配置では説明しにくい場合は、承認デザインの9テンプレートを調整し、コード枠・図形・本文内ブロックを組み合わせます。
- 編集操作や描画の制約が原因の場合は、編集機能や共通の描画処理を改善します。JSONだけで解決できる誌面はJSONで実装します。
- 初めて操作する読者向けの手順は、実画面、操作する場所、日本語の案内、操作後の結果を組み合わせます。不要な説明のためにページを増やしません。
- 追加した表現は、本文と実素材を入れた完成例を用意し、HONのPDF・PNG出力で確認します。改善した表現をサンプル本とカタログにも反映します。

## 配置と責任

| 場所 | 内容 |
|---|---|
| resources/templates/*.json | 1用途につき1ファイル。名前、分類、説明、書式、配置、原稿 |
| resources/blocks/*.json | POINT / TIP / NOTE / WARNING / IMPORTANT / TRY / CHECK / QUESTION / ANSWER / MEMO / REFERENCE |
| resources/assets/*.json | 日英の検索語、カテゴリ、アイコンのパス、画像の対応、ブランドの出典 |
| resources/assets/** | 新しい共通図版のPNG・JPEG・WebP・BMP |
| resources/technical-book/ | 完成本の原稿と、表紙・実画面 |
| examples/first-xrift.hon.json と examples/assets/ | honで直接開ける15ページの本 |
| docs/templates/ | ネイティブ描画から生成したカタログとサムネイル |
| src/library.cpp | JSONの発見、フォント役割の解決、素材の読み込み |
| src/codeframe.cpp | コードの組版と色分け。画面・PDFで共通 |

誌面の編集のためにMain.qmlやC++へ分岐を追加する必要はありません。選択一覧はJSONの9定義から作り、C++の古い工場は互換処理用として残しています。

## 内蔵誌面と独自ライブラリ

内蔵のbook-tech、cover-tech、toc-tech、toc-editorial、chapter-tech、chapter-soft、body-tech、steps、video-guideを維持します。別デザインのテンプレートは内蔵一覧へ追加しません。独自の誌面が必要な利用者は、次のような定義を外部の`my-library/templates/unity-four-steps.json`に保存して`--library`で読み込めます。IDは小文字の英数字とハイフン、80文字以内です。

```json
{
  "id": "unity-four-steps",
  "name": "画面1枚と手順4個",
  "category": "操作",
  "description": "大きなスクリーンショットと四つの短い操作",
  "tags": ["Unity", "操作", "screenshot", "steps"],
  "pageSize": "A4",
  "thumbnail": "auto",
  "assets": [{"source": "assets/unity/editor.png", "path": "assets/unity/editor.png"}],
  "document": {
    "version": 5,
    "title": "操作ガイド",
    "pageSize": "A4",
    "pages": [{
      "id": "page",
      "frames": [
        {"id": "title", "type": "text", "x": 22, "y": 24, "width": 166, "height": 22,
         "text": "最初のシーンを保存する", "fontFamily": "@sans", "fontSize": 23, "bold": true},
        {"id": "screen", "type": "image", "x": 22, "y": 57, "width": 166, "height": 100,
         "source": "assets/unity/editor.png", "fit": "contain"},
        {"id": "steps", "type": "text", "x": 22, "y": 173, "width": 166, "height": 88,
         "text": "1  新しいシーンを開く\n2  対象のGameObjectを選ぶ\n3  Transformを確認する\n4  名前を付けてシーンを保存する",
         "fontFamily": "@sans", "fontSize": 11, "lineHeight": 1.8}
      ]
    }],
    "header": [], "footer": [], "masterStartPage": 1
  }
}
```

この定義を使う前に、実際の画面画像を指定の場所へ置いてください。画像を用意できないときは、意味を説明できるネイティブ図版にします。操作画面をAIで捏造したり、グレーの枠を完成素材として残したりしません。

位置・寸法・余白・枠線はmm、文字サイズはptです。A4は210×297mm、各枠の最小寸法は5mm。`@sans`、`@serif`、`@mono`は読み込み時に環境の書体へ解決します。読み込み時にページと枠のIDを作り直すので、他の誌面との衝突を避けられます。

既存の本から抜き出す場合は`document`の代わりに`documentSource`（ライブラリのルートからの相対パス）と`pageSelection`（0始まりの配列）を使えます。内蔵XRift本は`:/book/book.hon.json`を参照しています。`thumbnail: "auto"`は最初のページをhonで描画する指定です。

カテゴリはJSONから発見します。内蔵一覧は本一冊／基本／章・区切り／本文／操作／リファレンスです。用途名と日本語・英語の検索語をtagsに入れます。

## コードと補足ブロック

コードは`type: "code"`。`text`に元のコードを入れ、`filename`、`language`、`lineNumbers`、`wrap`を指定します。言語はplain / javascript / typescript / python / cpp / rust / json / shell / diff。等幅フォント、行番号の余白、ファイル名欄、長い行の折り返し、あふれ判定を画面・PDF・PNGで共用します。指定書体がない場合は、その環境の等幅書体へ代替します。コピーする内容には行番号・ファイル名を混ぜません。コード中の`{page}`などは本の変数へ置換しません。

色分けは軽量な字句ルールです。IDEの構文解析や、すべての言語の厳密なパーサーではありません。shellの`$ `と`> `の行をコマンドとして、diffの追加・削除・範囲行を別の色で表示します。

本文内ブロックは`id`、`name`、`category`、`description`、`tags`、`frames`を持つJSONです。framesの位置はブロック内の相対座標。挿入はUndo一回で戻せ、挿入後は各枠の本文・寸法を編集できます。11種類の補足は、薄い背景、小さなネイティブアイコン、12ptの見出し、10ptの本文で共通化しています。生成元は`scripts/editorial_style.py`で、本の原稿も同じ定義を使います。

「画像・素材」の「説明」カテゴリには、図版と要点、画像で変化を比較、画像付き3手順、画面の注目箇所のレイアウトがあります。画像と見出し・説明文をそれぞれ選択して差し替え、題材に合わせて編集します。OpenAI APIで挿絵を生成して配置・差し替えする手順は[README](../README.md#画像を生成して配置差し替える)を参照してください。

`borderRadius`は0〜50mmの角丸です。0は従来の四角形、実際の半径は枠の短辺の半分までに収まります。背景・画像・本文・枠線に適用され、画面・PDF・PNGで同じ描画を使います。リボンの「角丸」から変更でき、Undoにも対応します。細い罫線は`editorial-rule`ベクターを使います。素材の`stretch: true`は指定枠へ縦横別々に拡縮するため、他のアイコンには指定しません。

15ページのXRift入門書はNoto Sans JPを使い、本文10〜11pt、手順見出し12pt、節タイトル20ptを基本にしています。新規文章枠と`@sans`のブロックもNoto Sans JPを優先します。フォント未導入時の代替はMCPの`preview_page`の`fonts`で確認できます。誌面確認の手順は[MCP](mcp.md#誌面を見て編集する)を参照してください。

## 共通アイコンと画像

`resources/assets/technical-icons.json`は100×100の共通座標系のパスです。`type: "vector", "asset": "camera"`のように配置します。拡大・PDF出力でも輪郭が荒れません。M/L/C/Q/E/R/Zのパス、線幅、塗り、`currentColor`を定義できます。同じ線幅と画風を保って、このセットへ追加してください。

画像素材のカタログ項目は`kind: "image"`、`source`と`assets`の対応を持ちます。例は`xrift-gallery.json`。sourceは本内の`assets/...`参照、pathはライブラリのルートからの実ファイルです。内蔵画像はqrcパスも使えます。配置・新規本の作成時に、本の保存先へ内容ハッシュ付きでコピーします。共有する本はJSONとassetsフォルダーを一緒に渡します。

素材パネルは説明／基本図形／矢印／吹き出し／UI／デバイス／Web／プログラミング／3D／XR／技術ロゴ／教材記号／図解／ユーザー素材に分類します。ユーザー画像も読み込み時のカテゴリを保存します。日英検索は名前・説明・ID・tagsを対象にします。

### AI生成の図版を加える

1. 対象・用途・サイズ・既存の画風を決める。
2. 利用できるimage generation skillでイラストや背景を生成する。正確な座標図・接続図・統一アイコンはネイティブの枠・パスを優先する。
3. `resources/assets/<topic>/`へ適切なPNG等を置く。
4. 画像のカタログ項目に名前、カテゴリ、日英タグ、source/pathを追加する。
5. テンプレートへ参照を追加し、適切なら完成サンプル本にも使う。
6. 出典・生成日・意図・プロンプト・加工を素材のREADMEやprovenance.jsonに記録する。

XRift公式ロゴ・Studioアイコン・実画面19点は`resources/assets/xrift-studio-media.json`に登録しています。素材パネルで「XRift」「開始位置」「空」「公開」などを検索して挿入できます。公式ロゴは固定の白色と等比のネイティブベクターで、暗い背景に配置します。出典と条件は`resources/assets/xrift-studio/README.md`、詳細記録は同ディレクトリの`provenance.txt`です。

画面全体と拡大図、制作の前後、入力値と見える結果は承認デザインの本文や手順へ配置します。ブロック`ui-action-label`、`transform-values`、`screen-focus-frame`は既存の画像や本文へ重ねて配置できます。これらの共通素材・ブロックの生成元は`scripts/make-xrift-authoring.py`で、別デザインの誌面は生成しません。

ブランドロゴをAIで作りません。`brand-references.json`は公式または明記されたコミュニティ素材の出典へのリンクで、ロゴ画像を含みません。CSS・JavaScriptのリンクはコミュニティ素材、C++・WebGPUは公式情報の入口です。利用・再配布の条件を満たす素材だけをユーザー画像として追加します。WebGLやglTFの商標条件と、一般の技術アイコンは別に扱います。

## 再ビルドせず試す

学習目標と読む順番は`chapter-tech`、実画面と結果の確認は`steps`、動画と本文の対応は`video-guide`を使います。現行原稿は`resources/technical-book/book.json`と`resources/technical-book/pages/*.json`（同期処理は`scripts/make-tech-book.py`）、書き出しは`scripts/export-learning-book.py`です。以前の[完成例PDF](../examples/goal-guide.pdf)と[保存済みHON文書](../examples/goal-guide.hon.json)はそのまま開けます。旧ゴール誌面の生成・書き出しスクリプトは削除しました。

文字切れの判定では行の高さに加え、実際の文字輪郭が枠の上下左右から出ていないかを確認します。GUIの警告、文字サイズの調整、PDF・PNGの出力、MCPの`check_layout`とPythonからの確認は同じ処理を使います。自動判定は図版との意図しない重なりや、紙面全体の美しさを保証するものではないため、ネイティブ出力も見てください。

ライブラリと同じ構造のフォルダーを指定します。

```sh
hon --library ./my-library
hon --library ./my-library --template unity-four-steps
hon --library ./my-library --export-catalog ./my-catalog
```

`HON_LIBRARY_PATH`環境変数も使えます。外部フォルダーの同じIDは内蔵定義を上書きします。読み込みは起動時なので、定義変更後はアプリを再起動します。独自アイコンを使う本を別のPCへ渡す場合は、同じライブラリも渡すか、本体へ同梱してください。

## ビルド、カタログ、PR

1. 承認デザインのJSON・共通素材を更新し、`cmake --build build --config Release --parallel`。
2. ビルド後に`build/catalog`へ全テンプレートの名前・用途・カテゴリ・サムネイル・機械可読JSONを自動生成する。
3. リポジトリ内の公開カタログを更新する。Windowsは`build/Release/hon.exe --export-catalog docs/templates`、Linuxは`build-linux/hon --export-catalog docs/templates`、macOSは`build-macos/hon.app/Contents/MacOS/hon --export-catalog docs/templates`。出力先を変更した場合はそのビルドディレクトリを使う。
4. `hon --template <id> --export-book <新しい出力フォルダー> --page-images`で実際のPDF・PNGを見る。あふれや画像欠落はネイティブ出力が止める。
5. 内容を完成XRift本へ反映する場合は`resources/technical-book/book.json`と`resources/technical-book/pages/*.json`の原稿・配置を更新し、`scripts/make-tech-book.py`で同期して、生成したJSONをexamplesにも反映する。章番号・目次・ページ参照も合わせる。
6. カタログ、必要な出典、使い方を更新し、変更とビルド結果が分かるPRにする。

`scripts/make-authoring-library.py`は共通ブロック・素材と承認デザインの9誌面を生成します。別デザインの旧テンプレートは再作成しません。誌面を手編集した場合は、再生成の前に`scripts/learning_templates.py`の原稿へ反映してください。

## 見開きの構造

見開きは2つの独立したページを持つテンプレートです。文書の`firstPageSide`はright（省略時）またはleft。通常の本は表紙を右側で単独表示し、その後を左右で組にします。2ページ見開きの単独文書はleftから始めます。

既存の本へ2ページの見開きを挿入すると、必要な場合は手前に調整用の白紙を入れて左右を揃えます。挿入全体はUndo一回で戻せます。その後のページ移動・削除で組み合わせは変わるため、見開き表示と目次を確認してください。枠が中央をまたぐ編集、裁ち落とし・ノドの自動補正、右綴じへの反転は今後の拡張です。


## 教材の目次と動画案内を再利用する

`toc-tech`と`toc-editorial`は1ページ・2段組の目次、`chapter-tech`と`chapter-soft`は学習目標と読む順番の章扉、`steps`は実画面と結果確認を含む手順です。`video-guide`は公開動画と本文の対応、`video-reference`ブロックは短い動画案内です。文書はversion 5を維持しています。

原稿は`resources/technical-book/book.json`と`resources/technical-book/pages/*.json`、同期処理は`scripts/learning_book.py`、テンプレートは`scripts/learning_templates.py`、役割の対応は`resources/technical-book/template-map.json`にあります。別の本へ応用するときは章と安定したページID、教材の公開状態を用意してから再生成します。未収録動画に再生リンクや完了表示を作らないでください。ページを削除してナビゲーションが古くなった場合、書き出しは停止します。

クリックできるリンクとしおりを付けるときは`scripts/export-learning-book.py`を使います。HON単体のPDF出力にはこの後処理は含まれません。

用語解説とサービス紹介は、太い色帯を使わず、用途に合わせて角丸と細い境界線を使います。サービス紹介は白地（#ffffff）、角丸4mm、薄い境界線（#e0dce7）と見出し下の細い罫線でまとめます。定義と設定後の変化、ロゴと実画面の関係を余白で示します。`concept-explanation.json` と `service-explanation.json` はJSONを直接編集する共通パーツで、同期処理は上書きしません。

本の比較表・操作表は、白い本文行と淡いラベンダーの見出し行、角丸3mmの外枠、細い横罫線（#ded8e8）で統一します。縦の升目は使わず、文字は黒を中心にします。操作画像の番号マーカーは明るい紫（#7944c5）と角丸2mm、本文の紫も同じ色に揃えます。実画面のUIとXYZ軸の意味を持つ色は保持します。

用語解説のカードは白に近い背景（#fcfbff）と薄い境界線（#ddd4ee）に抑え、右側に形・色・模様・空・地形が見える画像を添えます。本に掲載する6つの用語すべてに視覚例を用意します。実画面の切り出しは `resources/assets/concept-media.json` に元画像・切り出し範囲・出典を記録し、球体の模式図は `concept-sphere` のネイティブベクターです。

入門書の見出し・本文・目次・用語解説は Noto Sans JP（ゴシック体）で統一します。操作説明は11pt・行間1.55を基準とし、見出し→画像→説明の順に近接配置します。長い説明は短い段落に分け、内容を伝えない「操作画面の例」のようなキャプションは使いません。コードの等幅書体は維持します。既存の9テンプレートと共通の説明ブロックにも同じ字体を反映します。

手順の図版は画像の縦横比に合わせた枠で配置します。横長の設定欄を画面全体と同じ高さの枠へ入れて中央寄せすると、見出しや本文との間に不自然な空白が生じます。各ページのJSONで見出しの実際の行数を確認し、見出しから画像は約3mm、画像から短いキャプションは2mm、説明本文までは3mmを基準に個別調整します。左右の説明は画像の寸法に応じて独立して配置し、固定した本文開始位置を強制しません。


操作の冒頭にはブロック`learning-goal`で作るものと結果を示し、下部に短い完了確認を置きます。現行のXRift入門書は15ページで、ストア素材の制作と歩行を体験し、公開の直前にアカウントを準備します。
