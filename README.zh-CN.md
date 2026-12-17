# Companion Pets（伙伴宠物）

[English](README.md) · [Türkçe](README.tr.md) · **简体中文**

> **这是一个分支版本**（v1.2.0，“K9”）。以下内容介绍的是原版 v1.0.4；新功能请参阅[英文 README](README.md)。

**v1.0.4** — GTA VI 的 Chop 风格狗/猫/**鳄鱼**伙伴模组。适用于 **larp、vodka 以及其他从 `mods\` 文件夹加载 DLL 的版本**（Scarlett `1.0.2.1` 标题）。将 `companion-pets.dll`（以及 `companion-pets.ini`）放入你所用版本的 `mods\` 目录即可。

## 功能

- 领养**狗**、**猫**或**鳄鱼**（Scarlett 品种表）
- 跟随、坐下/等待、过来、攻击（可选，致命 DPS）、解除、喂食、抚摸
- **抱起**任意体型宠物（小键盘 8）；大型犬/鳄鱼使用更大附着偏移
- **载具乘客**：舱内 hitch + `VehSeatOffset*`；鳄鱼不进入载具，改为传送跟随
- 超过 `TeleportDistance`（默认 50 米）时**传送到身边**
- F6 **完整菜单**（关闭时隐藏）；关闭时角落有小型 **HUD**
- 土耳其语 / 英语界面（F6 菜单语言行；偏好会保存）；UTF-8 `DrawTextW`
- 安全启动（DllMain 仅 `CreateThread`，等待 Scarlett 标题）

## 运行要求

| 项目 | 说明 |
| :--- | :--- |
| 加载器 | **larp**、**vodka** 或任何从 `mods\` 文件夹加载 DLL 的 GTA VI 版本（普通 `LoadLibrary`） |
| 游戏 | GTA VI **Scarlett 1.0.2.1** |
| 系统 | Windows x64 |

## 安装

1. 从 [Releases](https://github.com/kadiratesdev/gta6-companion-pets/releases) 下载 `companion-pets.dll`。
2. 将 `companion-pets.dll`（如有 `companion-pets.ini` 也一并放入）复制到**你所用版本的 `mods\` 文件夹**，与其他模组放在一起（**不要**替换 `winmm.dll`）。示例：

   - larp / Larp-Ayran：`%LOCALAPPDATA%\Larp-Ayran\mods\`
   - vodka：你的 vodka 安装目录下的 `mods\` 文件夹
   - 其他版本：该版本加载 `.dll` 的目录
3. 首次运行会在同目录生成 `companion-pets.ini`。
4. 存档：`mods\companion-pets\pets.json` · 日志：`companion-pets.log`

## 按键

| 操作 | 按键 |
| :--- | :--- |
| 开关菜单 | `F6`（Esc 关闭；唯一 F 键） |
| 召唤 / 解散 | 小键盘 `0` |
| 跟随 / 坐下 / 过来 / 攻击 / 玩耍（飞盘） / 喂食 / 抚摸 | 小键盘 `1–7` |
| 解除 | 鼠标 `4` |
| 抱起 / 放下 | 小键盘 `8` |
| 语言 TR ↔ EN | F6 菜单 → 语言行（写入 `pets.json`） |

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

查看 DLL 旁的 `companion-pets.log`。生成与载具相关日志前缀为 `spawn`、`veh`。与其他模组（如 worldsmith）同载时卡住已在 1.0.1 修复。

### 杀毒软件误报

部分杀毒会把读取按键状态的模组标成“键盘记录”。本 DLL **无网络**、**不记录按键**；仅在游戏窗口位于前台时轮询少量热键（F6/小键盘0–8/方向键）。源码公开于 GitHub，见 `dll/src/input.cpp`。

## 从源码编译

```bat
cmake -S dll -B build -A x64
cmake --build build --config Release
```

## 免责声明

非官方粉丝项目，与 Rockstar、Take-Two、Larp 无关。使用风险自负。

## 许可

MIT — 见 [LICENSE](LICENSE)。第三方说明：[NOTICE.md](NOTICE.md)。
