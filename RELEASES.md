# 官方版本与第三方分支

这份规范用于辨认项目维护者发布的版本和安排发布流程。它不增加 MPL 或 MIT 的使用条件，也不限制合法的独立修改和再分发。

## 如何辨认官方版本

Musubi 的维护者为 SandManRe。官方发行版由维护者在指定的项目发布渠道明确发布，附对应源码提交、发行说明和文件 SHA-256。官方渠道以维护者确认的地址为准。当前仓库尚未指定公开发布地址。

本地构建、main 最新提交、测试包、第三方重编译件都不自动获得官方发行身份。仅有相同文件名、版本字符串或 Git 标签不足以证明来源。请先确认发布渠道，再比对其中发布的摘要。摘要只能证明文件与参照文件一致。

## 版本如何记录

| 层次 | 当前基线 | 何时更新 |
| --- | --- | --- |
| Loader（dinput8.dll） | 2.1.0 | 代理、发现、注册或加载行为改变 |
| API 与配套清理程序 | 2.4.0 | 公共服务实现、能力或缺陷修复变化 |
| 插件 ABI | 1 | 只有不兼容的二进制合同才引入新 ABI |
| 集成基线 | Alpha 15.9.1 | 记录一组共同验证的组件及游戏版本 |

集成编号不要求两个 DLL 同步改号。15.9.2 是另一项目的源码交接节点。

从 2.1.0 起，dinput8.dll 独立使用主版本.次版本.修订号，三个字段均为数字。Musubi 整合包的 Alpha、Beta 标识不计入 DLL 版本。修改 `loader/Version.h` 后，同步更新本表和 README。

Loader 2.1.0 支持 nioh2Manager 同名目录挂载。API 2.2.0 的散文件路径仅支持 mods 下的普通一级目录。

## API 2.4.0 升级说明

- 退出游戏后一起替换 MusubiAPI.dll 和 MusubiArchiveCleanup.exe。回退时成对还原。Loader 仍为 2.1.0，ABI 仍为 1，原有插件和配置可保留。
- 新增可选的 [HybridHostIdentity](docs/API.md#hybridhostidentity)。旧订阅和原始快照仍使用 HybridAPI，新接口提供 MusubiAPI 名称。已有插件不必修改。宿主没有全局重命名插件 ID。
- 资源销毁共享接口及其偏移保持不变。升级不需要更换已有 2.3.0 旅行加速、魂核适配版。

## API 2.3.0 升级说明

- 退出游戏后成对更新 MusubiAPI.dll 和 MusubiArchiveCleanup.exe。Loader 仍为 2.1.0，ABI 仍为 1。回退时还原同一版本的两个文件。
- 新增 [HybridResourceDestroy](docs/API.md#hybridresourcedestroy)。所有使用该入口的插件都需切换至订阅路径。旧插件仍能自行安装 Hook，可能导致共享订阅失败。遇到占用时查 MusubiStatus.json 的 ResourceDestroy 和插件日志。
- 只共享销毁通知。自定义物品的注册、扩表、索引和撤销仍由各插件负责。

## API 2.2.1 升级说明

- 退出游戏后成对更新 MusubiAPI.dll 和 MusubiArchiveCleanup.exe。Loader 仍为 2.1.0，ABI 仍为 1。回退时一起还原两份文件。
- 修正宿主自身 Hook 的 claimMismatch 误报，保留旧插件读取的登记名和事件发送者。
- MusubiStatus.json 新增 failedMs 和 totalStartupMs。入口列表末尾增加 ResourceDestroy 只读观测，未安装销毁 Hook，也未解决插件间的入口竞争。见[诊断说明](docs/API.md#启动和入口诊断)。

## API 2.2.0 升级说明

- 目标为 Steam 1.28.08，Loader 保持 2.1.0，插件 ABI 保持 1。API 与清理程序必须成对升级。
- 新增 [LooseModel 和 LooseTexture](docs/LOOSE.md)。原有 NativeAdd 第三列为 `-` 时继续打包进 20 号归档。已使用原生键的插件可通过清单标记按项迁移。回退到旧版时要还原清单，新枚举插件需同时停用或回退。
- 离线验证覆盖同名局部键、混合包、纯散文件、文件校验、冲突、归档清理和容量边界。运行 `./Test.ps1`，再用 Python 3.11 或更高版本执行 `python LooseTest.py game` 和 `python LargeArchiveTest.py game`。将 game 替换为只读测试游戏根目录。
- 实机验证覆盖混合包的六组模型预览、外部贴图绑定、两组战斗召唤，以及纯散文件插件在仅挂载原版 00 至 19 号归档时的登记、复制、查键和退出清理。独立测试插件未创建渲染实例。未测大型自定义角色的渲染性能或显存占用。

正式版使用 vX.Y.Z 标签。发行说明单列 Loader、API、ABI 和已测游戏版本。已发布标签和资产不原地替换。修复后发新版本，问题版本保留撤回说明及可回退组合。

## API 配套发布

每次构建、打包、升级和回退都要配对处理 `MusubiAPI.dll` 与 `MusubiArchiveCleanup.exe`。两者共用 [API 版本定义](api/Version.h)，清理程序不单独升版。CMake 先生成清理程序，再将其 SHA-256 编入 API。即使版本号相同也不能跨批混用。独立包和合集中的两个文件都应放在游戏根目录。

从最终 ZIP 解压后，检查两份文件的版本和摘要。使用动态归档验证链接挂载、退出清理和缓存复用。若缺件、错配或验证失败，暂停发布。

## 发布检查清单

1. 从已评审的干净提交导出源码，在独立目录重建。记录完整提交号、工具链、目标架构和构建命令。
2. 运行 ./Test.ps1。涉及 ABI 或入口的变更补测旧插件、可选服务缺失、冲突与失败恢复。将离线通过和实机确认分别列出。
3. 明确列出 dinput8.dll、MusubiAPI.dll、MusubiArchiveCleanup.exe 的组件版本与 SHA-256，注明已验证的组合、游戏版本、已知问题、升级和回滚方法。测试插件和开发日志不放入玩家包。
4. 附带 LICENSE、LICENSES/、THIRD_PARTY.md 和 vendor/minhook/LICENSE.txt。随发行包提供该构建对应的核心源码，或在包内注明接收者可用的固定源码获取方式。确认源码包包含构建脚本和对应的许可文件。
5. 维护者在指定渠道发布发行说明、源码包、二进制包及摘要。发布后从该渠道重新下载核对。发现严重问题时标记受影响版本、停用建议及上一组可用版本。

## 第三方维护与整合包

欢迎开发分支、补丁和整合包。建议修改版在说明和诊断信息中写明自己的名称、上游提交、改动、兼容范围及反馈地址，例如 Musubi Community Build（基于上游提交号）。不要把未经维护者发布的版本宣传为官方发行或暗示官方背书。无需为区分来源擅自修改插件依赖的 ABI、导出名和清单格式。

整合包请分别注明原版组件和修改组件。对于分发的 MPL 组件，向接收者提供对应版本的受许可源码或获取方式。分发修改版时，仅提供未经修改的上游链接无法让接收者取得实际改动。向上游提交 PR 完全自愿。详见 [MPL 2.0](LICENSES/MPL-2.0.txt) 和 [Mozilla FAQ](https://www.mozilla.org/en-US/MPL/2.0/FAQ/)。
