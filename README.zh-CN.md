# Polybook

[English](README.md) · [Русский](README.ru.md) · **简体中文**

粘贴 Polymarket 链接，选择市场选项，即可查看实时订单簿。金色标出了你的挂单所在的价位。你可以在**我的订单**中修改或撤销挂单。

[下载最新版本](https://github.com/Jeanorochka/Polybook/releases/latest) · [从源码构建](docs/BUILD.md)

宽屏模式下，**逐笔成交**面板位于订单簿和「我的订单」之间。绿色行表示买入，红色行表示卖出，仅显示所选结果的成交。时间为本地时间。点击 **Ⅱ** 或滚动列表可暂停查看，点击 **▷** 返回最新成交。暂停期间订单簿仍会更新。

![订单簿和「我的订单」之间的逐笔成交，金色高亮显示模拟挂单所在的价位](docs/orderbook-zh-CN.png)

| 系统 | 启动方式 |
| --- | --- |
| Windows x64 | 解压 ZIP 文件，打开 `polybook.exe`。 |
| macOS | 选择适用于 Apple Silicon 或 Intel 的 DMG，将 Polybook 拖到“应用程序”文件夹。 |
| Arch Linux x86_64 | [安装 Qt](docs/BUILD.md#arch-linux)，解压后运行 `./polybook`。 |

选择**仅查看行情**即可在不连接钱包的情况下使用。连接钱包后，确认下单会提交真实订单。请勿向任何人透露私钥，也不要输入助记词。

本应用是独立开发的第三方客户端。Windows 和 macOS 版本未使用发行者证书签名，macOS 版本未经 Apple 公证。
