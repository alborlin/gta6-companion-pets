# Companion Pets（伙伴宠物）

[English](README.md) · [Türkçe](README.tr.md) · **简体中文**

**v1.0.0** — 面向 **Larp / Larp-Ayran**（Scarlett `1.0.2.1`）的 GTA VI Chop 风格狗/猫伙伴模组。将 `companion-pets.dll` 放入 Larp 的 `mods\` 目录即可。

> 旧的 VISE/Luau 实验在 PR #1，与本 DLL 无关。

## 功能

- 领养**狗**或**猫**（Scarlett 品种表）
- 跟随、坐下/等待、过来、攻击（可选）、解除、喂食、抚摸
- **抱起**小型宠物（小键盘 8）；大型犬会提示“太大”
- **载具乘客**：玩家上车后宠物进入空闲座位；失败时 warp
- 超过 `TeleportDistance`（默认 50 米）时**传送到身边**
- F6 **完整菜单**（关闭时隐藏）；关闭时角落有小型 **HUD**
- 土耳其语 / 英语界面（`Tab`）；UTF-8 `DrawTextW`
- 安全启动（DllMain 仅 `CreateThread`，等待 Scarlett 标题）

## 运行要求

| 项目 | 说明 |
| :--- | :--- |
| 加载器 | **Larp-Ayran** / Larp（`mods\` LoadLibrary） |
| 游戏 | GTA VI **Scarlett 1.0.2.1** |
| 系统 | Windows x64 |

## 安装

1. 从 [Releases](https://github.com/kadiratesdev/gta6-companion-pets/releases) 下载 `companion-pets.dll`。
2. 复制到（**不要**替换 `winmm.dll`）：

   `%LOCALAPPDATA%\Larp-Ayran\mods\`
3. 首次运行会在同目录生成 `companion-pets.ini`。
4. 存档：`mods\companion-pets\pets.json` · 日志：`companion-pets.log`

## 按键

| 操作 | 按键 |
| :--- | :--- |
| 开关菜单 | `F6`（Esc 关闭） |
| 召唤 / 解散 | `F8` |
| 跟随 / 坐下 / 过来 / 攻击 / 解除 / 喂食 / 抚摸 | 小键盘 `1–7` |
| 抱起 / 放下 | 小键盘 `8` |
| 语言 TR ↔ EN | `Tab` |

菜单**关闭**时只显示半透明小 HUD（`ShowHud=0` 可完全关闭）。短提示会在 HUD 上闪过后消失。

## `companion-pets.ini`

| 选项 | 默认 | 含义 |
| :--- | :--- | :--- |
| `Disable` | `0` | `1` = 完全禁用 |
| `SafeMode` | `0` | `1` = 仅探测/写日志，不挂钩 |
| `BootDelay` | `20` | 附加后等待标题的秒数 |
| `ImageWait` | `600` | 等待 `larp-image-*` 的最长时间 |
| `TitleSettle` | `15` | 标题出现后再等待的秒数 |
| `TeleportDistance` | `50` | 超过该距离（米）则传送 |
| `ShowHud` | `1` | `0` = 隐藏角落 HUD |

建议首次使用 `SafeMode=1` 并查看日志。

## 故障排除

查看 DLL 旁的 `companion-pets.log`。生成与载具相关日志前缀为 `spawn`、`veh`。

## 从源码编译

```bat
cmake -S dll -B build -A x64
cmake --build build --config Release
```

## 免责声明

非官方粉丝项目，与 Rockstar、Take-Two、Larp 无关。使用风险自负。

## 许可

MIT — 见 [LICENSE](LICENSE)。第三方说明：[NOTICE.md](NOTICE.md)。
