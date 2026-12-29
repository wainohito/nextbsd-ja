# MacBook の内蔵 Wi-Fi（試験版）

NextBSD 27.0.0 Public Beta（amd64）には、MacBook の内蔵 Wi-Fi（Broadcom）のドライバが入っていません。これはそれを追加する pkg です。NextBSD の公式のものではありません。

> **注意：試験版です。** 2015年（MacBook8,1）と 2017年（MacBook10,1）の 12インチ MacBook の実機で、接続と、スリープ後の再接続を確かめました（2026年12月30日の版）。ほかの機種ではまだ試していません。カーネルのドライバなので、起動しなくなることもありえます。下の「起動しなくなったら」を先に読んでください。試した結果は、動いても動かなくても、[Issues](https://github.com/wainohito/nextbsd-ja/issues) で教えてください。

12インチ MacBook には、この Wi-Fi とほかのドライバ、日本語化を全部入れた [専用の ISO](../macbook12/README.md) もあります。

## 対象の機種

**対象は次の機種だけです。** 機種 ID は、macOS なら「このMacについて」→「システムレポート」の「機種ID」で確かめられます。

| 機種 | 機種 ID | チップ（device） | 見込み |
|---|---|---|---|
| MacBook 12インチ（2015） | MacBook8,1 | BCM4350（0x43a3） | **実機で動作** |
| MacBook 12インチ（2017） | MacBook10,1 | BCM4350（0x43a3） | **実機で動作** |
| MacBook 12インチ（2016） | MacBook9,1 | BCM4350（0x43a3）のはず。要確認 | 期待できる |
| MacBook Pro 13インチ（2016、2017）Touch Bar なし | MacBookPro13,1、MacBookPro14,1 | BCM4350（0x43a3） | 期待できる。元のドライバの作者が 2016年の 13インチで動作を確認 |
| MacBook Pro 13インチ（2015） | MacBookPro12,1 | BCM43602（0x43ba） | 制限あり |
| MacBook Pro 15インチ（2015） | MacBookPro11,4、MacBookPro11,5 | BCM43602（0x43ba）。11,5 は要確認 | 制限あり |
| MacBook Pro（2016、2017）Touch Bar つき | MacBookPro13,2、13,3、14,2、14,3 | BCM43602（0x43ba） | 制限が大きい |

- 「実機で動作」のほかは、この pkg では動作を確かめていません。
- **BCM43602 の機種は、動いても 2.4GHz だけになるかもしれません。** Linux でも、同じファームウェアで 5GHz のアクセスポイントが見えない、つながりにくいという報告があります（[12,1](https://bugs.launchpad.net/ubuntu/+source/linux/+bug/1448567)、[Touch Bar つき](https://github.com/Dunedan/mbp-2016-linux#wi-fi)）。この pkg では 802.11n までです。
- 確実なのはチップの番号です。NextBSD のターミナルで `pciconf -lv` を実行し、`vendor=0x14e4` の行の `device` が `0x43a3` か `0x43ba`〜`0x43bc` なら対象です。

### 対象外の機種

| 機種（目安） | チップ | 理由 |
|---|---|---|
| 2018〜2020年の T2 チップつきの機種 | BCM4364、BCM4355、BCM4377 | Linux でも、ファームウェアを macOS から取り出す必要がある。再配布できない |
| MacBook Air 2013〜2017、MacBook Pro 2013〜2014 | BCM4360 | Linux 用は Broadcom の非公開のドライバ（wl）で、NextBSD では使えない |
| 2012年ごろまでの機種 | BCM4331、BCM43224、BCM4322 など | 方式が違い、別のドライバの移植が必要 |
| Apple シリコンの機種 | | この pkg は amd64（Intel）用 |

対象外の機種では、NextBSD が対応している USB の Wi-Fi アダプタ（Realtek、Ralink など）を使う方法があります。

## 入れ方

[Releases](https://github.com/wainohito/nextbsd-ja/releases) の pkg を USB メモリなどでコピーして、ターミナルで次を実行し、再起動します。

    sudo pkg add NextBSD-wifi-macbook-27.0.0.20261230.1.pkg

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
the NextBSD 27.0.0 Public Beta (amd64) does not have. Unofficial. Tried on a
MacBook8,1 and a MacBook10,1, where it connects, also again after a sleep
(the package of 2026-12-30); not on the other models. There is also an
[ISO for the 12-inch MacBook](../macbook12/README.md) with everything in it.

| Models | Identifier | Chip | Expect |
|---|---|---|---|
| MacBook 12-inch 2015 | MacBook8,1 | BCM4350 (14e4:43a3) | **works** |
| MacBook 12-inch 2017 | MacBook10,1 | BCM4350 | **works** |
| MacBook 12-inch 2016 | MacBook9,1 | BCM4350, to be confirmed | good chances |
| MacBook Pro 13-inch 2016, 2017 without Touch Bar | MacBookPro13,1, 14,1 | BCM4350 | good chances: the driver's author runs it on a 2016 one |
| MacBook Pro 2015 | MacBookPro12,1, 11,4, 11,5 (11,5 to be confirmed) | BCM43602 (14e4:43ba) | limited |
| MacBook Pro 2016, 2017 with Touch Bar | MacBookPro13,2, 13,3, 14,2, 14,3 | BCM43602 | very limited |

BCM43602 support was added here from Linux's bring-up sequence (802.11n
only). With the same firmware, Linux users report no 5 GHz networks and
poor connections. `pciconf -lv` shows the chip. Not covered: the T2 Macs of
2018-2020 (firmware only from macOS), BCM4360 (2013-2017; Linux has only
Broadcom's closed driver), the SoftMAC chips of about 2012 and before.

`sudo pkg add` it and restart. If the computer no longer starts, type
`set hint.brcmfmac.0.disabled=1` and `boot` at the loader prompt, then
delete the package. For the 27.0 kernel only.

The kext goes to /System/Library/Extensions, the only folder kextd loads
drivers from by itself; pre-deinstall takes it away. make-wifi-pkg.sh
builds the package. The driver is ISC-licensed; the firmware is Broadcom's,
unmodified, under LICENCE.broadcom_bcm43xx, included in the package.
