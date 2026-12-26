# NextBSD 日本語訳 用語集・表記ルール

訳は NeXTSTEP/OPENSTEP の日本語版の流儀に合わせます。基準は wainohito/nextspace-j の訳語辞書です（`ref/nextspace-j/Localization/Japanese/*.json`、約 1,400 語）。そこにある語はそのまま使い、ない語だけを NextBSD 用の辞書（`dict/*.json`）に足します。

## 表記ルール（nextspace-j と同じ）

- **長音**：語末の長音は付けません（インストーラ、ユーザ、コンピュータ、フォルダ、ファイルビューア、インスペクタ）。
- **カタカナ語**：ウインドウ、ごみ箱、最小化、カット/ペースト、マウント解除、隠す/表示、プリント。
- **英数字との間**：英数字の語の前後に半角空白を入れます（「Dock の階層」「Workspace インスペクタ」「%lu 項目」「NextBSD をインストール」）。
- **数値と単位**：あいだに空白を入れます（「%i 秒後」「8 GB」）。
- **句読点**：「、」「。」を使います。疑問符は半角の「?」です（「〜しますか?」）。
- **かっこ・コロン**：半角の ( ) と : を使います（「名前:」「(%@ など)」）。引用は「」です。
- **三点リーダ**：パネルを開くメニュー項目などには半角の「...」を使います。英語の原文が「…」でも同じです（「開く...」「ディスクを準備中...」）。
- **文体**：文は「です・ます」で書きます。ボタン・メニュー・見出しは体言止めか終止形です。
- **書式指定子**：語順を変えるときは位置指定を使います（`%1$@`、`%2$@`）。
- **単数・複数**：日本語では区別しません。英語で分けているキーには、両方に同じ形の訳を付けます。
- **固有名詞**：アプリ名・製品名（NextBSD、Workspace、Dock、ZFS）はそのままです。

## 主な用語（nextspace-j から）

| 英語 | 日本語 |
|---|---|
| Info / Info Panel... | 情報 / 情報パネル... |
| Preferences... | 環境設定... |
| Hide / Hide Others / Show All | 隠す / ほかを隠す / すべてを表示 |
| Show (libs-gui、Hide の対) | 見せる (「表示」メニューと同じ語にしない) |
| Quit | 終了 |
| Services | サービス |
| Windows | ウインドウ |
| Miniaturize Window | ウインドウを最小化 |
| Arrange in Front | 前面に整列 |
| File Viewer | ファイルビューア |
| Inspector | インスペクタ |
| Recycler / Trash | ごみ箱 |
| Document | 書類 |
| Save As... | 別名で保存... |
| Print... | プリント... |
| Cut / Copy / Paste | カット / コピー / ペースト |
| Select All | すべてを選択 |
| Undo / Redo | 取り消す / やり直す |
| Log Out | ログアウト |
| Power Off / Shut Down | 電源オフ |
| Restart | 再起動 |
| Unmount / Eject | マウント解除 / 取り出す |
| New Folder | 新規フォルダ |
| Next / Back | 次へ / 戻る |
| Continue | 続ける |
| Unlock / Lock | ロック解除 / ロック |
| Password: | パスワード: |
| Name: | 名前: |

## NextBSD で足した語

`dict/NextBSD.json` に書きます。nextspace-j にない語で、NextBSD のアプリに共通するもの（administrator → 管理者、partition → パーティション、erase → 消去 など）です。

## 見直しが必要な訳

画面で確かめて、文が収まらないものやボタン幅が足りないものをここに書きます。

- Installer：見出しの説明文は欄の高さが 1 行半ほどしかなく、日本語の 2 行目が切れていた。欄を 2 行分に広げた（ISController.m、英語の見た目は変わらない）。
- Terminal 環境設定：「固定ピッチフォント (6 〜 72 pt)」が欄に収まらないため「固定ピッチフォント」に。メモ欄も短くした。
- TextEdit 環境設定：バックアップの選択肢を「バックアップを削除 / 残す」、フォント欄の見出しを「リッチ: / 標準:」に短縮。
- Software：「Update All」は「すべて更新」。ツールバーのボタンは訳語の幅に合わせて広がる（コード側で対応）。
- Browser：再読み込みボタンは訳語の幅に合わせて広がる（コード側で対応）。

## アプリ別の辞書

- `dict/MoreApps.json`：Terminal、Browser、Help、Preview、Scanner、Update、Video、XLibre、Software。
- `dict/TextEdit.json`：TextEdit の gorm 由来の語と短縮した訳。
- Software のカテゴリ名はカタログでは英語のまま（キー）で、表示するときだけ訳す（ゲーム、仕事効率化、グラフィックス、インターネット、ミュージック & ビデオ、教育、科学、ユーティリティ、開発ツール、システム）。

## 訳してはいけないもの（コード側の注意）

- アプリ名を引数に取るもの：`launchApplication:`、`fullPathForApplication:`、`openFile:withApplication:`。
- ウインドウの位置の保存名：`setFrameUsingName:`、`setFrameAutosaveName:`。
- 画面の行き先や表の列の識別子、並べ替えキー、辞書のキー。表の列見出しだけを NBMark で印を付け、列を作るときに訳す。
- 複数形を `%@` で "s" を足して作っている文は、単数と複数の 2 つの文に分けてから訳す。
- 単語をつなげて作る認証の理由（`@"install " + 名前`）は書式 (`@"install %@"`) にしてから訳す。

## 表示まわりの注意

- 空白で区切って折り返す自前のコード（Scanner の SCWrap、Update の UPTextHeight）は、日本語では 1 行に収まらない。CJK の文字の間でも折り返すようにし、「、。」」などは行頭に来ないようにした。
- NSTextStorage を `initWithAttributedString:` で作るとフォントの置き換えが行われず、Inter にない日本語が「?」になる（Help）。空で作ってから `setAttributedString:` で入れる。
- GNUstep では日本語を含む `@"..."` 定数に `rangeOfString:` を使うと例外になることがあった。文字の判定は unichar で行う。
- gorm を使うアプリ（TextEdit）は gormtool がないため、英語の gorm を Japanese.lproj にも置き、読み込んだ後に TELocalize で Localizable.strings を使って訳す。

## 作り直し

`tools/extract-all.sh [リポジトリ...]` で、全アプリの English.lproj と Japanese.lproj の Localizable.strings をソースと辞書から作り直せる。

## GNUstep 本体 (libs-gui)

- `dict/libs-gui.json`：nextspace-j にない語と、nextspace-j が英語のまま残していたエラー文。出来上がった表は `libs-gui/Japanese.lproj/Localizable.strings`。上流と同じく ASCII で、日本語は \U エスケープで書く。
- 既存の訳は nextspace-j の表記に合わせて直した：「印刷」は「プリント」、「ドキュメント」は「書類」、引用符 '…' は「」、英数字の前後に半角空白を入れる（JPEG 圧縮）。
- gorm のパネル（プリント、ページレイアウト、検索、スペル、ツールバーのカスタマイズ、リンクインスペクタ）は、NextBSD でビルドした Gorm の gormtool で訳した。手順は 3 つ。
  - `--export-strings-file` で英語を書き出す。
  - 訳を作る。パネル専用の訳は dict/libs-gui.json の "_gorm" に書く。
  - `--import-strings-file ... --write` で Japanese.lproj の gorm を作る（libs-gui/Japanese.lproj）。
- "Item 1" "Text" "Button" "English" などは実行時に置き換わる仮の文字なので訳さない。
- 欄の幅に合わせて短くした訳：「大小を無視」（Ignore Case）、「最終更新:」（Last Update:）。

## ヘルプブック (2026-12-12)

- 訳は `Book.help/Japanese.lproj/` に、英語と同じファイル名で置く。Help.app (HPBook の HPLocalizedFile) とテーマのヘルプ検索 (NBHelpFile) は、NSLanguages の順にこのフォルダを探し、なければ英語を読む。画像は英語版を使う。
- id、`src`、`<ref>`、`<kbd>`、`<code>` は英語版と完全に同じにする。`keywords` は英語を残したまま日本語を足す (英語でも検索できるように)。確認スクリプトは、このファイルの履歴にある照合 (id/ref/src/kbd/code の一致) を使う。
- 本のタイトルは「<アプリの日本語名> ヘルプ」。Help のサイドバーは、このタイトルから「 ヘルプ」を除いたものを本の名前にする。
- 画面の文言は各アプリの Japanese.lproj の訳と完全に合わせる (`tools/term.py` で辞書を引ける)。メニューの区切りは英語版の › や → をそのまま使う。
- 決まった訳: Columns → 列、picture (Preview) → イメージ、Grey → グレイ、B&W → 白黒、helper → ヘルパ、(you) → (あなた)。
- エラーメッセージがプログラム側で英語のまま (C の文字列) のものは、ヘルプでも英語のまま引用する (例: Network の "WLAN isn't available: wland isn't running")。
- インストール: NextBSD で `sh tools/help-install.sh` (各 Book.help に Japanese.lproj をコピー)。
- 未対応: Server.help (apps-server は未翻訳)、ヘルプの中のスクリーンショット (英語の画面のまま)。行頭禁則は libs-gui の `kinsoku` ブランチで対応した。
