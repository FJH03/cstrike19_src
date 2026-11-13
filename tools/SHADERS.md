# Legacy Shader

运行时使用官方 2023 Legacy 1.38.8.1 的 VCS 和纹理，配套自编 `stdshader_dx9.dll`。SM3 的 Phong 及 WeaponDecal 直接读取 `platform/platform_pak01_dir.vpk` 中的 `phong_ps30.vcs`、`weapondecal_vs30.vcs` 和 `weapondecal_ps30.vcs`。

- 珠光取官方 schema 的 `pearlescent`，经合成材质的 `$pearlescent` 传给 `c42.w`。零值保留原色，第一/第三人称使用同一参数链。
- 闪耀贴纸使用 SM3 的 WeaponDecal style 6。第一人称优先取 `$viewmodelglitterscale`。SM2b 显示普通纸质贴纸，且无珠光。
- 保留官方 WeaponDecal VCS 和现有 PS30 组合头。树内 WeaponDecal HLSL 仍是 2019 版本。

## 珠光预览

持有带皮肤的武器，在控制台用 `csgo2019_pearlescent` 查询，用 `csgo2019_pearlescent 120` 临时设置，`0` 关闭，`reset` 恢复默认。值支持负数和小数，材质重建后恢复 schema 原值。预览只影响内存中的合成材质。

## Shader 工具

```bat
python tools\build_shaders.py white_ps2x.fxc csgo2019_control_ps30 --no-publish
python tools\build_shaders.py --rebuild-tool
```

通用构建需指定源码和输出名。默认将 VCS 和 INC 分别生成到 `game/platform/shaders/fxc` 和 `src/materialsystem/stdshaders/fxctmp9`，`--no-publish` 仅生成到 `%TEMP%/csgo2019_work/shader_toolchain`。部署由用户手动处理。

用 `python tools\shader_vcs.py <vcs> --verify` 验证 VCS，或加 `--disassemble --static <id> --dynamic <id>` 查看指定组合。
