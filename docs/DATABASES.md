# 公共数据库注册 · 2.6.5 实验版

适用于 Steam 1.28.08 x64。ABI 1 保留旧字段位置。通过 `HybridGetDatabases(host->services)` 取版本 1 服务。返回空指针时停用扩展。旧版私有物品表、查询补丁以及数据库初始化和销毁钩子必须一起移除。

## 提交

在插件 start 处于 Starting 时一次提交。每个插件最多 64 行，全局最多 128 行。启动注册结束后封存。2.6.2 起将注册和挂接分开，最多等待 30 秒，每隔约 10 毫秒检查初始化入口与销毁服务，连续两次就绪后才安装。超时或安装失败不补写活动表。一个表内同一键只能有一个注册者。请求数组由服务复制，回调和 context 必须在整个进程内有效。

```cpp
// 示例仅演示接口。实际发布前须确定未占用的物品 ID 和模板的业务含义。
bool submitItem(const HybridHost* h, uint32_t source, uint32_t key) {
    auto db = HybridGetDatabases(h->services);
    if (!db) return false;
    HybridRowRequest row{sizeof row, HybridTable::Item, source, key,
                         UINT32_MAX, nullptr, nullptr};
    HybridDatabaseBatch batch{sizeof batch, 1, &row, nullptr, nullptr, nullptr};
    return db->submit(h->token, &batch) != 0;
}
```

## 发布

- Actor、Skill、Species、Item 的原生行数分别为 1332、1080、78、2493，行宽为 812、220、20、416 字节。模板和可选辅助记录必须来自原表。行号随提交顺序而变，跨表关联使用键。
- 原生初始化返回时仅记录待处理状态。游戏启动流程的数据库就绪检查通过后，在该调用线程逐插件验证所有行，再调用批次 prepare。可在这里绑定已就绪的独立资源。返回 0 仅跳过本插件当代请求。避免阻塞、重入或直接写入游戏。
- 行回调先在各插件的独立副本上执行。行回调收到 context、表、目标键、私有行副本、可空的只读辅助行、行宽。回调返回 0 或抛出异常会取消该插件本代的整批请求。合并阶段复用已验证行，不二次调用插件。共享表本身不可用时，依赖它的插件都会被跳过。服务从原模板重建相对字符串引用。除 Species 只写索引键外，首 DWORD 由服务写为新键。其他关联字段由插件填写。
- 只有全部待发布表和索引校验通过才写入。changed(context,1) 表示已发布，changed(context,0) 表示即将退回。submit 成功和插件 Ready 均不保证实际发布。通过 published(插件 ID) 查询当代状态。copyRow 仅复制本代新增行，目标长度须等于行宽，副本内的相对偏移不能独立解引用。
- 原生资源销毁前或初始化重入前恢复原表。依赖游戏在这些边界串行访问。为避免旧指针悬空，实验版最多保留 32 代，达到上限后需重启。没有热卸载或存档迁移功能。
