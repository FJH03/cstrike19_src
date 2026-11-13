# Legacy 资源与运行库

## 手动部署资源

把 `extra-pak/csgo/` 下的文件按相对路径复制到 Legacy 安装目录的 `csgo/`。

- `gameinfo.txt`。以 `|gameinfo_path|` 为基准挂载官方资源，`custom/*` 优先，`download` 最后。
- `cfg/offline_inventory_unusual_loot_lists.txt` 及 `cfg/LICENSE.csgo_gc.txt`。离线开箱稀有奖池及其许可。
- `resource/csgo2019_killfeed_events.res` 和 `materials/panorama/images/hud/deathnotice/inair.svg`。击杀提示事件和空中击杀图标，图标来自本地 CSMOS。
- `scripts/game_sounds_csgo2019.txt` 和 `sound/csgo2019/items/flashlight1.wav`。手电筒开关音效，声音来自本地《反恐精英：起源》。

Schema、VMT 清单、本地化和 Shader 直接读取官方 2023 Legacy 资源。部署命令和校验见 [X64_PORT.md](../X64_PORT.md#部署与冒烟)。

## 运行库

`CSGO-2019-Libs-x64-add.zip` 补充本地基础库包，包含 `src/` 构建输入、V8 三件套的恢复副本及预编译运行库。`deploy_x64.ps1` 将 ZIP 中的 FFmpeg、pango/cairo、`steam_api64.dll` 和 Goldy 的 `offline_steam_x64.dll`、`offline_inventory_x64.dll` 解到安装目录的 `bin/x64`。V8、`video.dll` 和 `vaudio_miles.dll` 从 `game/bin/x64` 部署。

重打包用 `python tools\make_x64_add_zip.py`，默认保留 ZIP 内的预编译运行库。更新两件离线 DLL 用 `--offline-runtime-dir <本地 DLL 目录>`，首次导入 FFmpeg 运行库用 `X64_FFMPEG_DLL_DIR` 指向本地解包的 `bin`。库来源见 [tools/x64_inputs.md](../tools/x64_inputs.md)。

## 离线库存

发放物品使用官方 def 和 kit，探员槽为 38。控制台用 `csgo2019_inventory_grant <def> <kit> 0.01 1` 发 StatTrak 枪皮，用 `csgo2019_inventory_grant 1209 <kit>` 发贴纸。

`tools/legacy_assets/prepare.ps1` 调用 `tools/offline_inventory_catalog.py`，从官方 `items_game.txt` 生成 `csgo/cfg/offline_inventory_catalog.json`。

`extra-pak/userdata/` 保存 `stub_items.txt` 和外观属性快照，可按同账号路径手动恢复。常规二进制部署保留现有库存。

仅在迁入仍使用旧编号的存档时运行以下命令。

```powershell
$legacy = 'E:\steam\steamapps\common\csgo legacy'
$source = 'E:\csgo_2019\userdata\13371337\730\local'
$schema = Join-Path $legacy 'csgo\scripts\items\items_game.txt'
$converted = Join-Path $env:TEMP 'csgo2019_work\canonical_inventory'
python -B tools\legacy_assets\migrate_inventory.py --source $source --schema $schema --dry-run
python -B tools\legacy_assets\migrate_inventory.py --source $source --schema $schema --output $converted
```

迁移工具只读源档，`$converted` 须为新的或空的隔离目录。确认报告并备份目标原档后，将输出的 `stub_items.txt` 和随附的属性、StatTrak 账本复制到 Legacy 的 `userdata/<account>/730/local/`。

## 真人头像

控制台用 `csgo2019_avatar` 选择本地图片，也可传 PNG/JPG/BMP 路径。`default` 恢复默认头像，`steam` 切回离线 Steam 头像，`reload` 重读图片。查看状态用 `csgo2019_avatar_status` 或 `csgo2019_avatar_ui_status`。
