# 工具索引

命令从仓库根目录执行。路径配置见 [PATHS.md](PATHS.md)，完整构建步骤见 [X64_PORT.md](../X64_PORT.md)。

| 用途 | 入口 |
|---|---|
| 模块 / 全量构建 | `build_x64.cmd`；工程后处理 `fix_x64_projects.ps1` |
| 专用模块构建 | `build_vjolt_x64.cmd`、`build_video_player_x64.cmd`、`build_vaudio_miles_x64.cmd`、`build_v8_x64.cmd` |
| 链接输入 / 适配库 | `build_zlib_x64.cmd`、`build_gcsdk_shims_x64.cmd`、`build_openssl_aes_stub_x64.cmd`、`gen_implib_from_dll.ps1` |
| 运行时空桩 | `build_runtime_stubs_x64.cmd`（phonon / SNS，当前仍需） |
| 检查输入 / 构建产物 | `check_x64_inputs.ps1`、`verify_build_x64.ps1` |
| 部署 / 启动 | `deploy_x64.ps1`、`run_csgo_windowed.cmd` |
| 运行库打包 | `make_x64_add_zip.py`；来源见 [x64_inputs.md](x64_inputs.md) |
| Legacy 安装 / 库存迁移 | `legacy_assets/prepare.ps1`、`legacy_assets/migrate_inventory.py`；使用官方 schema，自有资源存于 `extra-pak/csgo`，手动部署 |
| 通用 VPK / 文件系统诊断 | `vpk_extract.py`、`test_filesystem_mounts.ps1` |
| 离线库存 | `install_offline_inventory.ps1`、`offline_inventory_catalog.py`、`generate_offline_store_catalog.py`、`fix_offline_stattrak.py`、`fix_offline_graffiti_rarity.py` |
| 手动诊断 | `capture_window.ps1`、`capture_debug_output.ps1` |
| UI 事件注册 | `gen_uievent_shim.py` |

逆向分析使用本机 IDA / ida-pro-mcp，入口与配置见 [PATHS.md](PATHS.md#5-逆向工具)。

`csgo_legacy` 部署到 `E:/steam/steamapps/common/csgo legacy/`：先把旧官方程序移至 `E:/垃圾/`，数据包原样保留，再部署自编 x64 程序。库存先用 `migrate_inventory.py --dry-run` 检查、`--output` 生成隔离结果，备份后一次性迁至官方编号；不使用运行时 alias 或旧 schema/本地化覆盖层。步骤见 [extra-pak/README.md](../extra-pak/README.md)。

`verify_build_x64.ps1 -LegacyRoot <Legacy目录> -Dst <安装目录>` 只读验证官方数据与部署 SHA256。
`deploy_x64.ps1` 只部署自编二进制和预编译运行库；资产由用户从 `extra-pak/csgo` 手动复制到安装目录。
视频和音频实现说明分别见 [video_player](video_player/README.md)、[vaudio_miles](vaudio_miles/README.md)。
