# 暮光庭院 V2 整合与回归记录

2026-12-15 · Windows x64 · VS 2022 Release · NVIDIA GeForce RTX 4060 Laptop GPU

## 交互修复与发布验收

本次发布的程序代码为 `146382d`。下表记录 Windows 发布包的 Computer Use 实机操作与自动化复测结果。

| 项目 | 复测结果 |
|---|---|
| 快捷键与输入法 | 连续短按 `5`、`T`、`F` 后切换到赤狐特写、清晨和萤火虫。再次按 `C`、`F`、`T` 后运镜启动，天气变为雪，时段变为夜晚。未再出现拼音候选框。输入法上下文只在项目窗口内切换。 |
| 厨房跟拍 | 数字键 `5` 和面板中的 **5. Fox follow** 均可启用跟拍。实机检查岛台后方与两把餐椅前的视角，狐狸头尾可见。拖动镜头后可再次按 `5` 恢复跟拍。 |
| 高 DPI 面板 | 检查窗口最大化、还原、面板拉宽缩短及滚动到底部。打开面板时跟拍构图避开面板，按 `Tab` 隐藏后回到中央。未做跨显示器实测。 |
| 画面回归 | 与 `6b18ab7` 的 17 张固定画面比较，庭院 5 张、厨房 1–4 号 4 张及运镜 7 张 BMP 的 SHA-256 一致。厨房 5 号因跟拍构图改变而不同。 |
| 自动化 | Release 编译、`module5`、`fox_animation`、`--test-switch` 和厨房 `--smoke-test` 均通过。厨房 1280×720 中心 RGB 保持 `177,119,64`。 |

本次本地运行包共 91 个文件，113,275,624 字节。发布目录和构建目录中的可执行文件 SHA-256 均为 `4E076D7D38F4EAFD32DBA7A0EBEC53199DD5C630EA4074D23303F16E97BC51A1`。该哈希用于核对本次打包，同一源码重新编译后可能变化。

## 整合阶段记录

以下保留从 `6b18ab7` 到 `507347d` 的整合记录，采集于交互修复前。默认庭院 1080p 为 **123.496 FPS**，厨房 1080p 为 **166.288 FPS**。下文摘录实际运行输出，省略逐个模型的加载日志。

## 源码与协作边界

```text
code/src/
  core/  Application.*, Camera.h, Framebuffer.*, FreeFlyBounds.h, Shader.h, SplinePath.h, Window.*
  fx/  AtmosphereFX.*, CourtyardWeather.*, EmberSystem.*, FountainWater.*, StainedGlassDome.*, SteamSystem.*
  main.cpp
  render/  GpuTimer.h, Renderer.*, Skybox.*
  resource/  Screenshot.*, Texture.*
  scene/  AnimationControls.*, CourtyardScene.*, CourtyardTour.h, FoxPatrol.h, IScene.h, Model.*, Scene.*, SceneBounds.h
  ui/  DebugUI.*
```

| 角色 | 代码入口与接口 | 对接说明 |
|---|---|---|
| ① 工程架构 · `e99e761` | [Application::run](../code/src/core/Application.cpp)、[Window](../code/src/core/Window.cpp)、[DebugUI::draw](../code/src/ui/DebugUI.cpp)、[Screenshot](../code/src/resource/Screenshot.cpp) | 主入口仅负责独显导出与异常出口。窗口先创建、最后析构。鼠标和键盘按 ImGui 捕获标记分别处理。 |
| ① GPU 资源 | [Shader::location](../code/src/core/Shader.h)、[Framebuffer](../code/src/core/Framebuffer.cpp)、[TextureLoader::releaseAll](../code/src/resource/Texture.cpp) | Shader 仅允许移动，成功重链后清空缓存。FBO 持有多颜色附件、深度纹理或深度模板缓冲，创建时检查完整性。贴图池在销毁上下文前统一释放。 |
| ② 模型和角色 · 基线已含 | [Model 与 Animator](../code/src/scene/Model.cpp)、[AnimationControls::draw](../code/src/scene/AnimationControls.cpp)、[FoxPatrol::advance](../code/src/scene/FoxPatrol.h) | 两只庭院狐狸与厨房角色各自持有播放状态。保留骨骼蒙皮、四元数混合、自动巡逻、暂停定位和动作面板。详见[角色说明](V2_ANIMATION.md)。 |
| ③ 光照 · `61e18e7` | [RenderSettings](../code/src/render/Renderer.h)、[Renderer::render](../code/src/render/Renderer.cpp)、[延迟光照](../code/shaders/deferred_lighting.frag) | 固定灯照向喷泉或岛台。跟随灯使用相机位置与 Orbit 视线或 flyForward()。圆锥余弦平滑衰减乘距离衰减，复用 evalPBR 和 evalBlinnPhong。材质覆盖在诊断输出之后执行，IBL 单独缩放。 |
| ④ 阴影和后处理 · `3c90d0b` | [calcShadow](../code/shaders/deferred_lighting.frag)、[post_process](../code/shaders/post_process.frag)、[GpuTimer](../code/src/render/GpuTimer.h)、Application 中的 ablation | 单采样硬阴影与 16 采样 PCF 切换。景深按需复制 D24S8 深度，用投影矩阵恢复近远平面并抑制前景光晕。沿用主干的 Gamma 前暗角与 FXAA 亮度权重。实时双缓冲，离屏消融每帧独立查询。 |
| ⑤ 天气 · `ee78024` | [WeatherKey::update 与 CourtyardWeather::draw](../code/src/fx/CourtyardWeather.cpp)、[CourtyardScene::drawForward](../code/src/scene/CourtyardScene.cpp)、[weather.vert](../code/shaders/weather.vert)、[weather.frag](../code/shaders/weather.frag) | F 按下沿和 UI 共同修改 RenderSettings::weather。水面之后、火星之前生成 HDR 颜色及 Bloom 输出。萤火虫使用加法混合，雪片使用 Alpha 混合，恢复程序、VAO、混合方程、深度测试与深度写入。 |
| ⑤ 漫游 | [IScene](../code/src/scene/IScene.h)、[SceneBounds](../code/src/scene/SceneBounds.h)、[FreeFlyBounds::move](../code/src/core/FreeFlyBounds.h)、[Camera](../code/src/core/Camera.h) | 每场景提供 freeFlyBounds() 和 freeFlySpawn()。半径 0.2 米，沿位移线段求最早相交再滑墙。按键和滚轮只过滤 Free-Fly 手动位移。厨房开放边界使用虚拟墙，弧形喷泉与拱顶使用分层包围盒，边角有保守净空。 |

保留原有水面、穹顶、RGBA32F 世界位置、自包含依赖与相机角度约定。比对旧清单的 805 个文件，只有 deferred_lighting.frag 和 post_process.frag 发生变化。另新增两份天气着色器。组员交付 70 个文件、第三方依赖 650 个文件及运行资源 61 个文件的 SHA-256 全部一致。

## 构建与核心门禁

从项目根目录运行以下 PowerShell 命令。编译产物和完整运行日志位于本机忽略提交的 build 目录。


```powershell
powershell -ExecutionPolicy Bypass -File build.ps1 -Config Release
$exe = '.\build\Release\CGFinalProject.exe'
& $exe --scene kitchen --smoke-test
& $exe --test-switch
& $exe --scene courtyard --1080p --time 0 --benchmark
& $exe --scene kitchen --1080p --benchmark
& $exe --scene courtyard --1080p --time 0 --lantern --weather snow --dof --grade 1 --benchmark
& $exe --scene courtyard --1080p --soak 60
```

Release 构建通过。双场景测试第 20、40 帧切换，在最后一次读回前关闭 UI 绘制。切换含首次加载开销，60 秒稳定性运行有限速，两者的帧数均不用于性能排名。

```text
[Scene] Cozy Kitchen
[FrameHash] b5c58811e73647db softShadows=1 dof=0 temperature=0 contrast=1 saturation=1
RTX Ultra smoke test (scene=Cozy Kitchen, res=1280x720) OK | 60 frames in 222 ms (269 FPS) | Center RGB=177,119,64
[Scene] Twilight Courtyard
[Scene] Cozy Kitchen
[Scene] Twilight Courtyard
[FrameHash] 9f9a667363c340d0 softShadows=1 dof=0 temperature=0 contrast=1 saturation=1
RTX Ultra smoke test (scene=Twilight Courtyard, res=1280x720) OK | 60 frames in 1496 ms (40 FPS) | Center RGB=131,100,74
[Soak] 1920x1080 elapsed=0.0077791 frames=1 GL errors=0
[Soak] 1920x1080 elapsed=60.0114 frames=2976 GL errors=0 OK
```

### 动态基准及庭院消融原始输出

依次为默认庭院、默认厨房和庭院组合特效，最后附默认庭院七组消融。详细表格见 [README](../README.md)。本轮厨房相对同机旧版 165.052 FPS 变化 +0.75%。

```text
[Benchmark] 1920x1080 300 frames 123.496 FPS, 8.09744 ms/frame
[Timing] samples=300 Shadow=0.824047 G-Buffer=1.88617 SSAO=1.7502 Lighting=0.699884 Forward=0.0930679 Bloom=0.339965 Tone map=0.0694613 FXAA=0.107892
[Benchmark] 1920x1080 300 frames 166.288 FPS, 6.01367 ms/frame
[Timing] samples=300 Shadow=0.183784 G-Buffer=0.813281 SSAO=1.90504 Lighting=0.563736 Forward=0.0842581 Bloom=0.294117 Tone map=0.0495991 FXAA=0.0856917
[Benchmark] 1920x1080 300 frames 127.049 FPS, 7.87098 ms/frame
[Timing] samples=300 Shadow=0.825467 G-Buffer=1.81949 SSAO=1.67931 Lighting=0.703648 Forward=0.137175 Bloom=0.313675 Tone map=0.226127 FXAA=0.0993894
[Ablation] variant,shadow_ms,gbuffer_ms,ssao_ms,lighting_ms,forward_ms,bloom_ms,tonemap_ms,fxaa_ms,gpu_ms,frame_ms,fps,samples
[Ablation] all_on,0.958904,2.13789,2.07372,0.817684,0.0999834,0.385812,0.0677171,0.1297,6.67141,6.68089,149.681,100
[Ablation] hard_shadow,0.939213,2.09686,1.9979,0.727153,0.0972595,0.366592,0.0691507,0.138394,6.43251,6.44701,155.111,100
[Ablation] no_bloom,0.969871,2.08287,2.04326,0.808909,0.105083,0.00078848,0.0642355,0.128891,6.2039,6.21202,160.978,100
[Ablation] no_fxaa,0.928911,2.04706,1.94741,0.78336,0.100301,0.356905,0.0751923,0.0287437,6.26788,6.27686,159.315,100
[Ablation] no_ssao,0.864942,1.92383,0.00074752,0.732856,0.0995942,0.323389,0.0638054,0.110828,4.11999,4.13098,242.073,100
[Ablation] no_shafts,0.943186,2.06105,1.98413,0.568822,0.0955494,0.37122,0.0734925,0.126024,6.22347,6.23102,160.487,100
[Ablation] dof_on,0.943022,2.05159,1.95899,0.784927,0.161229,0.368292,0.257362,0.123187,6.64861,6.65748,150.207,100
```

## 画面和增量功能

交互修复前，用旧版和整合版分别执行以下采样，逐个比较 1280×720 BMP 的 SHA-256。两场景各五个机位和七个样条时间点共 **17/17 一致**。显式关闭天气的画面也与默认画面一致。批量截图额外生成 21 张庭院 PNG（15 张机位图、2 张四宫格、4 张对比图）和 10 张厨房 BMP。

```powershell
$out = 'build/integration/final'
foreach ($scene in 'courtyard','kitchen') {
    foreach ($i in 1..5) { & $exe --scene $scene --view $i --sample-time 3 --capture-probe "$out/$scene$i.bmp" }
}
foreach ($i in 0,13,27,38,47,59,60) { & $exe --tour-at $i --sample-time 3 --capture-probe "$out/tour$i.bmp" }
& $exe --capture-gallery "$out/kitchen"
& $exe --1080p --capture-courtyard "$out/courtyard"
& $exe --view 2 --sample-time 3 --weather off --capture-probe "$out/off.bmp"
& $exe --view 2 --sample-time 3 --debug-view 4 --capture-probe "$out/material.bmp"
& $exe --view 2 --sample-time 3 --debug-view 4 --roughness 0.04 --metallic 1 --ibl 0 --spotlight --grade 2 --dof --weather snow --capture-probe "$out/override.bmp"
```

材质诊断图在组合覆盖前后逐字节一致。

```text
[FrameHash] 91c66ab3412a6d23 softShadows=1 dof=0 temperature=0 contrast=1 saturation=1
[FrameHash] 91c66ab3412a6d23 softShadows=1 dof=1 temperature=-0.45 contrast=1.08 saturation=0.9
```

下表为各阶段实测。将每行参数依次附加至 `& $exe --scene courtyard --view 2 --sample-time 3 --capture-probe "$out/probe.bmp"` 和 `& $exe --smoke-test`。第二列是固定画面 RGB 的 FNV-1a 摘要，最后一列来自独立 60 帧冒烟。动画和灯光随时间变化，普通冒烟的整帧哈希会随运行变化。

| 附加参数 | 固定画面哈希 | 冒烟输出摘要 |
|---|---|---|
| `--dof` | `b6ea65bbc11fe7e2` | 60 frames in 313 ms (191 FPS) · Center RGB=134,102,75 |
| `--grade 1` | `5b21747a4c0afe15` | 60 frames in 322 ms (185 FPS) · Center RGB=132,79,4 |
| `--grade 2` | `257762d203e807c5` | 60 frames in 292 ms (205 FPS) · Center RGB=116,87,61 |
| `--grade 2 --temperature 0.6 --contrast 1.3 --saturation 1.5` | `51d4b3d6a225c9a7` | 60 frames in 304 ms (196 FPS) · Center RGB=136,13,0 |
| `--hard-shadow` | `ac6296fad3cdda74` | 60 frames in 323 ms (185 FPS) · Center RGB=130,99,73 |
| `--blinn --lantern` | `4dbd9e70677a42fd` | 60 frames in 310 ms (193 FPS) · Center RGB=136,105,79 |
| `--ibl 0` | `ba90db22ccdbb8a4` | 60 frames in 306 ms (196 FPS) · Center RGB=87,54,27 |
| `--lantern` | `6190bc90bd677836` | 60 frames in 305 ms (196 FPS) · Center RGB=134,103,78 |
| `--roughness 0.04 --metallic 1` | `37aec2b9bb5ead82` | 60 frames in 311 ms (192 FPS) · Center RGB=54,36,25 |
| `--spotlight` | `cdc11821684ff8aa` | 60 frames in 293 ms (204 FPS) · Center RGB=130,99,73 |
| `--lantern --grade 2 --weather snow --dof --hard-shadow` | `8e42d6c20c1b1988` | 60 frames in 320 ms (186 FPS) · Center RGB=124,95,70 |
| `--weather fireflies` | `f114133561d6b03f` | 60 frames in 310 ms (193 FPS) · Center RGB=130,99,73 |
| `--weather snow` | `30a1475b542bf5ae` | 60 frames in 308 ms (194 FPS) · Center RGB=130,99,73 |

## 独立测试

独立测试程序仅显式构建，天气测试只在主工程顶层注册，动画工程嵌入引擎时不重复注册。

```powershell
cmake --build build --config Release --target VerifyModule5
ctest --test-dir build -C Release -R module5 --output-on-failure
cmake -S tools/animation_checks -B build/integration/final-fox -G "Visual Studio 17 2022" -A x64
cmake --build build/integration/final-fox --config Release --target AnimationChecks
ctest --test-dir build/integration/final-fox -C Release --output-on-failure
```



```text
module5         Passed    0.73 sec
PASS scene bounds, keyboard, scroll, slide, weather input, motion, occlusion, GL state
fox_animation   Passed    0.86 sec
[Route] stops=50 hero=1.96916 camera=1.10466 fountain=2.93477 pots=2.30009
```

动画测试使用固定步长模拟巡逻，实机连续运行时长为 60 秒。碰撞验证覆盖主要静态障碍、薄墙与贴墙滑动，未做逐三角形碰撞。输入测试覆盖键盘状态和逻辑路由，未逐项人工拖动所有 ImGui 滑块。

## 整合阶段发布包

打包脚本在 build 下保留旧发布目录。当时的 `release/` 包含可执行文件、assimp-vc143-mt.dll、ASSETS.md、LICENSE_assimp.txt、26 个着色器和 61 个运行资源。共 91 个文件，113,267,944 字节，逐文件核对来源和工程外副本的 SHA-256 全部匹配。未包含调试符号、测试程序或 imgui.ini。

同机验证路径为 `D:\ComputerGraphics\tmp\Twilight V2 6f6296c6b5c843d9af0cc84c024dc099`。该验证覆盖目录迁移和含空格路径，仍需由另一台电脑独立验证跨机兼容性。

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1 -Package
Push-Location release
.\CGFinalProject.exe --test-switch
Pop-Location
$isolated = Join-Path $env:TEMP ("Twilight V2 " + [guid]::NewGuid().ToString('N'))
Copy-Item -LiteralPath release -Destination $isolated -Recurse
Push-Location -LiteralPath $isolated
.\CGFinalProject.exe --test-switch
.\CGFinalProject.exe --scene kitchen --smoke-test
.\CGFinalProject.exe --scene courtyard --1080p --weather snow --lantern --dof --grade 1 --hard-shadow --smoke-test
Pop-Location
```



```text
[Scene] Twilight Courtyard
[Scene] Cozy Kitchen
[Scene] Twilight Courtyard
RTX Ultra smoke test (scene=Twilight Courtyard, res=1280x720) OK | 60 frames in 1518 ms (39 FPS) | Center RGB=132,101,74
[Scene] Twilight Courtyard
[Scene] Cozy Kitchen
[Scene] Twilight Courtyard
RTX Ultra smoke test (scene=Twilight Courtyard, res=1280x720) OK | 60 frames in 1517 ms (39 FPS) | Center RGB=132,100,74
[Scene] Cozy Kitchen
RTX Ultra smoke test (scene=Cozy Kitchen, res=1280x720) OK | 60 frames in 197 ms (304 FPS) | Center RGB=177,119,64
[Scene] Twilight Courtyard
RTX Ultra smoke test (scene=Twilight Courtyard, res=1920x1080) OK | 60 frames in 485 ms (123 FPS) | Center RGB=136,84,2
```
