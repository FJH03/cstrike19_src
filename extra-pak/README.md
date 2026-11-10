# extra-pak

`CSGO-2019-Libs-x64-add.zip`：x64 移植需要的**差集输入包**（在 2026-09-01 的
`CSGO-2019-Libs.zip` 之外新增、且无法由本仓库构建直接再生成的部分）。

`vpk/` 保存新增游戏资产；`csgo/` 保留散装的 `gameinfo.txt`、`scripts/items/items_game.txt`、`resource/vmtcache.txt`、中英本地化与 `cfg/`，也作为新增/修改资产的暂存入口。
`CSGO-2019-Shaders.zip.001/.002` 保存官方 Legacy 珠光与闪耀 Shader；两卷放在同一目录，从 `.001` 解压到安装根目录。需配套本仓库 `stdshader_dx9.dll`，见 `tools/SHADERS.md`。

## 内容

- `game/bin/x64/`：v8 三件套、FFmpeg 8.1 x64 运行库
  （`avcodec-62` / `avformat-62` / `avutil-60` / `swscale-9` / `swresample-6`，
  `video.dll` / `vaudio_miles.dll` 的运行依赖）、`steam_api64.dll`、
  **`offline_steam_x64.dll` / `offline_inventory_x64.dll`**（Goldy 的离线 Steam/GC 后端与库存命令桥，均为外部闭源运行库；命令桥由客户端适配层加载）、
  MSYS2 pango/cairo 运行时栈（`lib*.dll` + `cairo.dll` + `zlib1.dll`）
- `src/lib/`：pcre / jpeglib / bzip2、`video64.lib`、pango/fontconfig 导入库、
  `libeay32.lib`（AES stub）、`gcsdk_shims.lib`、steam_api 导入库、v8 导入库
- `x64-add-manifest.txt`：包内每个文件的 md5 + 大小 + 路径

## 唯一副本（2026-10-06 起）

`game\` 树只放构建产物：`game/bin/x64/` 的预编译 DLL（steam_api64、offline_steam_x64、offline_inventory_x64、
MSYS2 pango/cairo 栈、FFmpeg 8.1 运行库）只存在于本 zip。自编的 `video.dll` /
`vaudio_miles.dll` 不进 zip，部署时由 `tools\deploy_x64.ps1` 从 `game\bin\x64\` 拷
（`$BuildOwned`），zip 只负责解包第三方运行库。

FFmpeg 8.1 来源：BtbN `ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip`（LGPL v3，
<https://github.com/BtbN/FFmpeg-Builds/releases>，sha256 开头 `210fc2bb`）。

## 恢复 / 同步

### 新增资产 VPK

```powershell
# vpk 已加入 csgo_partner；单独构建工具
tools\build_x64.cmd src\utils\vpk\vpk_win64.vcxproj

# 重打独立资源包，并部署到两个目录
python -B tools\package_extra_assets.py --prune-source --deploy E:\csgo_2019 --deploy E:\csgo-2019-win64

# 验证真实文件系统挂载和包内全部资源读取（不启动客户端）
powershell -NoProfile -File tools\test_extra_assets.ps1
```

- `vpk/csgo2019_extra_dir.vpk` 是索引，`csgo2019_extra_000.vpk` 等是数据卷，必须一起管理和部署。目标卷大小 64 MiB，打包后强制检查每件低于 100 MiB，可用普通 Git；VPK 不压缩数据。
- `csgo/gameinfo.txt` 显式挂载 `csgo2019_extra.vpk`，优先级为 custom → 新增资产包 → 官方包/主目录 → download。
- 重打包从现有 VPK 读取旧资产，再合并 `csgo/` 中新增/修改的文件；`--prune-source` 校验后移除这些已入包的仓库散装副本。安装目录也只移除哈希完全一致的重复散装文件；库存、配装和个人配置保留。官方 `pak01_*.vpk` / `code.pbin` 不改。
- `gameinfo.txt`、`cfg/`、`items_game.txt`、`vmtcache.txt`、中英本地化和 Shader 保持散装。两份可编辑配置沿用 Legacy 的目录布局；Panorama 使用跨目录本地化路径；Shader 仍由现有 ZIP 分卷恢复。
- 部署不生成库存 catalog；需要批量导入时手动运行 `offline_inventory_catalog.py --schema extra-pak/csgo/scripts/items/items_game.txt --catalog <输出路径>`。

schema 直接编辑 `csgo/scripts/items/items_game.txt`，材质清单直接编辑 `csgo/resource/vmtcache.txt`。修改包内资源时先提取，编辑后重打包：

```powershell
python -B tools\vpk_extract.py extra-pak\vpk\csgo2019_extra_dir.vpk extract materials/models/weapons/customization/paints/custom/workshop/ak47_nightwish.vtf extra-pak\csgo
```

### 运行库

```powershell
# 改过 v8 / video / 导入库等树内输入后，重新打这个包
#（预编译 DLL 不依赖树，打包时直接从现有 zip 里保留，只更新 manifest）：
python tools\make_x64_add_zip.py        # Python 路径见 tools\PATHS.md

# 首次加入或更新离线运行库，从本地目录导入两件 DLL
python tools\make_x64_add_zip.py --offline-runtime-dir E:\csgo_2019\bin\x64

# 运行库统一从 ZIP 部署到安装目录，不解包进 game/
powershell -NoProfile -File tools\deploy_x64.ps1 -Dst E:\csgo_2019
```

干净仓库恢复构建输入时只提取 ZIP 的 `src/` 条目；不要整包解到仓库根。
只需安装两件离线 DLL 可运行 `tools\install_offline_inventory.ps1`（默认读取本 ZIP）。
离线 Steam DLL 已去掉伪造 StatTrak 初始计数，补丁记录见 `tools\fix_offline_stattrak.py`。
另补涂鸦按图案稀有度读档，避免装备后整库降为 1；支持当前 schema 的 205 款，补丁见 `tools\fix_offline_graffiti_rarity.py`（先应用 StatTrak 补丁）。ZIP、正式及发行目录已同步。

FFmpeg 运行库首次入包要加环境变量（之后从 zip 保留）：

```powershell
$env:X64_FFMPEG_DLL_DIR = '<BtbN 解包目录>\bin'
python tools\make_x64_add_zip.py
```

每个文件的来源与重建方式见 `tools/x64_inputs.md`（B/C 类）。

## 游戏搜索路径配置（2026-10-15）

- `csgo/gameinfo.txt`：与当前自编引擎/文件系统配套，部署到安装目录 `csgo/gameinfo.txt`。
- `csgo/cfg/offline_inventory_unusual_loot_lists.txt`：离线开箱的稀有奖池；随附 `LICENSE.csgo_gc.txt` 保留第三方许可。
- Mod 放 `csgo/custom/<名称>/materials、models、sound…` 或 `csgo/custom/<名称>.vpk`；启动时按名称升序挂载，先匹配的优先。服务器资源写入 `csgo/download`，搜索优先级最低。
- 已覆盖 VPK v2；预编译 vpklib 的旧 VPK v1 内嵌正文读取存在偏移问题，未改该库。挂载回归入口：`tools/test_filesystem_mounts.ps1`。

## 手电筒音效

- `csgo/scripts/game_sounds_csgo2019.txt`：由声音系统额外加载并预缓存，补充开关事件，保留官方声音清单。
- `csgo/sound/csgo2019/items/flashlight1.wav`：本地 CS 起源 `cstrike_pak` 中的原版 `sound/items/flashlight1.wav`（2504 字节）；开关共用，沿用起源的声道、音量和衰减。

## Killfeed

- 客户端、服务端配套更新；`csgo/resource/csgo2019_killfeed_events.res` 扩展死亡事件，不替换原事件包。
- 新图标放在 `csgo/materials/panorama/images/icons/csgo2019_killfeed/`：`noscope.svg`（无镜）、`smoke_kill.svg`（穿烟）、`blind_kill.svg`（盲杀）、`flashbang_assist.svg`（闪光助攻）、`inair.svg`（空中击杀）。
- 空中击杀按 CSSO 判定：枪械击杀且击杀者在生成死亡通知时未落地，可与无镜、爆头等标记同时显示。
- 这些 SVG 从用户提供的本地 CSMOS VPK 复制，随新增资产 VPK 提供，不修改官方 `code.pbin` 或 VPK。

## 离线贴纸

- 已加入 16 款 Legacy 闪耀（Glitter）贴纸：蓝钻、毁灭吧、飘雪、溜光大道艺人及 12 款巴黎 2023 战队贴纸。原 kit ID 保留；材质、依赖贴图和大小图标随 `csgo/` 同步，需配套 Shader 分卷包和自编 `stdshader_dx9.dll`。库存快照每款 10 张。
- `userdata/13371337/730/local/stub_items.txt`：来自正式目录的库存快照，纳入版本管理；需要恢复时复制到安装目录相同路径，常规 DLL 部署不覆盖存档。
- 库存支持贴纸预览、选择位置、应用及刮除；默认武器贴纸后生成可保存的库存物品，重新启动仍保留。
- 控制台 `csgo2019_inventory_grant 1209 <贴纸 kit ID>` 发放贴纸，例如 `csgo2019_inventory_grant 1209 1`。应用会消耗一张贴纸，最后一次刮除需确认。
- 客户端和服务器需配套更新；局内新购买或重生获得的武器同步贴纸，已持有的武器保留原快照。

## 离线库存扩展

- 已搬入 Legacy 全部 24 款非零珠光枪皮，paint kit `12004–12027`；原始正负珠光值、法线与本地化保留。库存快照包含已发放物品，合集皮肤为普通版，有官方 StatTrak 的使用 StatTrak。
- 原版库存菜单接入改名/清名、StatTrak 互换、喷漆拆封与次数保存、删除及删除中断恢复。客户端与服务端需配套更新。
- 支持本地 schema/奖池已有的音乐盒箱、涂鸦箱、徽章胶囊和纪念包；开箱/汰换随机图案模板会保存，沿用本地奖励规则。
- StatTrak 支持离线 BOT 击杀和音乐盒 MVP 累计；这两项属于离线扩展。商店价格仅展示，购买直接发放本地物品，不发生真实扣款。
- 库存快照保留 `stub_items.txt` 和 `csgo2019_inventory_attributes.vdf`，后者保存喷漆颜色等外观元数据；现有 203 类喷漆，各 50 次使用，稀有度按图案 schema 区分。自动计数 `csgo2019_stattrak_counts.dat*` 不入库，手动图案配置仍在 `csgo/cfg/offline_inventory_patterns.txt`。

## 真人头像

- 大厅控制台输入 `csgo2019_avatar` 选择本地 PNG/JPG/BMP；也可输入 `csgo2019_avatar "D:/Pictures/avatar.png"`，局内指定路径可立即换图。支持 8 MiB 以内、边长不超过 4096 的图片，统一缩放为 64×64。
- `csgo2019_avatar default` 恢复默认头像，`steam` 恢复离线 Steam DLL 的头像来源，`reload` 重读当前图片。路径保存在客户端 `cl_avatarfile` 配置中。
- 服务器默认 `sv_reliableavatardata 1`，只同步真人头像，BOT 保留默认图；相同离线 SteamID 的玩家也各自显示。客户端和服务器需配套更新自编引擎及客户端模块。
- 手动诊断：`csgo2019_avatar_status` 检查传输与图片 CRC，`csgo2019_avatar_ui_status` 检查玩家显示绑定。
