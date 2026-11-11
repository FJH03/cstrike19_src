# extra-pak

`CSGO-2019-Libs-x64-add.zip`：x64 移植需要的**差集输入包**（在 2026-09-01 的
`CSGO-2019-Libs.zip` 之外新增、且无法由本仓库构建直接再生成的部分）。

`csgo_legacy` 分支的安装目录为 `E:/steam/steamapps/common/csgo legacy/`。原官方 DLL/EXE 移至 `E:/垃圾/` 后，部署自编 x64 程序到同一目录；官方数据、VPK 和 `code.pbin` 原样保留。

schema、VMT 清单、本地化、模型、材质、声音、UI 和 Shader 直接读取官方 2023 数据，不分发旧数据副本，不生成 alias 覆盖层。自有四件资源散装保存在 `extra-pak/csgo/`。Shader 说明见 [tools/SHADERS.md](../tools/SHADERS.md)。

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

`game/bin/x64/` 只放构建产物；预编译 DLL（steam_api64、offline_steam_x64、offline_inventory_x64、
MSYS2 pango/cairo 栈、FFmpeg 8.1 运行库）只存在于本 zip。自编的 `video.dll` /
`vaudio_miles.dll` 不进 zip，部署时由 `tools\deploy_x64.ps1` 从 `game\bin\x64\` 拷
（`$BuildOwned`），zip 只负责解包第三方运行库。

FFmpeg 8.1 来源：BtbN `ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip`（LGPL v3，
<https://github.com/BtbN/FFmpeg-Builds/releases>，sha256 开头 `210fc2bb`）。

## 恢复 / 同步

### 一次性库存迁移

```powershell
$legacy = 'E:\steam\steamapps\common\csgo legacy'
$source = 'E:\csgo_2019\userdata\13371337\730\local'
python -B tools\legacy_assets\migrate_inventory.py --source $source --schema "$legacy\csgo\scripts\items\items_game.txt" --dry-run
python -B tools\legacy_assets\migrate_inventory.py --source $source --schema "$legacy\csgo\scripts\items\items_game.txt" --output "$env:TEMP\csgo2019_work\canonical_inventory"
```

工具只读源存档，输出目录须为空。确认报告后，先备份正式存档到 `E:/垃圾/`，再把生成的三个存档文件放入 Legacy 安装目录的同账号 `userdata/<account>/730/local/`。

- 28 个旧自定义 paint kit 迁至官方编号；原音乐盒 1 迁至官方 70。
- 2931 个唯一物品 ID、原有 48 条装备及外观属性保留；两条独立 StatTrak 累计值 3/1 保留，账本引用和 CRC 同步更新。
- 角色使用官方槽 38，46 为未用服饰占位。仅旧隔离测试中的角色装备 46 迁至 38，其他槽号不变。
- 后续直接使用官方 schema；没有运行时 kit/slot 翻译。常规部署不覆盖 `userdata`。

### Legacy 与自有资源

安装目录的 `csgo/` 与 `platform/` 直接提供官方数据，搜索路径配置为本额外包的 `csgo/gameinfo.txt`，全部使用 `|gameinfo_path|` 相对路径。不再保存旧 `items_game.txt`、`vmtcache.txt` 和中英本地化副本。

资产由用户手动部署：从仓库 `extra-pak/csgo/` 按相对路径复制到安装目录的 `csgo/`。部署脚本只处理二进制和预编译运行库，不复制资产。这四件自有文件为：

- `resource/csgo2019_killfeed_events.res`
- `materials/panorama/images/hud/deathnotice/inair.svg`
- `scripts/game_sounds_csgo2019.txt`
- `sound/csgo2019/items/flashlight1.wav`

`tools/verify_build_x64.ps1 -LegacyRoot $legacy -Dst $legacy` 检查官方数据可读性、构建产物、运行库及四件散装文件，并核对部署 SHA256。通用 VPK 提取保留 `tools/vpk_extract.py`，文件系统挂载回归保留 `tools/test_filesystem_mounts.ps1`。

### 运行库

```powershell
# 改过 v8 / video / 导入库等树内输入后，重新打这个包
#（预编译 DLL 不依赖树，打包时直接从现有 zip 里保留，只更新 manifest）：
python tools\make_x64_add_zip.py        # Python 路径见 tools\PATHS.md

# 首次加入或更新离线运行库，从本地目录导入两件 DLL
python tools\make_x64_add_zip.py --offline-runtime-dir "E:\steam\steamapps\common\csgo legacy\bin\x64"

# 运行库统一从 ZIP 部署到安装目录，不解包进 game/
powershell -NoProfile -File tools\deploy_x64.ps1 -Dst "E:\steam\steamapps\common\csgo legacy"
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

- 安装目录 `csgo/gameinfo.txt`：直接使用当前目录的 Legacy 数据及自有散装资源。
- `csgo/cfg/offline_inventory_unusual_loot_lists.txt`：离线开箱的稀有奖池；随附 `LICENSE.csgo_gc.txt` 保留第三方许可。
- 自有散装资源优先，服务器资源写入 `csgo/download`，搜索优先级最低。官方数据包保持原样。
- 已覆盖 VPK v2；预编译 vpklib 的旧 VPK v1 内嵌正文读取存在偏移问题，未改该库。挂载回归入口：`tools/test_filesystem_mounts.ps1`。

## 手电筒音效

- `csgo/scripts/game_sounds_csgo2019.txt`：由声音系统额外加载并预缓存，补充开关事件，保留官方声音清单。
- `csgo/sound/csgo2019/items/flashlight1.wav`：本地 CS 起源 `cstrike_pak` 中的原版 `sound/items/flashlight1.wav`（2504 字节）；开关共用，沿用起源的声道、音量和衰减。

## Killfeed

- 客户端、服务端配套更新；`csgo/resource/csgo2019_killfeed_events.res` 扩展死亡事件，不替换原事件包。
- `inair.svg`（空中击杀）与其他击杀图标共用 `materials/panorama/images/hud/deathnotice/`；无镜、穿烟、盲杀和闪光助攻直接使用 Legacy 官方图标。
- 空中击杀按 CSSO 判定：枪械击杀且击杀者在生成死亡通知时未落地，可与无镜、爆头等标记同时显示。
- 空中击杀图标来自用户提供的本地 CSMOS VPK；不修改官方 `code.pbin` 或 VPK。

## 离线贴纸

- 已加入 16 款 Legacy 闪耀（Glitter）贴纸：蓝钻、毁灭吧、飘雪、溜光大道艺人及 12 款巴黎 2023 战队贴纸。原 kit ID 保留；材质、图标和 Shader 直接使用 Legacy 资源，配套自编 `stdshader_dx9.dll`。库存快照每款 10 张。
- `userdata/13371337/730/local/stub_items.txt`：来自正式目录的库存快照，纳入版本管理；需要恢复时复制到安装目录相同路径，常规 DLL 部署不覆盖存档。
- 库存支持贴纸预览、选择位置、应用及刮除；默认武器贴纸后生成可保存的库存物品，重新启动仍保留。
- 控制台 `csgo2019_inventory_grant 1209 <贴纸 kit ID>` 发放贴纸，例如 `csgo2019_inventory_grant 1209 1`。应用会消耗一张贴纸，最后一次刮除需确认。
- 客户端和服务器需配套更新；局内新购买或重生获得的武器同步贴纸，已持有的武器保留原快照。

## 离线库存扩展

- 旧 paint kit `12000–12027` 经一次性迁移后使用对应官方编号；24 款珠光枪皮的属性和材质直接读取 Legacy。
- 原版库存菜单接入改名/清名、StatTrak 互换、喷漆拆封与次数保存、删除及删除中断恢复。客户端与服务端需配套更新。
- 支持本地 schema/奖池已有的音乐盒箱、涂鸦箱、徽章胶囊和纪念包；开箱/汰换随机图案模板会保存，沿用本地奖励规则。
- StatTrak 支持离线 BOT 击杀和音乐盒 MVP 累计；这两项属于离线扩展。商店价格仅展示，购买直接发放本地物品，不发生真实扣款。
- 库存快照保留 `stub_items.txt` 和 `csgo2019_inventory_attributes.vdf`，后者保存喷漆颜色等外观元数据；现有 203 类喷漆，各 50 次使用，稀有度按图案 schema 区分。自动计数 `csgo2019_stattrak_counts.dat*` 不入库，手动图案配置仍在 `csgo/cfg/offline_inventory_patterns.txt`。

## 真人头像

- 大厅控制台输入 `csgo2019_avatar` 选择本地 PNG/JPG/BMP；也可输入 `csgo2019_avatar "D:/Pictures/avatar.png"`，局内指定路径可立即换图。支持 8 MiB 以内、边长不超过 4096 的图片，统一缩放为 64×64。
- `csgo2019_avatar default` 恢复默认头像，`steam` 恢复离线 Steam DLL 的头像来源，`reload` 重读当前图片。路径保存在客户端 `cl_avatarfile` 配置中。
- 服务器默认 `sv_reliableavatardata 1`，只同步真人头像，BOT 保留默认图；相同离线 SteamID 的玩家也各自显示。客户端和服务器需配套更新自编引擎及客户端模块。
- 手动诊断：`csgo2019_avatar_status` 检查传输与图片 CRC，`csgo2019_avatar_ui_status` 检查玩家显示绑定。
