# 公開前の確認

リポジトリへコミット・公開する前に、次を確認します。

## 秘密情報と個人情報

- APIキー、トークン、パスワード、`.env`を含めない。honはOpenAI APIキーとMCPのトークンを文書やリポジトリへ保存しません。
- 実画面の画像に、OSのユーザー名を含むパス（`C:\Users\…`、`/Users/…`）、実アカウントの表示名・アイコン、他の人のワールドや訪問履歴、限定公開の情報が写っていないこと。
- 入力例は`example@example.com`、`xrift_sk_...`のような見本の値にする。
- 画像を追加・撮り直したら、`resources/`、`examples/`、`docs/`の画像を一覧で見直す。

## 権利と出典

- 追加した素材の出典・ライセンス・加工内容を、provenanceのJSONまたは`SOURCES.txt`へ記録する。
- XRift・XRift Studioのロゴと画面はMITの対象外。`resources/assets/xrift-studio/README.md`の条件に従う。
- ブランドロゴを画像生成で作らない。再配布条件が未確認の画像を同梱しない。
- フォントは`licenses/fonts/`、Qtは`docs/third-party.md`を確認する。

## 内容

- `hon --check-layout examples/first-xrift.hon.json`で、あふれと画像の欠落がないこと。
- `hon --check-i18n`で、文言の欠落がないこと。
- 本文の画面の項目名が、対象のXRift Studioのバージョンと一致していること（`.claude/skills/update-xrift-tutorial`）。
- 未公開の教材・動画へのリンクがないこと（`resources/technical-book/lesson-manifest-source.json`）。
- README・AGENTS・docsのページ数、テンプレート数、配布方法が現状と合っていること。
