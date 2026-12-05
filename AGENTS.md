# honの編集・拡張

honはQt/C++/QMLの技術書・チュートリアル向け組版エディターです。内蔵テンプレートはXRift入門書のデザインに揃えた9種類です。`docs/templates/catalog.json`を読み、別デザインの内蔵テンプレートを再導入せず、既存の誌面と共通パーツを改善してください。

- 内蔵誌面は`resources/templates/<id>.json`の9 IDを維持し、本文内ブロックは`resources/blocks/<id>.json`で管理します。通常はC++やMain.qmlを書き換えません。コード枠、図形、補足ブロック、保存済みの文書を維持します。
- 共通素材は`resources/assets/`へ分類し、日英のtagsと出典を記録します。既存のネイティブアイコンと実画面素材を優先します。
- イラスト・表紙は利用できるimage generation skillを使えます。正確な図や統一アイコンはネイティブベクターで作ります。ブランドロゴは生成せず、出典と再配布条件を確認します。
- 本文まで書いた用途の異なる例を用意し、灰色の仮画像を完成扱いにしません。コードには等幅書体、言語、ファイル名、折り返しを設定します。
- `examples/first-xrift.hon.json`は日本語の完成入門書（配置からアップロードまで）です。本文は`resources/technical-book/manuscript.json`に書き、`scripts/make-studio-pages.py`が撮影結果と合わせてページにし、`scripts/make-tech-book.py`が本にまとめます。章・教材・公開動画の対応は`resources/technical-book/lesson-manifest-source.json`で管理し、未公開教材へ公開リンクを作りません。
- ビルド後のカタログは`build/catalog`へ自動生成されます。変更したJSONと同じビルドで`hon --export-catalog docs/templates`を実行し、公開カタログを更新します。
- 書き出しと誌面確認にはhonのネイティブPDF/PNG出力を使います。ユーザーが不要と言ったテストは追加・実行しません。
- 保存の外部変更検出、相対画像参照、Undo、既存文書、MCPのrevision検証、QMLホットリロードを維持します。
- 画面の文言はC++やQMLに直接書かず、`resources/i18n/ja.json`へキーを追加して`Hon::msg("key")`・`i18n.t("key")`で参照します。規則は`resources/i18n/README.md`、点検は`hon --check-i18n`です。
- 入門書の更新・日本語の校正・リリースの手順は`.claude/skills/`にあります。公開前の確認は`release`スキルにあります。
