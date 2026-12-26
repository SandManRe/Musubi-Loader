# 第三方组件与源码来源

Musubi 自有文件的许可范围见[授权索引](LICENSE)。Loader 和 API 使用 MPL 2.0，公开 SDK 和示例使用 MIT。

vendor/minhook 收录 MinHook 1.3.4（Tsuda Kageyu）及 HDE（Vyacheslav Patkov）。其版权、BSD 条款和免责声明见 [vendor/minhook/LICENSE.txt](vendor/minhook/LICENSE.txt)。源码分发保留原声明，二进制分发时随文档或其他随附材料提供该文件及[授权索引](LICENSE)、[MIT 声明](LICENSES/MIT.txt)、[MPL 正文](LICENSES/MPL-2.0.txt)和对应核心源码的获取方式。

Loader 源码来自 Musubi Alpha 15.0，API 与 SDK 主头来自 Alpha 15.9.1，事件头沿用 HybridAPI 定义。独立构建直接使用标准 MinHook hook.c，原工程引用的整合面板 HookBatch.c 和 GameRead.c 不随本仓库分发。未引入其他 Mod 的玩法核心、游戏二进制或资源。

基线归档记录如下，仅用于辨认原工作区构建。独立工程重新链接后文件摘要可能变化。

| 原部署文件 | SHA-256 |
| --- | --- |
| dinput8.dll | 502BE28E509E5D831523B1D953366A905CE2CC5ECF3D2ADC5344C1B36F466B05 |
| MusubiAPI.dll | 29A265FF1CB68E7AAAA6936A09DD5A3F1FF66EA83BFC508624D1D66BCFF4B92F |
