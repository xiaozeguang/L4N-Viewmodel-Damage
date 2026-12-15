# L4N Viewmodel Damage

Left 4 Dead 2 的 L4N 客户端插件，适用于 Windows x86。插件读取本地玩家的实血和倒地状态，控制配套第一人称手模的材质显示。无需在服务端安装。

## 安装

1. 完全退出游戏。若已使用旧测试版，请先把 `CCGloveSync.dll` 移出 `bin/neko/plugins`，避免两个插件同时控制同一套材质。
2. 把插件 ZIP 里的 `bin` 合并到游戏根目录。确认插件位于 `Left 4 Dead 2/bin/neko/plugins/L4NViewmodelDamage.dll`。
3. 启用兼容的手模 VPK 并重启游戏。ChristmasCherry 正式包使用 v1.0 标题，旧 R6 手模仍兼容。Hunter 受扑与倒地修正随战损主模型提供。

退出游戏后移走新 DLL 即可卸载。若要恢复旧版，再放回旧 DLL。

## 工作方式

| 本地玩家状态 | 手套 |
| --- | --- |
| 实血至少 70 | 完整 |
| 实血 51 至 69 | 破损 |
| 实血不超过 50 或已倒地 | 裸手 |

临时血不计入判定。插件只处理本地玩家，未适配分屏或旁观目标。测试版本为 `0.6.0-test`。开发环境为 L4D2 2.2.4.3 x86 和 L4N 2.58.0。游戏更新后需复核客户端接口。

## 模型适配

当前插件支持 R6 的七个材质槽。新手模可以沿用这套命名和显示规则。普通手模需要制作相应的破损网格和材质。多个模型若使用相同路径，需共用同一套材质文件，避免 VPK 互相覆盖。

路径前缀为 `materials/models/survivors/survivor_producer/cc_fp6_gloves_`，以下各项加上 `.vmt` 后缀，顺序与日志中的七位数字一致。

| 序号 | 材质名后半段 | 显示状态 |
| --- | --- | --- |
| 1 | `torn_glove_stocking` | 破损 |
| 2 | `edge_glove_stocking` | 破损 |
| 3 | `backing_body` | 破损 |
| 4 | `intact_glove_stocking` | 完整 |
| 5 | `intact_furry` | 完整、破损 |
| 6 | `intact_inner` | 完整、破损 |
| 7 | `skin_milltina_body` | 裸手 |

每份材质需声明 `$cc_r6_visible`、`$cc_r6_seen` 和 `$alpha`。前者和透明度按完整档初始化，回读值初始化为 -1。绑定材质时，代理把显示值转换为 0 或 1，写入透明度，再把结果复制到回读变量。保留旧变量名是为了兼容 R6。材质路径见 [SourceViewmodel.h](L4NViewmodelDamage/SourceViewmodel.h)，阈值和显示规则见 [DamageState.h](L4NViewmodelDamage/DamageState.h)。

## 构建与验证

安装 Visual Studio 2022 的 MSVC x86 工具集，并准备 L4N 的 `bin/neko/plugins/l4n_plugin.h`。在仓库根目录运行以下命令，按本机情况修改游戏路径。

```powershell
$gameDir = 'D:\SteamLibrary\steamapps\common\Left 4 Dead 2'
.\L4NViewmodelDamage\Build.ps1 -GameDirectory $gameDir -Verify
```

产物位于 `L4NViewmodelDamage/obj/L4NViewmodelDamage.dll`。验证会比对本机游戏模块的哈希，模拟玩家状态变化，并在单独的测试进程中加载 DLL 验证定时器。实际渲染效果需进游戏确认。

## 日志

日志位于 DLL 同目录的 `L4NViewmodelDamage.log`。切换时若出现一次 `WRITE_MISMATCH`，可查看下一次采样是否恢复为 `PROXY_OK`。反馈问题时请附上游戏版本、触发步骤和当前启动后的相关日志。

## v0.6.0-test 预发行版

附件 `L4N-Viewmodel-Damage-v0.6.0-test-win32.zip` 的 SHA-256 为 `cd78ff879b8f52dd95e1f5e2180ce16a7d525762976c251db0d8753ec9e2e783`。
