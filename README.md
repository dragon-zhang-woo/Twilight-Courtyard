# 暮光庭院 · OpenGL 3.3 实时延迟 PBR 场景渲染系统

> 中山大学《计算机图形学》课程大作业 · 选题一（基于 OpenGL 3.3 Core 的交互式 3D 场景渲染）
>
> **主场景**：**暮光庭院（Twilight Courtyard）** — 自主搭建的中世纪石拱廊露天庭院、中央动态波纹喷泉、16 盏闪烁灯火与上升火星、体积阳光光柱，自主雕刻的坐姿理毛赤狐和绕喷泉巡逻的狐狸。
>
> **第二场景**：**温馨厨房（Cozy Kitchen）** — 完整保留原有延迟 PBR 厨房场景、骨骼动画、窗边光束与上升蒸汽，支持运行期一键无缝切换。

---

**V2 交互更新 · 2026-12-15**　[开发分支 main](https://github.com/dragon-zhang-woo/Twilight-Courtyard/tree/main) · [稳定源码 release](https://github.com/dragon-zhang-woo/Twilight-Courtyard/tree/release) · [实机验收记录](docs/V2_INTEGRATION.md)

进入庭院后可直接短按 `T` 切时段、`F` 切天气、`C` 播放运镜。调试面板适配 Windows 显示缩放。在顶部 **Scene** 菜单选择 **Cozy Kitchen**，按 `5` 跟拍狐狸绕过餐椅，再按 `Tab` 隐藏面板查看居中画面。

## 一、渲染效果预览

| 黄昏入口全景 · 大理石雕砌与彩绘玻璃穹顶（1080p） | 星空夜景 · 彩绘玻璃穹顶、月影与 2K 星空（1080p） |
|---|---|
| ![黄昏入口全景](demo/01_courtyard_entrance_sunset.png) | ![星空穹顶全景](demo/14_courtyard_dome_night.png) |

| 中央喷泉、动态水面与理毛赤狐（1080p） | 星空夜景 · 16 盏壁灯与火星（1080p） |
|---|---|
| ![喷泉与理毛赤狐](demo/02_courtyard_fountain_sunset.png) | ![星空夜景](demo/04_courtyard_lanterns_night.png) |

| 自主精雕赤狐 · 5 号近景特写（1080p） | G-Buffer 四宫格（Albedo / Normal / ORM / Emissive） |
|---|---|
| ![赤狐近景特写](demo/05_courtyard_fox_closeup.png) | ![G-Buffer四宫格](demo/07_gbuffer_quad.png) |

| 同机位对比：Cook-Torrance PBR（左）vs Blinn-Phong（右） | 同机位对比：4096px 软阴影开（左）vs 关（右） |
|---|---|
| ![PBR对比](demo/08_compare_pbr_vs_blinn.png) | ![阴影对比](demo/10_compare_shadow_on_off.png) |

| 同机位对比：体积光柱+动态水面开（左）vs 关（右） | 第二场景 · 温馨厨房（黄昏 PBR） |
|---|---|
| ![体积光与水面对比](demo/11_compare_shafts_water_on_off.png) | ![厨房黄昏](demo/12_kitchen_sunset_pbr.png) |

> 共 17 张高分辨率展示图与同机位开关对比图位于 [demo/](demo/) 目录，演示录屏脚本与一键复现步骤见 [demo/RECORDING_GUIDE.md](demo/RECORDING_GUIDE.md)。

---

### 工程结构与组内分工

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

| 角色 | 贡献与演示方式 |
|---|---|
| ① 架构 | Window 管理上下文，Application 负责输入和场景轮换，DebugUI 管理面板。Shader 缓存 uniform 位置，Framebuffer 统一持有附件。 |
| ② 角色 | 展开两只狐狸各自的 Animation 面板。可选 GLB 动作、调速 0.1～3 倍、暂停、混合 0～2 秒、定位、重播和按 1/30 秒步进。巡逻角色沿 12 个路径点行走，在 3 个停留点各观察 2.5 秒。 |
| ③ 光照 | 在夜景中打开 Spotlight，勾选 Follow camera 观察提灯。PBR material experiment 可覆盖粗糙度、金属度并调节 IBL。Reset materials 恢复贴图响应。 |
| ④ 后处理 | 在阴影开启时切换 16 采样 PCF 与单采样硬阴影。Cinematic Colour Grade 提供冷暖预设、色温、对比度、饱和度与暗角。景深在 HDR 空间按深度执行 12 次黄金角采样。 |
| ⑤ 交互 | 庭院按 F 切换 192 只萤火虫与 1024 片雪。每种天气使用一次实例化提交。Free-Fly 对手动位移执行连续碰撞检测，保留沿墙方向的剩余位移。 |

默认使用 PBR 与软阴影，保留原始贴图、暗角和天空反射。天气、聚光灯、景深及材质覆盖初始关闭。两场景共享渲染开关，各角色保存独立播放状态。

[双狐动画答辩说明](docs/V2_ANIMATION.md) · [整合记录及验收输出](docs/V2_INTEGRATION.md)

## 二、8-Pass 延迟 + 前向混合渲染管线

```mermaid
flowchart LR
    P1["1. Shadow Map\n4096² AABB 拟合\n+ Alpha Mask 裁剪"] --> P2["2. G-Buffer\nRGBA32F Pos / RGBA16F Norm\nAlbedo / ORM / Emissive"]
    P2 --> P3["3. SSAO + Blur\n32 采样全分辨率\n共面剔除"]
    P1 --> P4["4. Deferred Lighting\nCook-Torrance PBR / Blinn-Phong\n16 动态光源 + 聚光灯 + 半分辨率体积光"]
    P2 --> P4
    P3 --> P4
    P4 --> P5["5. Forward Pass\n双天空盒混合 / Fresnel 波纹水面\nInstanced HDR 火星 / 天气 / 蒸汽"]
    P5 --> P6["6. HDR Bloom\n10 次乒乓高斯模糊"]
    P6 --> P7["7. ACES Tone Mapping\n景深 / 调色 / 暗角 / Gamma"]
    P7 --> P8["8. FXAA\n全屏快速抗锯齿"]
```

---

## 三、课程大作业要求对照清单

| 考核维度 | 实现内容 | 对应源码 / 着色器 |
|---|---|---|
| **3D 几何建模与多模型加载** | Assimp 加载 `.glb` / `.obj`，支持 12×22 m 自主搭建中世纪庭院、壁灯/陶盆/蕨类道具、自主雕刻 46,726 面赤狐与温馨厨房多模型 | `code/src/scene/Model.cpp`, `tools/export_courtyard.py`, `tools/build_grooming_fox.py` |
| **纹理贴图与法线/PBR 材质** | 完整 `BaseColor + Tangent Normal (MikkTSpace) + ORM (AO/Roughness/Metallic) + Emissive`，支持 `ALPHA_MASK` 双面植被 | `code/shaders/gbuffer.vert`, `code/shaders/gbuffer.frag` |
| **光照与阴影系统** | Cook-Torrance PBR 与 Blinn-Phong 实时切换；方向光 + 16 盏带双层值噪声火焰闪烁的点光源；4096² Poisson PCF 软阴影（AABB 拟合 + 世界纹素对齐） | `code/shaders/deferred_lighting.frag`, `code/shaders/shadow_depth.frag`, `code/src/render/Renderer.cpp` |
| **延迟渲染与多通道调试** | 四路颜色附件 G-Buffer（`GL_RGBA32F` 世界坐标），支持 8 种实时调试视图（Final / Albedo / Normal / Position / ORM / Emissive / Shadow / SSAO） | `code/src/render/Renderer.cpp`, `code/src/ui/DebugUI.cpp` |
| **高级光照与后处理** | 32 采样共面剔除 SSAO、双天空盒昼夜平滑渐变与 IBL 反射、半分辨率阴影感知体积光柱（God Rays）、HDR Bloom、ACES 色调映射、FXAA | `code/shaders/ssao.frag`, `code/shaders/sun_shafts.frag`, `code/shaders/skybox.frag`, `code/shaders/bloom_blur.frag`, `code/shaders/post_process.frag`, `code/shaders/fxaa.frag` |
| **骨骼动画与前向特效** | 18 骨骼蒙皮与四元数 `crossfadeTo` 平滑过渡（原地抬爪舔毛 + 侧身梳毛 + 静息呼吸）；双层法线滚动 Fresnel 喷泉水面；Instanced HDR 上升火星（252 粒子 1 DC） | `code/src/scene/Model.cpp`, `code/src/fx/FountainWater.cpp`, `code/shaders/water.frag`, `code/src/fx/EmberSystem.cpp` |
| **交互控制与运镜性能工具** | Orbit / Free-Fly 双相机、1–5 预设机位、`C` 键 60 秒可中断电影样条运镜、`T` 键昼夜切换、ImGui 全参数调优、双缓冲 8-Pass GPU 硬件耗时统计 | `code/src/core/Camera.h`, `code/src/scene/CourtyardTour.h`, `code/src/render/GpuTimer.h`, `code/src/ui/DebugUI.cpp` |

---

## 四、核心技术实现亮点

1. **多场景 `IScene` 解耦与按需延迟加载**：`CourtyardScene` 与 `CozyKitchenScene` 共享底层延迟 PBR 管线与双天空盒系统，首次切换时按需初始化，冷启动仅加载默认庭院，温馨厨房默认机位冒烟测试中心像素与基线一致（`Center RGB=177,119,64`）。
2. **一致的 Alpha Mask 与双面阴影裁剪**：`Model.cpp` 完整解析 glTF `alphaMode`（`MASK`/`BLEND`）、`alphaCutoff` 与 `doubleSided`，在 `gbuffer.frag` 与 `shadow_depth.frag` 中执行一致的 `discard` 与 `glDisable(GL_CULL_FACE)`，并在片元法线着色时使用 `gl_FrontFacing` 翻转背面法线，使蕨类叶片与阴影均无矩形底板。
3. **高精度世界坐标与共面 SSAO 剔除**：G-Buffer 位置缓冲从 `RGBA16F` 升级为 `RGBA32F`，消除大尺度 22 m 庭院下的半精度量化条纹，并在 `ssao.frag` 中加入共面采样点拒绝阈值以消除地面自遮蔽伪影。
4. **场景 AABB 自动拟合 + 世界空间纹素对齐阴影**：`Renderer.cpp` 根据当前场景包围盒在光源视图空间自动紧包正交视锥，并将中心对齐到 4096² 阴影纹素网格，大幅提升阴影解析度并消除动态阴影边缘抖动。
5. **Blender Empty Marker 数据驱动布景**：`Model.cpp` 支持导入仅含变换矩阵、无几何网格的 glTF Empty 节点（`CAM_*`、`LIGHT_*`、`EMBER_*`、`PROP_*`），将 5 组相机、16 盏灯、14 处火星发射点与 24 个道具的坐标和朝向与 Blender 工程解耦。
6. **自主雕刻坐姿理毛赤狐（`fox_groom.glb`）**：由 [tools/build_grooming_fox.py](tools/build_grooming_fox.py) 在 Blender 4.5 中以 3.6 mm 体素融合雕刻出 46,726 三角面水密网格，Cycles 烘焙 1K 3D 程序化毛发 BaseColor/Normal/ARM，装配 18 骨骼与拓扑拉普拉斯平滑权重；在 `CourtyardScene` 中实现 `Groom`（10 s 抬爪舔毛 + 机警张望 + 侧身梳毛）与 `IdleAlert`（5 s 静息摆尾）的 `0.45 s` 四元数平滑交叉混合。
7. **阴影感知半分辨率体积光柱（God Rays）**：`sun_shafts.frag` 在半分辨率沿视线对 4096² 方向光阴影图做 24 步抖动光线步进（Interleaved Gradient Noise），结合高度衰减、指数距离衰减与前向散射相函数，在延迟光照阶段做深度感知双边重建，以极低开销呈现出黄昏穿过石拱廊的柔和光束。
8. **动态双层波纹 Fresnel 喷泉水面**：`FountainWater.cpp` 离线生成 256² 无缝整数频率切线空间斜率图，`water.frag` 在前向 Pass 中叠加两层反向滚动波纹与喷泉中心扩散同心波，按 Schlick Fresnel 混合双天空盒环境反射、受阴影调制的高光闪烁与两盏喷泉壁灯的水面碎金倒影。
9. **精细雕砌大理石材质与艳丽彩绘玻璃穹顶**：
   - **大理石块精细度升级**（[tools/export_courtyard.py](tools/export_courtyard.py)）：离线程序化生成无缝 1K 卡拉拉金脉白大理石（`marble_white`）与深棕黑金大理石（`marble_dark`）完整 PBR 贴图（多尺度域扭曲矿物纹脉、交错砌块倒角灰缝、切线法线微晶体起伏、抛光低粗糙度与灰缝 AO），配合 16 槽古典凹槽石柱、24 柱浮雕喷泉台座、黑白大理石镶嵌黄铜罗盘广场与中轴菱纹步道，同时将主墙与地砖石材提升至 1.5K 细节。
   - **艳丽半透明彩绘玻璃穹顶**（[StainedGlassDome.cpp](code/src/fx/StainedGlassDome.cpp) + [stained_glass.frag](code/shaders/stained_glass.frag)）：精准贴合 16 跨 × 3 层穹顶石肋与 16 扇采光鼓座拱窗，在片元着色器中实时程序化绘制红宝石/紫晶/孔雀蓝/祖母绿/琥珀金玫瑰花窗、铅条镶边与手工玻璃厚度涟漪；支持日光逆光透射、HDR Bloom 辉光、Fresnel 天空反射与夜景灯火内照，同时保留中央 4.2 m 开放天窗直望 2K 针尖星空（[tools/generate_crisp_night_sky.py](tools/generate_crisp_night_sky.py)）与盈凸月。

---

## 五、实测性能与 8-Pass GPU 耗时分析

以下为 V2 整合阶段的性能记录，采集于交互修复前。测试使用 Windows x64 · Visual Studio 2022 Release · NVIDIA GeForce RTX 4060 Laptop GPU · 1920×1080。每轮先预热 60 帧，再计时 300 帧。动态基准包含场景更新和交换缓冲。每项测量一轮，组合测试帧率略高于默认值，不能据此推断额外效果提升性能。

| 场景 | 整合前 FPS | 整合后 FPS | 整合后 ms/帧 |
|---|---:|---:|---:|
| 庭院 · 默认黄昏 | 125.298 | 123.496 | 8.097 |
| 厨房 · 默认黄昏 | 165.052 | 166.288 | 6.014 |
| 庭院 · 黄昏 + 提灯 + 飘雪 + 景深 + 暖调 | — | 127.049 | 7.871 |

默认庭院场景统计为 745,322 三角形和 112 次绘制提交，天气另加一次实例化绘制。该统计按场景对象计算，未累计阴影重复绘制与全屏处理。运行资源为 107,427,662 字节（102.45 MiB）。

### 固定画面消融

程序冻结动态基准结束时的骨骼姿态和相机，固定环境采样时间为 3 秒。每组从默认设置开始，预热 12 帧，采集 100 帧 GL_TIMESTAMP，均值以毫秒计。离屏组不交换缓冲，FPS 仅用于组间比较。

| 组别 | Shadow | G-Buffer | SSAO | Lighting | Forward | Bloom | ToneMap | FXAA | GPU 合计 | 帧耗时 | FPS |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| all_on | 0.959 | 2.138 | 2.074 | 0.818 | 0.100 | 0.386 | 0.068 | 0.130 | 6.671 | 6.681 | 149.681 |
| hard_shadow | 0.939 | 2.097 | 1.998 | 0.727 | 0.097 | 0.367 | 0.069 | 0.138 | 6.433 | 6.447 | 155.111 |
| no_bloom | 0.970 | 2.083 | 2.043 | 0.809 | 0.105 | 0.001 | 0.064 | 0.129 | 6.204 | 6.212 | 160.978 |
| no_fxaa | 0.929 | 2.047 | 1.947 | 0.783 | 0.100 | 0.357 | 0.075 | 0.029 | 6.268 | 6.277 | 159.315 |
| no_ssao | 0.865 | 1.924 | 0.001 | 0.733 | 0.100 | 0.323 | 0.064 | 0.111 | 4.120 | 4.131 | 242.073 |
| no_shafts | 0.943 | 2.061 | 1.984 | 0.569 | 0.096 | 0.371 | 0.073 | 0.126 | 6.223 | 6.231 | 160.487 |
| dof_on | 0.943 | 2.052 | 1.959 | 0.785 | 0.161 | 0.368 | 0.257 | 0.123 | 6.649 | 6.657 | 150.207 |

关闭 SSAO 后 GPU 总耗时从 6.671 ms 降至 4.120 ms，开启景深后 ToneMap 阶段从 0.068 ms 增至 0.257 ms。硬阴影改变延迟光照的阴影采样次数，阴影贴图仍需生成。FXAA 关闭后保留最终颜色输出。

---

## 六、构建、运行与操作指南

`main` 用于日常开发和合并，`release` 是唯一正式发布分支。两条分支均保存源码。仓库忽略打包生成的 `release/` 目录。从 GitHub 获取源码的同学请按第 2 步生成运行包。

### 1. 直接运行独立发布包（无需开发环境）

将 `release/` 目录整体复制到任意路径后，直接双击运行 `release\CGFinalProject.exe`，或在终端运行：

```powershell
.\release\CGFinalProject.exe --scene courtyard --1080p
```

### 2. 从源码编译与打包（Windows + CMake + VS 2022 x64）

```powershell
# 首次获取稳定源码。已有工作副本可直接在项目根目录运行下方构建命令。
git clone --branch release https://github.com/dragon-zhang-woo/Twilight-Courtyard.git
Set-Location Twilight-Courtyard

# 编译 Release 版本（输出至 build\Release\CGFinalProject.exe）
powershell -ExecutionPolicy Bypass -File build.ps1 -Config Release

# 编译并打包独立发布目录 release\（含可执行文件、DLL、着色器、资源、素材台账与 Assimp 许可）
powershell -ExecutionPolicy Bypass -File build.ps1 -Package
```

### 3. 交互快捷键

调试面板按显示器 DPI 调整字体和控件。面板可以移动、缩放和滚动，每次启动恢复默认布局。操作场景时可直接使用快捷键，编辑输入框时快捷键暂停，输入法设置只作用于程序窗口。

| 按键 / 操作 | 功能 |
|---|---|
| 厨房 `5` | 跟拍巡逻狐狸，自动避开侧边面板。`Tab` 隐藏面板后居中。拖拽、滚轮、移动或切换相机模式可接管镜头，再按 `5` 恢复跟拍 |
| `1` ～ `5` | 切换 5 个预设机位（庭院：`1` 入口 / `2` 喷泉 / `3` 拱廊 / `4` 灯火 / `5` 赤狐近景特写） |
| `F` | 仅庭院，关闭 → 萤火虫 → 飘雪 → 关闭，与 Weather 面板同步 |
| `T` | 平滑切换时段预设（黄昏 Sunset → 清晨 Morning → 星空夜景 Night） |
| `C` | 播放 / 停止 60 秒庭院电影样条运镜（移动相机或切换机位可中断） |
| `Tab` | 显示 / 隐藏 ImGui 控制面板（含材质、光照、后处理开关、8 种调试视图与 GPU 耗时） |
| 鼠标左键 / 右键 / 滚轮 | 环绕旋转 / 平移 / 缩放（Orbit 模式） |
| `W A S D` + `Q E` | 自由飞行漫游（Free-Fly 模式下含碰撞和滑墙，Orbit 模式下平移目标） |
| `Esc` | 退出程序 |

### 4. 命令行工具参数

| 参数 | 用途 |
|---|---|
| `--scene courtyard\|kitchen`、`--view 1..5`、`--time 0..2` | 场景、机位与黄昏 / 清晨 / 夜晚 |
| `--1080p`、`--width W --height H` | 默认交互窗口按 1280×720 和桌面缩放比例适配工作区。离屏测试默认 1280×720，指定尺寸时使用实际像素 |
| `--debug-view 0..7`、`--blinn` | 调试通道与 Blinn-Phong 路径 |
| `--tour`、`--tour-at 秒` | 庭院播放或定位 60 秒运镜 |
| `--no-water`、`--no-shafts` | 禁用动态水面或体积光 |
| `--hard-shadow`、`--no-soft-shadow` | 两个等价的硬阴影开关 |
| `--dof`、`--grade 1\|2` | 景深、暖调或冷调 |
| `--temperature -1..1`、`--contrast 0.5..1.5`、`--saturation 0..2` | 单项覆盖预设，与参数顺序无关 |
| `--spotlight`、`--lantern` | 启用固定聚光灯或相机提灯 |
| `--roughness 0.04..1`、`--metallic 0..1`、`--ibl 0..3` | 前两项开启材质覆盖，未指定项使用 0.5 / 0。IBL 可单独缩放 |
| `--weather off\|fireflies\|snow` | 庭院天气 |
| `--capture-probe 文件.bmp --sample-time 秒` | 固定时刻单帧与 RGB 哈希，骨骼保持初始姿态 |
| `--capture-courtyard 目录`、`--capture-gallery 目录` | 庭院 PNG 与厨房 BMP 图集 |
| `--smoke-test`、`--test-switch`、`--soak 秒` | 60 帧冒烟、双场景切换、独立庭院长测 |
| `--benchmark` | 动态基准后附固定画面七组八阶段 GPU 消融 |

```powershell
.\release\CGFinalProject.exe --1080p --time 2 --view 2 --lantern --weather fireflies
.\release\CGFinalProject.exe --1080p --view 5 --grade 2 --weather snow --dof
```

```powershell
# 启动指定场景与分辨率
.\build\Release\CGFinalProject.exe --scene courtyard --1080p
.\build\Release\CGFinalProject.exe --scene kitchen

# 1080p 300 帧性能基准测试（自动输出 8-Pass GPU 硬件耗时）
.\build\Release\CGFinalProject.exe --scene courtyard --1080p --time 0 --benchmark

# 自动化回归测试：双场景切换 / 厨房基线 / 长时间烤机（秒）
.\build\Release\CGFinalProject.exe --test-switch
.\build\Release\CGFinalProject.exe --scene kitchen --smoke-test
.\build\Release\CGFinalProject.exe --soak 60

# 批量生成 1080p 全机位截图、G-Buffer 四宫格与同机位分屏开关对比图
.\build\Release\CGFinalProject.exe --scene courtyard --1080p --capture-courtyard demo\_wip\final_1080p
```

---

## 七、原创工作、已有基线与第三方素材边界声明

| 类别 | 具体内容 | 说明 |
|---|---|---|
| **本项目新增原创工作** | 暮光庭院 12×22 m 建筑与喷泉建模脚本（`tools/export_courtyard.py`）、46.7K 面坐姿理毛赤狐建模/烘焙/骨骼动画脚本（`tools/build_grooming_fox.py`）、`IScene` 多场景延迟加载框架、`CourtyardScene`、Alpha Mask 双面阴影裁剪、`RGBA32F` G-Buffer 与共面 SSAO 剔除、AABB 纹素对齐 4K 阴影、Blender Marker 导入、双天空盒混合、`EmberSystem` Instanced HDR 火星、`FountainWater` Fresnel 动态波纹水面、`sun_shafts.frag` 体积光、`CourtyardTour` 60 秒运镜、`GpuTimer` 8-Pass 计时、自动截图与对比工具 | 全部代码与自主建模脚本位于 `code/src/`、`code/shaders/`、`tools/` |
| **保留的已有渲染器与第二场景** | 基础 OpenGL 3.3 延迟 PBR/Blinn-Phong 框架、`CozyKitchenScene`、厨房几何与程序化贴图（`tools/generate_kitchen_assets.py`）、`AtmosphereFX`、`SteamSystem`、`Camera` | 厨房 1–4 号固定画面与基线相同，5 号机位改为动态跟拍；`Shader.h` 封装改编自 [LearnOpenGL](https://learnopengl.com/Getting-started/Shaders)（CC BY 4.0） |
| **第三方开源库与素材** | **开源库**：GLFW、GLAD、GLM、Assimp（见 `code/external/assimp/LICENSE`）、stb_image、Dear ImGui<br>**庭院 CC0 素材（Poly Haven）**：`Lantern_01`、`planter_pot_clay`、`fern_02`、`cobblestone_floor_001`、`medieval_blocks_03`、`stone_wall`、`castle_wall_slates`、`satara_night_no_lamps`、`kloppenheim_02`<br>**厨房及庭院巡逻角色共享模型（Khronos glTF-Sample-Assets）**：`Fox.glb`（CC0 / CC BY 4.0）、`Avocado.glb`、`WaterBottle.glb`、`BarramundiFish.glb`、`SheenChair.glb`（CC0） | 详细作者、原始链接、许可协议与改动说明见完整台账 [ASSETS.md](ASSETS.md)。本场景仅参考 Sponza 构图比例，**未使用任何 Sponza 模型或贴图**。 |
