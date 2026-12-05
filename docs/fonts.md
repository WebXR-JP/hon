# 同梱の日本語フォント

honは次の4系統をアプリ内に持ち、OSへのインストールなしで「書式」のフォント一覧の先頭から選べます。本文は読みやすく、表紙や短いメモは用途に合わせて変えられます。

- **Noto Sans JP**：本文・操作説明・見出し。100〜900の可変ウェイトで、通常と太字を同じファミリーで描画
- **Noto Serif JP**：明朝体。読みものや縦書き、落ち着いた見出し。200〜900の可変ウェイト
- **Dela Gothic One**：太く横に広いディスプレイ書体。表紙・章タイトル・短い強調に使い、長い本文には使わない
- **Yomogi**：手書き書体。短いメモやキャラクターのひとこと向け。小さな本文では標準ゴシックを使う

4書体ともSIL Open Font License 1.1です。商用・非商用の文書制作とPDFへの埋め込みに利用できます。フォントファイル自体の再配布には各ライセンスの条件が適用されます。原文と著作権表示は`licenses/fonts/`に保存しています。既存文書のフォント指定は書き換えません。

## 出典と再現性

Google Fonts公式リポジトリのコミット`9710da1eacb3be272583c3224dcb70f9da6eadbb`から取得します。

- [Noto Sans JP](https://github.com/google/fonts/tree/9710da1eacb3be272583c3224dcb70f9da6eadbb/ofl/notosansjp)
- [Noto Serif JP](https://github.com/google/fonts/tree/9710da1eacb3be272583c3224dcb70f9da6eadbb/ofl/notoserifjp)
- [Dela Gothic One](https://github.com/google/fonts/tree/9710da1eacb3be272583c3224dcb70f9da6eadbb/ofl/delagothicone)
- [Yomogi](https://github.com/google/fonts/tree/9710da1eacb3be272583c3224dcb70f9da6eadbb/ofl/yomogi)

CMakeが初回のみ約30MBを取得し、`cmake/BundledFonts.cmake`のSHA-256で検証して実行ファイルへ埋め込みます。アプリの実行時にダウンロードやフォント更新は行いません。フォントを変更するときはコミット、ハッシュ、ライセンスを一緒に更新し、カタログと本文のPDFを再確認してください。

オフラインでビルドするときは、一度取得した`build/fonts/`を保管し、`-DHON_FONT_CACHE_DIR=/path/to/fonts`を指定します。必要な名前は`NotoSansJP.ttf`、`NotoSerifJP.ttf`、`DelaGothicOne-Regular.ttf`、`Yomogi-Regular.ttf`です。キャッシュも毎回ハッシュ検証されます。

同梱書体を使う新規文書はOS間で書体が揃います。ただしQtの版や描画エンジンにも依存するため、最終PDFの確認は引き続き必要です。外部フォントを選んだ既存文書は、その書体がない環境では代替が発生します。
