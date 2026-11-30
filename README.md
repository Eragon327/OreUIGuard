# OreUIGuard

LeviLamina 客户端插件，用于缓解基岩版资源包 / Ore UI 的远程代码执行漏洞（2026 年 11 月，
影响 26.52–26.63，官方在 26.65 静默修复）。

**这不是官方补丁的替代品：能升级到 26.65 或更高版本时，请优先升级。**

## 漏洞简介

1. 资源包里的 `hbui/` 目录会被挂载到游戏自身的 `data/gui/dist/hbui`，而 Ore UI 的界面脚本
   正是从这里加载的。
2. 游戏判断一个包能否挂载 `hbui` 时只检查 `content.zipe` 是否存在，不校验内容，空文件即可。
3. 恶意 `index.html` 拿到 `window.engine` 后会请求 `vanilla.editor` facet，再调用
   `navigateUri("file:///.../x.exe")` / `navigateUri("ms-settings:about")`。
   Windows 上该接口把 URI 原样交给系统 shell，于是可以执行任意程序。

## 插件做了什么

| 层面 | 做法 |
| --- | --- |
| URI 执行链 | Hook `AppPlatform::launchUri`（虚拟函数，通过对象 vtable 取址，不依赖导出符号），只放行白名单协议（默认 `http`、`https`），`file:`、`ms-*`、`mailto:`、`shell:`、盘符路径等一律拦截并写日志。所有 Ore UI facet（含 `vanilla.editor`）最终都走这个出口 |
| 运行时资源包 | Hook `ResourcePackManager::setStack`，在资源包栈交给游戏之前检查，发现同时含 `content.zipe` 与 `hbui/index.html` 的包时，从该包起截断整个栈（后面的包一并丢弃，日志会写明） |
| 进入世界 | 监听 `ClientJoinLevelEvent`，进服后对已生效的四个栈再清理一次（服务器下发包的主要入口） |
| 磁盘残留 | 启动时后台扫描游戏目录下的 `resource_packs`、`development_resource_packs`，以及用户数据目录 `Minecraft Bedrock`（含服务器下发包缓存 `minecraftpe/packcache`、`premium_cache`、`com.mojang` 与存档内的包；同时检查 `%APPDATA%/Minecraft Bedrock`），报告可疑包；可选自动隔离（重命名为 `*.quarantined`） |

## 配置

首次启用后生成 `config/config.json`：

```json
{
    "version": 1,
    "uriGuard": {
        "enabled": true,
        "blockUnknownScheme": true,
        "allowedSchemes": ["http", "https"],
        "logBlocked": true
    },
    "packGuard": {
        "enabled": true,
        "removeAtRuntime": true,
        "scanAtStartup": true,
        "quarantineOnDisk": false,
        "scanDepth": 8,
        "extraScanRoots": []
    }
}
```

- `uriGuard.allowedSchemes`：允许 `navigateUri` 的协议。想放行邮件反馈可加 `"mailto"`，
  但 `mailto` 同样会在无确认的情况下拉起系统程序，不建议。
- `uriGuard.blockUnknownScheme`：为 `false` 时不做协议过滤，仅建议排障时临时使用。
- `packGuard.quarantineOnDisk`：默认只报告不改动文件；开启后把可疑包目录改名隔离。
- `packGuard.extraScanRoots`：额外的扫描根目录，绝对路径，比如把其他游戏实例的
  `com.mojang` 目录也纳进来。

## 构建

```bash
xmake f -y -p windows -a x64 -m release --target_type=client
xmake
```

产物在 `bin/OreUIGuard/`，把整个文件夹放进客户端的 `mods/` 即可。

依赖 `levilamina 26.60`（client 构建）。26.60 不再导出 `OreUI::EditorFacet::navigateUri`、
`ResourcePackManager::removeIf` 和 `PackInstance`/`PackReport` 的拷贝、移动赋值，上面的两个
Hook 已改成不依赖这些符号的写法，详见 `docs/mcapi-request-26.60.md`。

## 测试

判定逻辑（协议解析、资源包特征识别）已抽到 `UriPolicy.h` / `PackScanner.h`，可脱离游戏单独跑：

```bash
clang++ -std=c++20 -O1 -Isrc test/GuardLogicTest.cpp -o build/guard_test.exe
./build/guard_test.exe
```

覆盖了 `file:`、`ms-settings:`、`mailto:`、`javascript:`、盘符路径、大小写与前后空白等用例，
以及“含 hbui 但没有 content.zipe”“有 content.zipe 但没有 hbui”等不应误报的情况。

## 已知限制

- Hook 走 LeviLamina 的符号解析，若客户端版本与 `levilamina` 包不匹配导致符号缺失，
  插件只会在日志里报错并以“未启用”状态继续运行，不会崩溃。
- 26.60 起 `ResourcePackManager::removeIf` 不再可用，拦截方式改为“从第一个可疑包起截断栈”：
  普通资源包只是不让它挂 `hbui`，而被恶意包压在后面的其它包也会一起失效（有日志）。
- URI 拦截挂在 `AppPlatform::launchUri` 上，游戏自身若用非 `http`/`https` 协议拉起系统程序
  （例如以后新增的 `ms-*` 跳转），需要自行加进 `uriGuard.allowedSchemes`。
- 资源包栈扫描依赖 `content.zipe` + `hbui/index.html` 两个特征；只改其他 Ore UI 资源
  （换皮、假登录页）的包不会被拦截，那类问题只能靠升级版本解决。
- 磁盘扫描不认识压缩包（`.mcpack` / `.mcaddon`）；可疑压缩包需要手动解压检查。
- 插件只保护本机客户端，不阻止恶意包继续在其他未升级设备上传播。
