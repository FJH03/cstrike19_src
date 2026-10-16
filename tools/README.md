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
| 离线库存 | `install_offline_inventory.ps1`、`offline_inventory_catalog.py`、`fix_offline_stattrak.py` |
| 库存交易回归 | `check_inventory_transactions.cmd`（VS2015，临时目录编译并清理） |
| 开箱稀有池 | `data/offline_inventory_unusual_loot_lists.txt`（本地 GC 参考，12 个 2019 兼容池；部署到 `csgo/cfg`，随附许可证） |
| 手动诊断 | `capture_window.ps1`、`capture_debug_output.ps1` |
| UI 事件注册 | `gen_uievent_shim.py` |

逆向分析使用本机 REA / ida-pro-mcp，入口与配置见 [PATHS.md](PATHS.md#5-逆向工具)。
视频和音频实现说明分别见 [video_player](video_player/README.md)、[vaudio_miles](vaudio_miles/README.md)。

库存实机诊断：`csgo_inventory_smoke status`；`key-menu <钥匙ID> <箱ID>` 走原钥匙右键菜单和选箱列表，检查参数后停在解锁前，`key-open-ui` 同参数并点击原解锁按钮；`open-ui <箱ID> [钥匙ID]` 直接进入原开箱窗口，`open` 直接调用绑定；`craft <10个材料ID>`、`ack <奖励ID>` 走 Panorama API。消耗测试只在临时安装/库存运行，启动设置副本 `VPROJECT` 并加 `-allowmultiple`。奖励使用本地规则；贴纸、音乐盒、纪念包和缺失/不合法奖池会在消耗前拒绝，刀 StatTrak 与随机 seed 仍受外部运行库限制。

`status` 同时报告奖励检视 / 领取弹窗的实际物品、可见状态及未领取数量；开箱后的新物品卡片由 `continue-ui` 点击原“继续”按钮领取，`preview-ui <物品ID>` 走原检视入口，`close-ui` 用于关闭当前弹窗、结束隔离测试。

`new-items-ui` 只进入原库存页，由原脚本扫描是否有新物品；新进程的首条诊断可用 `key-open-ui-quiet <钥匙ID> <箱ID>` 跑相同开箱入口而不注册事件观察器。`csgo_inventory_popup_trace 1` 记录原生弹窗创建 / 关闭对象及上下文，默认 `0`。

`wear <物品ID> [比较物品ID]` 只读输出真实磨损、外观等级及检视证书；提供两个 ID 时额外检查原生磨损比较和反向比较，不消耗物品。

`csgo2019_inventory_craft_check <10 个物品 ID>` 同时检查界面配方与提交校验，不提交或消耗；失败日志记录具体分支、材料 ID 及属性。离线枪皮 SO 的稀有度按本地 schema 校正；旧库存磨损只要求有限且在 0–1，奖励磨损仍映射到目标涂装范围。清单生成器继承默认涂装的磨损范围，不回写已有物品。

指定模板：客户端启动时读取 `csgo/cfg/offline_inventory_patterns.txt`，根节点为 `offline_inventory_patterns`，子节点名为物品 ID，字段为 `account`、`definition`、`paint`、`seed`（0–1000）。只有账号、ID、定义和涂装全部匹配才应用；每次库存更新重新应用，修改配置后重启游戏。闭源运行库的库存文件仍不保存模板。
