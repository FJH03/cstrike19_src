# CS:GO 2023 Legacy 进度

## 当前状态（2026-11-20）

- x64 客户端和专服部署在 `E:\steam\steamapps\common\csgo legacy`，直接读取官方 1.38.8.1 数据。已验证 Legacy 菜单和 `de_dust2` 进图、第一/第三人称渲染。
- 正式离线库存已改用官方编号和探员槽 38，物品 ID、配装、属性及 StatTrak 计数保留。库存快照和迁移方法见 [extra-pak/README.md](extra-pak/README.md#离线库存)。
- 原版程序备份位于 `E:\csgo_legacy_binary_backup_20261111`，用于对照官方 2023 DLL。部署与检查见 [X64_PORT.md](X64_PORT.md#部署与冒烟)。

## 遗留问题

- Legacy 活动面板仍有 API 和本地化告警。Retakes 与新版盾牌缺少服务端玩法。DeepStats 目前读取本地缓存。
- 连续换图可能因“向服务器发送命令过多”断开，具体触发命令待确认。
- 连续换图后直接退出客户端仍可能异常终止。
- 物理引擎模块并未完全根据CSGO修复，有待继续完善，实体穿模仍然存在可能。
- 预编译 vpklib 的 VPK v1 内嵌正文读取有偏移问题。Legacy 官方包使用的 VPK v2 已通过挂载和读取回归。
- 非循环 WebM 播完后直接 Play 无法从头播放。Panorama 视频控件的“后退 15 秒”仍需修正。
- VPhysics-Jolt 的载具和存档行为待验证。
