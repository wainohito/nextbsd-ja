# NextBSD-ja: Japanese for the NextBSD Desktop

[日本語](#日本語) · [English](#english)

## 日本語

[NextBSD](https://github.com/nextbsd) のデスクトップを日本語にするためのものです。アプリ、設定アプリ、Dock、ログインウインドウ、テーマ、ヘルプブック、GNUstep のパネルを日本語に訳し、日本語の行頭禁則を加えます。日本語入力は [nextbsd-japanese-input](https://github.com/wainohito/nextbsd-japanese-input) です。

これは NextBSD の公式のものではありません。訳とプログラムの変更は、NextBSD に提案しています（[nextbsd/nextbsd#903](https://github.com/nextbsd/nextbsd/issues/903)）。

![ファイルビューア](docs/27.1/workspace.png)

![TextEdit：日本語のファイル名と行頭禁則](docs/27.1/textedit.png)

### パッケージ

[Releases](https://github.com/wainohito/nextbsd-ja/releases) に、NextBSD のビルドごとに 2つの pkg があります。Public Beta の NextBSD 27.0.0（ビルド 290）用は 27.0.0.290、開発版の 27.1.0（ビルド 4）用は 27.1.0.4 です。お使いの NextBSD と同じビルド用のものを入れてください。前の 27.0.0（ビルド 242）用は配布を終了しました。NextBSD を新しくしてからお使いください。

- `NextBSD-ja-….pkg`：日本語表示（翻訳、ヘルプ、フォント、設定）
- `NextBSD-ja-input-….pkg`：日本語入力（標準は Mozc、選べば azooKey + Zenzai）。NextBSD-ja が必要です

ほかに、一部の MacBook の内蔵 Wi-Fi を使えるようにする試験版のドライバ `NextBSD-wifi-macbook-….pkg` があります（日本語化とは別で、27.0.0 用）。対応機種と注意は [wifi/README.md](wifi/README.md) にあります。

#### MacBook 12インチ専用の ISO（試験版）

12インチ MacBook（2015〜2017年）用に、日本語化とドライバ（Wi-Fi、キーボード、トラックパッド、Bluetooth、音、内蔵 SSD、フタを閉じるスリープ）を全部入れた ISO があります。USB メモリから起動して、そのまま日本語でインストールできます。使い方と注意は [macbook12/README.md](macbook12/README.md) にあります。

### 入れ方

ISO から NextBSD をインストールしたあと、pkg をコピーして、ターミナルで次を実行します。

    sudo pkg add NextBSD-ja-27.0.0.290.20261226_1.pkg

日本語入力も使うときは、2つの pkg を同じフォルダに置いて次を実行します（NextBSD-ja も一緒に入ります）。

    sudo pkg add NextBSD-ja-input-27.0.0.290.20261226_1.pkg

そのあと、ログインし直すか再起動すると日本語になります（システムの言語も日本語に設定されます）。

前の版から入れ替えるときは、先に `sudo pkg delete NextBSD-ja-input NextBSD-ja` で削除してから、新しい pkg を入れてください（学習と単語登録は残ります）。NextBSD-ja の版が同じときは、`sudo pkg delete NextBSD-ja-input` で日本語入力だけを入れ替えられます。

### 中身

- アプリ、設定アプリ、Dock、ログインウインドウ、テーマの日本語化版プログラムと翻訳
- すべてのヘルプブックの日本語版
- GNUstep のパネル（プリント、ページレイアウト、検索、スペルなど）の日本語版
- 日本語の行頭禁則を入れた libgnustep-gui
- フォント：Noto Sans JP（全ウエイト）と Noto Sans Mono CJK JP（SIL Open Font License）。/Local/Library/Fonts/NotoSansJP に入るので、全ユーザで使えます
- fontconfig の設定 /etc/fonts/conf.d/61-nextbsd-ja.conf：Inter（システムフォント）にない仮名・漢字は Noto Sans JP、JetBrains Mono（等幅）にない仮名・漢字は Noto Sans Mono CJK JP で表示します
- /etc/login.conf の default クラス：lang=ja_JP.UTF-8、charset=UTF-8、GNUSTEP_STRING_ENCODING=NSUTF8StringEncoding（これがないと日本語のファイル名が扱えません）

### しくみ

- pkg は `/usr/local/share/nextbsd-ja` にだけファイルを置くので、NextBSD のほかのパッケージとは衝突しません。
- インストール後に `nbja apply` が動き、置き換えるファイルを `/usr/local/share/nextbsd-ja/backup` にバックアップしてから、日本語化版を所定の場所に置きます。
- `sudo pkg delete NextBSD-ja` で削除すると、`nbja restore` が動き、元のファイルと /etc/login.conf に戻します。入れたあと /etc/login.conf をほかで書き換えていた場合は、それを残し、元の内容を /etc/login.conf.before-nbja に置きます。
- プログラム（実行ファイルと libgnustep-gui）を置き換えるのは、pkg を作ったのと同じ NextBSD のビルドのときだけです。ほかのビルドでは翻訳ファイルだけを入れます（アプリのプログラムが翻訳に対応していないと、英語のままの部分が残ります）。
- `sudo nbja status` で状態を確認できます。

### 注意

- NextBSD をアップデートすると、アプリのプログラムが英語版に戻ります。そのときは、新しいビルド用の pkg を作り直して入れ直してください。
- ユーザが自分で入れたアプリ（~/Applications の Browser など）の日本語化は入っていません。27.0.0（ビルド 290）と 27.1 には Browser が含まれていないので、これらの NextBSD-ja-input には Web ページでの日本語入力（WebKit）も入っていません。

### ソース

各アプリの変更は、NextBSD のリポジトリの fork にあります（[sources.tsv](sources.tsv)）。このリポジトリには、訳語の辞書、用語集、道具、pkg の作り方があります。訳の方針は [glossary.md](glossary.md) にあります。

| リポジトリ | ブランチ |
|---|---|
| apps-loginwindow, apps-workspace, nextbsd-theme, apps-dock, apps-settings, apps-terminal, apps-help, apps-preview, apps-scanner, apps-update, apps-video, apps-xlibre, apps-textedit, apps-software, apps-installer | `localization-27.1`（27.0.0 ビルド 290、27.1.0）、`localization`（27.0.0 ビルド 242） |
| apps-browser | `localization`（27.0.0 ビルド 242 のみ） |
| libs-gui（行頭禁則） | `kinsoku-27.1`（27.0.0 ビルド 290、27.1.0）、`kinsoku`（27.0.0 ビルド 242） |

作り方は [English](#english) の節にあります。

## English

Japanese for the [NextBSD](https://github.com/nextbsd) desktop: its apps,
settings apps, Dock, login window, theme, help books and GNUstep's panels,
and kinsoku (East Asian line breaking) in libgnustep-gui. Japanese input
is [nextbsd-japanese-input](https://github.com/wainohito/nextbsd-japanese-input).

This is not an official NextBSD project. The translations and code
changes are proposed to NextBSD in
[nextbsd/nextbsd#903](https://github.com/nextbsd/nextbsd/issues/903).

### Packages

The [Releases](https://github.com/wainohito/nextbsd-ja/releases) have two
packages for each NextBSD build: 27.0.0.290 for the Public Beta, NextBSD
27.0.0 build 290, and 27.1.0.4 for 27.1.0 build 4 (in development). Those
for 27.0.0 build 242 are no longer offered: update NextBSD. NextBSD-ja has the
translations, help books, fonts and settings; NextBSD-ja-input, Japanese
input (it needs NextBSD-ja). `sudo pkg add` either, then log in again.
27.0.0 build 290 and 27.1 have no Browser of their own, so their
NextBSD-ja-input has no WebKit part (Japanese in web pages).

NextBSD's pkg installs only /usr/local and /var for packages that are not
NextBSD's own, so NextBSD-ja keeps its files in /usr/local/share/nextbsd-ja.
Its post-install script, `nbja apply`, backs up each file it replaces and
puts the Japanese one in place; pre-deinstall, `nbja restore`, puts the
backups and /etc/login.conf back. Executables and libgnustep-gui are put
in place only on the build they were made for; on other builds only the
translations are.

### What is here

| Path | What |
|---|---|
| sources.tsv | the NextBSD repos with Japanese changes: their base commit and the branch in github.com/wainohito/\<repo\> |
| glossary.md | translation rules and pitfalls (in Japanese) |
| dict/ | NextBSD's own translations (JSON, English to Japanese), over nextspace-j's |
| libs-gui/Japanese.lproj | GNUstep's panels and strings in Japanese |
| tools/ | extracting, wrapping and translating strings; help books; screenshots |
| skip/ | literals find-ui-strings.py should leave alone |
| wifi/ | an experimental Wi-Fi driver package for some MacBooks (BCM4350, BCM43602), separate from the Japanese packages |
| macbook12/ | an experimental live and install ISO for the 12-inch MacBook in Japanese: its drivers (sound, keyboard, SSD, Bluetooth), lid sleep, and make-iso.sh |
| pkg/ | building the NextBSD-ja package (make-pkg.sh, nbja, fontconfig) |

### Translating

NextBSD's apps hard-coded their English. Each repo's `localization`
branch wraps the text a person reads in NSLocalizedString (or the repo's
own macro), with English.lproj/Localizable.strings generated from the
sources and Japanese.lproj/Localizable.strings translated from the
dictionaries.

```sh
tools/get-sources.sh          # src/<repo>, apps-installer/, ref/nextspace-j
tools/extract-all.sh          # regenerate every table: English, then Japanese
tools/extract-all.sh apps-dock
```

A translation is looked up in nextspace-j's dictionaries
(ref/nextspace-j/Localization/Japanese, NeXTSTEP's Japanese terms) first,
then dict/NextBSD.json, then the app's own dict/APP.json, which wins.
`tools/missing.py ENGLISH.strings DICT...` lists what no dictionary has;
`tools/term.py WORD...` shows the term the screens use (for help books).
For a new app: `tools/find-ui-strings.py` lists the literals that look
like text, and `tools/wrap-strings.py` wraps the ones kept.

Code that builds "\<lang\>.lproj" by hand must map NSLanguages codes (ja,
en) to names with GSLanguagesFromLocale(): real sessions have codes.

### Building the package

On NextBSD, as the desktop user (sources.tsv names the branches for
27.0.0 build 290 and 27.1.0, whose sources are the same; for 27.0.0 build
242, use `localization` and `kinsoku`). Build on the NextBSD build the
package is for:

```sh
tools/get-sources.sh
. tools/env.sh
# XLibre's xcb headers are in /usr/X11.
for d in src/apps-* src/nextbsd-theme apps-installer; do
  [ $d = src/apps-browser ] && continue   # 27.0.0 (242) only
  PKG_CONFIG_PATH=/usr/X11/lib/pkgconfig gmake -C $d ADDITIONAL_CPPFLAGS=-I/usr/X11/include
done
tools/ime-terminal.sh ../nextbsd-japanese-input   # Terminal with Japanese input
tools/l10n-install.sh -n                          # what it would replace
tools/l10n-install.sh                             # saves each bundle in ~/l10n-backup first
tools/help-install.sh
```

Then build libs-gui's `kinsoku-27.1` branch (configure with
`--build=x86_64-unknown-freebsd15.2`, or 15.1 on 27.0.0, and ICU found as NextBSD's
lib_FoundationICU, with its headers in /usr/include/_foundation_unicode)
and install it with
libs-gui/Japanese.lproj in
/System/Library/Libraries/gnustep-gui/Versions/0.32/Resources, put Noto
Sans JP in ~/Library/Fonts/NotoSansJP, and:

```sh
pkg/make-pkg.sh OUTDIR
```

It takes the installed files, so the package matches what was tested.
NextBSD-ja-input is built in nextbsd-japanese-input (pkg/make-input-pkg.sh).

When only translations changed, `pkg/repack-pkg.sh` makes the new package
from an earlier one, with the same programs.

`tools/snap.sh APP.app OUTDIR` draws an app's windows to PNG files in
Japanese (screen grabs are refused); `tools/snap-nolang.sh` does the same
with the session's own NSLanguages, which holds codes (ja, en), as a real
login does.

## License

The tools, dictionaries and package scripts: MIT (LICENSE). macbook12/ has files
under BSD-2-Clause and GPL-2.0-or-later: see its README and each file's head. The changes
in each repo, and libs-gui/Japanese.lproj, are under the license of the
project they change. nextspace-j's dictionaries: GPL-3.0. The fonts in the
package: SIL Open Font License.
