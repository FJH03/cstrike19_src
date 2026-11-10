# 珠光与闪耀 Shader

## 默认：复用本地官方 Legacy VCS

将 `extra-pak/CSGO-2019-Shaders.zip.001` 与 `.002` 放在同一目录，用 7-Zip 等工具打开 `.001`，手动解压到游戏安装根目录（当前 `E:/csgo_2019`），覆盖 `platform/shaders/fxc/` 下的 `phong_ps30.vcs`、`weapondecal_vs30.vcs` 和 `weapondecal_ps30.vcs`。

`deploy_x64.ps1` 只同步二进制与运行库，不复制 Shader、图标或其他游戏资源。

- 来源：本地 `E:/steam/steamapps/common/csgo legacy/platform/platform_pak01_dir.vpk`，官方 1.38.8.1 的 `shaders/fxc/phong_ps30.vcs`。原样提取为 `phong_ps30.vcs`；按用户授权直接覆盖安装目录的同名散装文件。
- Phong 原始文件 117,689,702 字节；与两件闪耀 VCS 合包后 ZIP 共 115,939,144 字节，按 64 MiB 拆为 `extra-pak/CSGO-2019-Shaders.zip.001` / `.002`，每卷低于 100 MiB，由普通 Git 管理。手动解包覆盖，无需 Git LFS，不再保留散装 VCS 或一次性搬运脚本。
- 官方文件 SHA256：`3d705e8aaa456803e05014383f940818367d53027b14cbe70d97115e9fa5799a`。解包后的 VCS 应保持此哈希。
- C++ 接通原始 schema float → 合成材质 `$pearlescent` → `c42.w`；默认零；SM3 Phong 统一使用官方 VCS，零值由 Shader 自身保留原色。缓存键包含珠光值；第一/第三人称共用材质参数链。
- 42,624 个静态 ID、1,655,424 个合法组合及静态/动态编号含义一致。共有常量/采样器绑定未移动；新增引用的 c10/c11/c42 已由 C++ 上传。官方新增使用的 TEXCOORD2/3/4 均由原 2019 VS 输出，安装版 VS 的 64 个 canonical 字节码均已核对。
- 实机通过三款皮肤的材质值及真实 GPU `c42.w=20/120/100`，绑定字节码逐字节匹配官方文件；已检查视角变化、世界模型、普通皮肤切换及断开后重新开图。直接换图仍可能触发现有“向服务器发送命令过多”断开。全组合兼容检查不等于所有组合都做过实机画面对照。

## 闪耀贴纸（SM3）

- 配套自编 `stdshader_dx9.dll` 使用本地官方 Legacy 的 `weapondecal_vs30.vcs` / `weapondecal_ps30.vcs`；两件成品已并入上述 Shader 分卷包，解包后位于 `platform/shaders/fxc/`。
- 同步 `extra-pak/csgo/materials/effects/squares_glitter_normal.vtf` 和 `sparkle_color_cube_hdr.vtf`；这是 Shader 默认资源，不会添加贴纸库存。
- 已接 `$glitternormal/$glittercube/$glittermask`、`$glittertint/$glitterscale/$towardcamerapush`；保持官方原值与组合编号。客户端第一人称用 `$viewmodelglitterscale` 覆盖 `$glitterscale`，缺省沿用后者；第三人称保留原值，与官方 Legacy 一致。
- `weapondecal_ps30.inc` 对齐官方七种 style。现存 WeaponDecal HLSL 仍是 2019 源码，不要用它重编覆盖这两件官方 VCS 或对应 PS30 组合头；通用 Shader 构建入口不包含此迁移。
- SM2b 沿用原 VCS/组合头，style 6 降级为普通纸质贴纸；闪耀效果使用 SM3。

## 游戏内临时预览

持有已加载皮肤的武器，在控制台输入：

```text
csgo2019_pearlescent          // 查询当前值和 schema 默认值
csgo2019_pearlescent 120      // 设置数值，支持负数和小数
csgo2019_pearlescent 0        // 关闭
csgo2019_pearlescent reset    // 恢复当前皮肤的 schema 默认值
```

直接更新武器合成材质，ChangeID 自动刷新 GPU 常量；零值和非零使用同一份 Shader，无需重算快照或重编 VCS。只作内存预览，不写 schema/库存；材质重建后恢复默认。共享该合成材质的第一/第三人称及其他模型会一起变化。基础无皮肤武器没有合成材质时会提示不可调整。

## 通用 Shader 构建

只用一个入口，源码与输出名必填，不默认编译 Phong：

```bat
python tools\build_shaders.py white_ps2x.fxc csgo2019_control_ps30 --no-publish
python tools\build_shaders.py --rebuild-tool
```

- 编译器缺失时自动构建；`--rebuild-tool` 单独重建编译器。`--threads N` 控制线程数。
- 正常构建将 VCS 放到 `game/platform/shaders/fxc`、INC 放到 `src/materialsystem/stdshaders/fxctmp9`；`--no-publish` 仅在 TEMP 验证，不写源码树或发行目录。不会部署游戏资源。
- 临时项目、日志及缓存统一放 `%TEMP%/csgo2019_work/shader_toolchain`，可全部清除；工具的 Release 输出与 `game/bin` 保留。
- 使用本地 v140、SDK、D3DX43 和 Perl；源码辅助库只构建到 TEMP，`src/lib`、`src/thirdparty` 不改。没有 Legacy/Phong 专用构建流程。
- `shader_vcs.py <vcs> --verify` 是独立诊断入口，也支持 `--disassemble --static <id> --dynamic <id>`。

## 官方取证基线

均为本地 **官方 legacy 1.38.8.1 / 2023-10-12**，ImageBase `0x10000000`；以下不是自编译 DLL 的地址。

- `client.dll` SHA256 `183d42fa…deb03`：RVA `0x6fca80` 读取 paint kit 的 `pearlescent`，`0x408e10` 写入最终材质 `$pearlescent`，不缩放。
- `stdshader_dx9.dll` SHA256 `31a0a3f6…baba0a`：RVA `0x5e520` 为 Phong 绘制逻辑，珠光材质参数写入像素常量 `c42.w`；参数描述字符串 RVA `0xd3f68`。
- 官方 `materialsystem.dll` / `shaderapidx9.dll` 另行 IDA 检查；复用既有材质变量和常量上传接口，无新增运行时接口。
- `platform/platform_pak01_dir.vpk` 内的官方 `shaders/fxc/phong_ps30.vcs`：VCS v6，SHA256 `3d705e8a…5799a`。分析原件只读，数据库及解包件放 TEMP。

字节码给出的角度为 `(1 - dot(normal, view)) * pearlescent * specularMask`，对最终受光 RGB 绕 `(0.57735002, 0.57735002, 0.57735002)` 做 Rodrigues 旋转，位置在雾效及 tone mapping 之前。珠光为 0 保留原色；ps_2_b 不增加珠光。

先前的临时源码移植经离线原生 D3D9Ex fixture 将官方与自编译的同一组合绑定相同纹理和常量，验证珠光 0/20/100/120、7 个角度和 4 个 mask，共 112 组，最大像素差 0。
ps_2_b 的静态 0 / 动态 0 对照组合与原版字节码完全一致（1536 字节，SHA256 `38aab26f…23e755`）。
