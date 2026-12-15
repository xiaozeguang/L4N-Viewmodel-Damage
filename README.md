# L4N Viewmodel Damage

Left 4 Dead 2 的 L4N 客户端插件，适用于 Windows x86。插件读取本地玩家的实血和倒地状态，实现所有测试的情况手模均不会不跟随玩家血量变化。无需在服务端安装。

## 安装

1. 退出游戏。
2. 把插件 ZIP 里的 `bin` 合并到游戏根目录。确认插件位于 `Left 4 Dead 2/bin/neko/plugins/L4NViewmodelDamage.dll`。
3. 启用兼容的手模 VPK 并重启游戏。

退出游戏后移走新 DLL 即可卸载。若要恢复旧版，再放回旧 DLL。

## 工作方式

| 本地玩家状态 | 手套 |
| --- | --- |
| 实血至少 70 | 完整 |
| 实血 51 至 69 | 破损 |
| 实血不超过 50 或已倒地 | 裸手 |

数字仅仅用来举例。临时血不计入判定。插件只处理本地玩家，未适配分屏或旁观目标。测试版本为 `0.6.0-test`。开发环境为 L4D2 2.2.4.3 x86 和 L4N 2.58.0。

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
