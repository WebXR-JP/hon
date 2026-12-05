# 第三者ソフトウェア

honはQt 6 Core / Gui / Qml / Quick / QuickControls2を動的リンクで使用します。Qtのライセンスは使用するモジュール・版・契約によって異なります。オープンソース版を配布する場合は、QtのLGPL/GPLの条件と第三者ライブラリの条件を確認してください。QtはThe Qt Company Ltd.と各著作権者によるソフトウェアです。

- Qtライセンス情報: https://doc.qt.io/qt-6/licensing.html
- Qt 6.8.3ソース: https://download.qt.io/archive/qt/6.8/6.8.3/single/

CIのWindows・Linux成果物にはQtのライセンステキストを`licenses`へコピーします。macOSの成果物では`hon.app/Contents/Resources/doc/hon/licenses`へコピーします。動的ライブラリの差し替えを妨げる仕組みは設けません。公開配布を行う際には、対応するQtのソース提供方法を含めて配布条件を整えてください。この初期版のCI成果物は開発用です。

Noto Sans JP、Noto Serif JP、Dela Gothic One、YomogiをSIL Open Font License 1.1で同梱しています。著作権表示と各OFL原文は`licenses/fonts/`、固定された入手元と用途は[fonts.md](fonts.md)を参照してください。フォントの再配布は各OFLの条件に従ってください。
