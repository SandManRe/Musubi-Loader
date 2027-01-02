# Musubi SDK · 2.6.5

[2.6.5 缺失魂核声明](MissingCores.md)

[公共数据库注册与生命周期](DATABASES.md)

目标环境为 Windows x64、MusubiAPI 2.6.5、ABI 1。

- [角色资源组实验接口](ACTORGROUPS.md) 介绍新增角色的资源绑定和生命周期。
- [MapUpdate 与自动分解接入](MAPUPDATE.md) 提供示意代码、兼容分支和联测步骤。
- [模型和贴图散文件](LOOSE.md) 从声明文件到查询原生键，包含旧版迁移说明。
- [资源包](ARCHIVES.md) 与 [离线工具](TOOLS.md) 涵盖资源定位、冲突检查、事件采集与封包。
- [开发教程](TUTORIAL.md) 从 Hello 到自己的插件，学习异步启动与依赖。
- [接入规范](SDK.md) 核对清单、入口和生命周期。
- [API 参考](API.md) 按服务表查询参数、返回值、线程和有效期。
- [类型定义](TYPES.md) 查看结构、枚举、回调与事件。可用 [CSV](API.csv) 筛选成员。

在包含 sdk 和 examples 的根目录下执行

```powershell
./examples/Hello/Build.ps1
./examples/AsyncHello/Build.ps1
```

第一条命令构建并自测 Hello，第二条编译依赖 Hello 1.x 的 AsyncHello。两个示例不会自动部署。SDK 与示例附带 [MIT 许可](../sdk/LICENSE)。

## 资源包

参阅 [HybridArchives 接入指南](ARCHIVES.md)，了解文件布局、登记、读取、冲突、退出和回退。
