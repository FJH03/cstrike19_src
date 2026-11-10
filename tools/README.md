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
| 资源 VPK 打包 / 部署 | `package_extra_assets.py`；真实文件系统验证 `test_extra_assets.ps1` |
| 离线库存 | `install_offline_inventory.ps1`、`offline_inventory_catalog.py`、`generate_offline_store_catalog.py`、`fix_offline_stattrak.py`、`fix_offline_graffiti_rarity.py` |
| 手动诊断 | `capture_window.ps1`、`capture_debug_output.ps1` |
| UI 事件注册 | `gen_uievent_shim.py` |

逆向分析使用本机 IDA / ida-pro-mcp，入口与配置见 [PATHS.md](PATHS.md#5-逆向工具)。
视频和音频实现说明分别见 [video_player](video_player/README.md)、[vaudio_miles](vaudio_miles/README.md)。
