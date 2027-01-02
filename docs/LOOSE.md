# 模型与贴图散文件

Musubi API 2.4.0，Windows x64，ABI 1。适用于已有原生模型或贴图接入代码的插件。宿主校验文件并发布本进程可查询的键。作者决定哪个角色使用这些键、何时创建实例和归还引用。单独复制模型文件不会创建角色，也不会自动分离内嵌贴图。

## 从两个文件开始

把 SDK 中的 examples/Loose 复制为 ExampleMod，准备游戏可解析的原生文件。开发目录和最终安装目录请保持相同的文件夹名，方便离线检查路径冲突。安装时插件清单须位于普通目录 mods/ExampleMod 下，当前不支持管理器链接目录，文件夹可以与插件 ID 不同。

~~~text
ExampleMod/
  ExampleMod.musubi.ini
  ExampleMod.dll
  resources/
    archives.tsv
    hero.mdltexpk
    hero.g1t
~~~

编辑 resources/archives.tsv。三列用制表符隔开，无标题、注释、空行和 BOM。局部名称可自定义，大小写不敏感。只需要模型或只需要贴图时也可单独声明。

~~~text
Hero/Model	hero.mdltexpk	loose-model
Hero/Texture	hero.g1t	loose-texture
~~~

在 SDK 根目录执行，game/archive 是原版归档目录的示例位置。loose 只支持新建的纯散文件清单，按块计算每项摘要，不覆盖现有 Package.h。更新时先在工作区另存旧头文件，再重新生成并检查差异。

~~~powershell
python tools/musubi.py loose ExampleMod
python tools/musubi.py verify game/archive ExampleMod=ExampleMod
~~~

生成的 Package.h 使用 HybridArchiveMode::LooseModel 和 HybridArchiveMode::LooseTexture，baseArchive 和 baseIndex 都为 0。编译时包含 SDK 的 sdk 目录和示例头文件，Package.h 与 LoosePair.hpp 只供开发。主动检查 registerPackage 的返回值，老版宿主不认识新枚举。ABI 和服务表大小无法单独判断 2.2 支持情况。

~~~cpp
#include "LoosePair.hpp"
#include "Package.h"

// 从普通插件的 start 调用一次。不要在此处等待原生表。
bool registerResources(const HybridHost* host) {
    return looseExample::submit(host, resources);
}

// 在游戏线程的资源更新点调用。两个键均 Ready 才会写入 keys。
HybridNativeKeyState queryResources(const HybridHost* host, looseExample::Keys& keys) {
    return looseExample::query(host, keys);
}
~~~

示例查询固定的 Hero/Model 和 Hero/Texture。自定义名字时同步修改查询，单个文件可直接调用 nativeKey。Pending 时下一帧再试并限制重试时间。Ready 后将键交给插件现有的模型、贴图加载与绑定逻辑，其他状态停止该功能。键不能写入存档，不能按相邻数字推算。注册和查询的生命周期见 [资源包](ARCHIVES.md)。

## 迁移已有插件

| C++ 模式 | 清单第三列 | 结果 |
|---|---|---|
| LooseModel | loose-model 或 - | 原生散文件 .mdltexpk |
| LooseTexture | loose-texture 或 - | 原生散文件 .g1t |
| NativeAdd | loose-model 或 loose-texture | 同上，适合旧 DLL 已按局部名查询原生键的插件 |
| NativeAdd | - | 保持原有归档方式 |
| Add 或 Override | 原值 | 保持原有归档方式 |

混合包只提交一个 HybridArchivePackage。新项目可在原声明数组中加入两项新枚举。旧插件保留原文件和摘要时只需改对应清单第三列，先确认插件没有依赖这些条目的归档行号。迁移前备份清单，回滚旧宿主时一并还原。特效、图标、动作原样保留，不要批量修改所有 G1T。旧版宿主会拒绝新标记，可能导致同批资源无法加载。

- resolve 对散文件返回 0。copyResource 的长度查询与校验复制仍可用，整项复制会占用调用者的缓冲区。
- 散文件不占 20 号归档的行或 512 MiB 合并预算。全为散文件时无需生成这份归档。混合包剩余条目的行号可能改变。
- 单项上限 384 MiB。宿主按 1 MiB 分块校验 SHA-256，并持有只读共享句柄至进程退出。启动仍会读文件，游戏解析仍可能分配完整缓冲区。替换资源前退出游戏。
- 所有插件的 NativeAdd、LooseModel、LooseTexture 共用最多 64 个候选键。已占用的键会跳过。游戏可用键不足时查询返回 Exhausted。
- 安装位置须为 mods 下的一级目录。目录名和资源文件名各限 128 个 ASCII 字母、数字、点、下划线或短横线，禁止首尾点、设备名和重解析点。文件直接放在 resources 内。从 mods/ 开始的完整相对路径最长 240 个字符。禁止重复物理路径名或与归档名冲突。局部名与插件 ID 合并后最长 240 个字符。
- 不会将 FBX、DDS、PNG 自动转换为游戏格式。文件名和摘要通过校验不能保证骨架、材质、贴图槽或模型格式兼容。

## 验证和排错

在 MusubiLoader.log 查看本次启动的 loose-plan，核对散文件总数、字节数和剩余归档行数。纯散文件会记录 archive-objects loose-only。第一次成功查询后，loose-ready 给出类型、键和字节数。键发布只说明注册成功，需另查游戏内显示、切换和重载。

| 结果 | 检查方向 |
|---|---|
| loose-mode 或 loose-type | 清单标记、C++ 模式及扩展名是否一致 |
| loose-directory、loose-folder、loose-filename 或 loose-path-length | 插件位置、目录和文件名是否满足约束 |
| loose-path-collision | 物理路径是否重复或命中原版与其他声明 |
| size-or-content-mismatch | 确认文件版本，更新摘要并重新编译 |
| loose-key-capacity | 全部插件的原生键需求是否超过 64 个 |
| resolve 返回 0 | 散文件没有行号，按局部名查询 nativeKey |
