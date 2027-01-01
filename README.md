# Polybook

**English** · [Русский](README.ru.md) · [简体中文](README.zh-CN.md)

Paste a Polymarket link, pick an outcome and watch the live order book. Gold marks the prices where you have open orders. Edit or cancel them in **My orders**.

[Download a release](https://github.com/Jeanorochka/Polybook/releases/latest) · [Build from source](docs/BUILD.md)

On wide screens the **trade tape** sits between the book and **My orders**. Green rows show buys and red rows show sells for the selected outcome. Times are local. Click **Ⅱ** or scroll to inspect a trade, then click **▷** to return to the latest trades. The book keeps updating during a pause.

![Trade tape between the book and My orders, with sample orders highlighted in gold](docs/orderbook-en.png)

| System | Getting started |
| --- | --- |
| Windows x64 | Extract the ZIP and open `polybook.exe`. |
| macOS | Choose the Apple Silicon or Intel DMG. Drag Polybook to Applications. |
| Arch Linux x86_64 | [Install Qt](docs/BUILD.md#arch-linux), unpack the archive and run `./polybook`. |

Choose **View only** to start without a wallet. Trading is optional and places real orders. Never share a private key or enter a seed phrase.

Independent desktop client. Windows and macOS builds have no publisher certificate or Apple notarization.
