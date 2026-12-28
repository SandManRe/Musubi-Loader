# Musubi SDK · Beta 1

目标环境为 Windows x64、MusubiAPI 1.19.0、ABI 1。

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
