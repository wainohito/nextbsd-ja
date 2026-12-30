# MacBook 12インチ専用の NextBSD 日本語版 ISO（試験版）

NextBSD 27.0.0 Public Beta（ビルド 290、amd64）の公式のライブ ISO に、日本語化と、12インチ MacBook 用のドライバを加えたものです。USB メモリから起動して試すことができ、そのまま日本語の画面でインストールできます。NextBSD の公式のものではありません。

> **インストールすると、選んだディスクの中身（macOS を含む）はすべて消えます。** インストーラは**内蔵 SSD を最初から選んだ状態**で開きます。試すだけのときは、インストーラを進めないでください。残したいデータは先にバックアップしてください。

## 対象の機種と、確かめたこと

| | 2015年 | 2016年 | 2017年 |
|---|---|---|---|
| 機種 ID | MacBook8,1 | MacBook9,1 | MacBook10,1 |
| 実機での確認 | した | **していない** | した |
| 内蔵 SSD | 読み書きできる | 未確認 | 使える（SSD から起動） |
| キーボード、トラックパッド、明るさ・音量キー | 使える | 未確認 | 使える |
| Wi-Fi | 使える | 未確認 | 使える |
| Bluetooth | 使える | 未確認 | 使える |
| スピーカー | 使える（下の注意を参照） | 未確認 | 使える |
| ヘッドホン、差し込みでの切り替え | 使える | 未確認 | 未確認 |
| 内蔵マイク | 使える | 未確認 | 未確認 |
| フタを閉じてスリープ | 使える | 未確認 | 使える |

- 表は、同じドライバを NextBSD に入れた実機での結果です。**この ISO そのもの**での起動と、日本語での内蔵 SSD へのインストールは、2017年モデルの実機と仮想マシン（QEMU）で確かめました。
- カーネルのドライバを含む試験版です。起動しなくなることや、データが壊れることもありえます。

## 使い方

1. [Releases](https://github.com/wainohito/nextbsd-ja/releases) から ISO をダウンロードし、sha256 を確かめて、4GB 以上の USB メモリに書き込みます。USB メモリの中身は消えます。
   - Mac：`sudo dd if=ISOファイル of=/dev/rdiskN bs=4m`（`diskutil list` で USB メモリの番号を確かめ、`diskutil unmountDisk diskN` をしてから）
   - Linux：`sudo dd if=ISOファイル of=/dev/sdX bs=4M conv=fsync`
   - Windows：Rufus などの「DD イメージ」モード
2. MacBook に USB メモリをつなぎ、**電源を切った状態から** Option キーを押しながら電源を入れて、「EFI Boot」を選びます。
3. 日本語のデスクトップと「NextBSD へようこそ」が開きます。
4. インストールするときは、開いた画面から進みます。**消すディスクをよく確かめてください。**

## 画面の文字の大きさ（HiDPI）

文字が小さいときは、Terminal で次を実行すると、くっきりした2倍表示（HiDPI）にできます。

```
/usr/libexec/WindowServer/wsctl display looks-like 1152x720
```

| 指定 | 見え方 |
|---|---|
| `1152x720` | 大きめ（画面のちょうど2倍で、一番くっきり） |
| `1280x800` | 中くらい |
| `1440x900` | 細かめ |
| `default` | 元に戻す |

**そのあと、ログアウトしてログインし直すか、再起動してください。** 解像度はすぐ変わりますが、文字はそれまでぼやけたままです。

- ライブで使っているときは、ログアウトしてください（名前は admin、パスワードは空のまま）。再起動すると設定が消えます。
- インストールした後は、設定が記憶されます。

12インチ MacBook の画面（2304×1440）では、NextBSD は自動で2倍表示にしません。

## 注意

- **2015年モデルの音は、電源を切って入れ直した後に鳴ります。** 再起動だけでは鳴らないことがあります。スピーカーのアンプは、電源を入れたときに Mac 自身が一度だけ準備するためです。`nbmacbook status` に「codec fault」と出たら、システム終了してから電源を入れてください。
- **スリープは軽いスリープです。** 画面とキーボードを止め、アプリを止めますが、メモリ以外の電源も入ったままです。閉じている間も電池は macOS より速く減ります（一晩でどれだけ減るかは、まだ測っていません）。放っておいて自動でスリープする機能はありません。フタを閉じても何もしないようにするには `sudo nbsleep lid off` です。
- NextBSD を USB メモリに**インストール**して使うと、ログアウトのときにその USB メモリが取り外されて操作できなくなります。先に `sudo nbkeepstick` を1回実行して、`sudo shutdown -r now` で再起動してください。この ISO のライブ起動では、仮想マシンで試したかぎり起きません。
- NextBSD をアップデートすると、置き換えたファイルが元に戻ったり、ドライバが動かなくなったりすることがあります。
- ライブで使っている間の変更は、電源を切ると消えます。

## 中身

公式の ISO（NextBSD-Desktop-amd64-27.0.0-290.iso）に、次のパッケージを加えています。どれも `sudo pkg delete 名前` で消せます。

| パッケージ | 内容 |
|---|---|
| NextBSD-ja、NextBSD-ja-input | 日本語表示と日本語入力（標準は Mozc。「日本語入力」の設定か Dock で azooKey + Zenzai も選べます） |
| NextBSD-wifi-macbook | Wi-Fi（[wifi/](../wifi/README.md)） |
| NextBSD-macbook81 | キーボード、トラックパッド、特殊キー、Bluetooth、2015年モデルの内蔵 SSD と音（[drivers/](drivers)） |
| NextBSD-sleep-macbook | フタを閉じるスリープ（[sleep/](sleep)） |

ほかの変更は、時間帯を日本にしたことと、2015年モデルの内蔵 SSD が見えるようにしたこと（`nbmacbook ssd on`）だけです。状態は `nbmacbook status`、`nbwifi status`、`nbsleep status` で見られます。

## 作り方

NextBSD 27.0（amd64）の上で作ります。

1. `drivers/make-pkg.sh`、`sleep/make-pkg.sh`、`../wifi/make-wifi-pkg.sh` で pkg を作ります。必要なものは、それぞれの先頭に書いてあります。
2. `iso/make-iso.sh 公式のISO pkgのフォルダ FreeBSDのsrc 出力.iso` を root で実行します。

## ライセンスと出典

- FreeBSD のドライバを変更したもの（atopcase、spi、nvme、hdac）：BSD-2-Clause。作者は各ファイルの先頭にあります。
- **2015年モデルの音のドライバ（`drivers/hda/cs4208.c` とテスト）：GPL-2.0-or-later。** 設定値と手順は [thomas-shirley/macbook8.1-speaker-driver](https://github.com/thomas-shirley/macbook8.1-speaker-driver) によります。できたモジュール applehda.ko も GPL-2.0-or-later です。
- スリープ用に置き換える configd、wland、bluetoothd：[nextbsd-userland](https://github.com/nextbsd/nextbsd-userland) に [mach-rcv-interrupted.diff](sleep/mach-rcv-interrupted.diff)（[#802](https://github.com/nextbsd/nextbsd-userland/pull/802) として取り込み済み）を当てたもの。ライセンスは元と同じです。
- Wi-Fi のファームウェア：Broadcom のもの（LICENCE.broadcom_bcm43xx）。
- そのほか：MIT（[LICENSE](../LICENSE)）。

## English

An unofficial, **experimental** live and install ISO of NextBSD 27.0.0 Public
Beta (build 290, amd64) for the 12-inch MacBook, in Japanese: NextBSD's own ISO
plus the packages above. The drivers were tried on a MacBook8,1 (2015) and a
MacBook10,1 (2017), not on a MacBook9,1; the ISO file itself was started and
installed from on a MacBook10,1 and in QEMU. **Installing erases the disk, and the Installer opens
with the internal SSD already selected.**

- Hold Option while switching the Mac on and choose "EFI Boot".
- MacBook8,1: sound needs the Mac to be switched off and on; after a restart it
  can stay silent. The internal SSD is attached with a changed nvme(4) that sends one
  command at a time.
- Closing the lid is a light sleep without S3; the battery drains faster than
  in macOS's. No sleep when idle. `sudo nbsleep lid off` turns it off.
- The 2304x1440 screen starts at 1x. `/usr/libexec/WindowServer/wsctl display
  looks-like 1152x720` (or `1280x800`, `1440x900`; `default` undoes it) makes it
  2x; then log out and in again (live: admin, no password) for sharp text.
- `drivers/hda/cs4208.c`, and so applehda.ko, is GPL-2.0-or-later, after
  thomas-shirley/macbook8.1-speaker-driver.
