# MacBook の内蔵 Wi-Fi（試験版）

NextBSD 27.0.0 Public Beta（amd64）には、MacBook の内蔵 Wi-Fi（Broadcom）のドライバが入っていません。これはそれを追加する pkg です。NextBSD の公式のものではありません。

> **注意：実機ではまだ試していません。** 確かめたのは、ビルドできること、NextBSD 27.0.0（290）のカーネルに読み込めること、入れたり消したりできることまでです。カーネルのドライバなので、起動しなくなることもありえます。下の「起動しなくなったら」を先に読んでください。試した結果は、動いても動かなくても、[Issues](https://github.com/wainohito/nextbsd-ja/issues) で教えてください。

## 対応するチップ

機種名は目安です。同じ年の機種でもチップが違うことがあるので、NextBSD のターミナルで `pciconf -lv` を実行し、`vendor=0x14e4` の `device` で確かめてください。

| チップ | device | 主な機種 | この pkg |
|---|---|---|---|
| BCM4350 | 0x43a3 | MacBook 12インチ（2015〜2017）、MacBook Pro 13インチ（2016、2017）の Touch Bar なし | 対応。元のドライバの作者が MacBook Pro 13インチ（2016）で動作を確認 |
| BCM43602 | 0x43ba〜0x43bc | MacBook Pro 2015、2016〜2017 の Touch Bar つき | 対応（追加したもの。どこでも動作未確認）。802.11n まで |
| BCM4360 | 0x43a0 | MacBook Air 2013〜2017、MacBook Pro 2013〜2014 | 非対応。公開されたドライバがない |
| BCM4331、BCM43224、BCM4322 など | 0x4331、0x4353、0x432b | 2012年ごろまでの機種 | 非対応。方式が違い（SoftMAC）、別のドライバが必要 |
| BCM4364、BCM4355、BCM4377 | 0x4464、0x43dc、0x4488 など | 2018〜2020（T2 チップつき） | 非対応。ファームウェアが macOS の中にしかなく、再配布できない |

非対応の機種では、NextBSD が対応している USB の Wi-Fi アダプタ（Realtek、Ralink など）を使う方法があります。

## 入れ方

[Releases](https://github.com/wainohito/nextbsd-ja/releases) の pkg を USB メモリなどでコピーして、ターミナルで次を実行し、再起動します。

    sudo pkg add NextBSD-wifi-macbook-27.0.0.20261225.pkg

再起動するとドライバが自動で読み込まれ、設定アプリの「ネットワーク」に Wi-Fi が出るはずです。`nbwifi status` で、ドライバとチップの状態を確認できます。報告には `nbwifi status` と `dmesg | grep brcmfmac` の結果をつけてください。

消すときは `sudo pkg delete NextBSD-wifi-macbook` を実行して再起動します。

NextBSD 27.0 のカーネル専用です。27.1 には入りません。

## 起動しなくなったら

起動時のローダの画面でプロンプトに移り（Esc）、次を入力すると、このドライバを止めて起動できます。そのあと pkg を消してください。

    set hint.brcmfmac.0.disabled=1
    boot

## 中身とライセンス

- ドライバ：[narqo/freebsd-brcmfmac](https://github.com/narqo/freebsd-brcmfmac)（ISC）。NextBSD が Raspberry Pi 5 用に取り込んだもの（[nextbsd-kernel-extensions](https://github.com/nextbsd/nextbsd-kernel-extensions) の BroadcomFMAC、d664b6a）に、[macbook-pcie.patch](macbook-pcie.patch) を当てて amd64 用にビルドしています。
- ファームウェア：[linux-firmware](https://gitlab.com/kernel-firmware/linux-firmware) の brcmfmac4350c2-pcie.bin、brcmfmac4350-pcie.bin、brcmfmac43602-pcie.bin。Broadcom のもので、LICENCE.broadcom_bcm43xx に従い、変更せずに入れています。

## English

An **experimental** driver for the Broadcom Wi-Fi in some MacBooks, which
the NextBSD 27.0.0 Public Beta (amd64) does not have. Unofficial, and **not
yet tried on real hardware**: it builds, and loads into build 290's kernel.

It covers the BCM4350 (14e4:43a3; the driver's author runs it on a 2016
13-inch MacBook Pro) and the BCM43602 (14e4:43ba-43bc; added here from
Linux's bring-up sequence, 802.11n only for now, untested anywhere). Not
covered: BCM4360 (no open driver), the SoftMAC chips of about 2012 and
before, and the 2018-2020 T2 Macs, whose firmware can't be redistributed.

`sudo pkg add` it and restart. If the computer no longer starts, type
`set hint.brcmfmac.0.disabled=1` and `boot` at the loader prompt, then
delete the package. For the 27.0 kernel only.

The kext goes to /System/Library/Extensions, the only folder kextd loads
drivers from by itself; pre-deinstall takes it away. make-wifi-pkg.sh
builds the package. The driver is ISC-licensed; the firmware is Broadcom's,
unmodified, under LICENCE.broadcom_bcm43xx, included in the package.
