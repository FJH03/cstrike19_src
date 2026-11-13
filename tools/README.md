# 工具索引

从仓库根目录执行。路径见 [PATHS.md](PATHS.md)，构建、部署与冒烟见 [X64_PORT.md](../X64_PORT.md)。

| 用途 | 入口 |
|---|---|
| x64 构建、VPC 后处理 | `build_x64.cmd`、`fix_x64_projects.ps1` |
| 独立模块 | `build_vjolt_x64.cmd`、`build_v8_x64.cmd`、`build_video_player_x64.cmd`、`build_vaudio_miles_x64.cmd`、`build_runtime_stubs_x64.cmd` |
| 链接输入 | `build_zlib_x64.cmd`、`build_gcsdk_shims_x64.cmd`、`build_openssl_aes_stub_x64.cmd`、`gen_implib_from_dll.ps1` |
| 输入与产物检查 | `check_x64_inputs.ps1`、`verify_build_x64.ps1`。 [输入库清单](x64_inputs.md) |
| 部署与启动 | `deploy_x64.ps1 -Dst <Legacy 安装目录>`、`run_csgo_windowed.cmd "<Legacy 安装目录>"` |
| 运行库 ZIP | `make_x64_add_zip.py`、`install_offline_inventory.ps1 -Dst <Legacy 安装目录>` |
| Legacy 测试目录与库存 | `legacy_assets/prepare.ps1`、`legacy_assets/migrate_inventory.py`、`offline_inventory_catalog.py`、`generate_offline_store_catalog.py`。 [资源与库存说明](../extra-pak/README.md) |
| 文件系统 | `vpk_extract.py`、`test_filesystem_mounts.ps1` |
| Shader | `build_shaders.py`、`shader_vcs.py`。 [Shader 说明](SHADERS.md) |
| 手动诊断 | `capture_window.ps1`、`capture_debug_output.ps1` |
| UI 事件注册 | `gen_uievent_shim.py` |

自编模块说明见 [video.dll](video_player/README.md) 和 [vaudio_miles.dll](vaudio_miles/README.md)。
