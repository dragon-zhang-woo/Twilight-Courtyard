# 暮光庭院 · OpenGL 3.3 实时延迟 PBR 场景渲染系统

> 中山大学《计算机图形学》课程大作业 · 选题一（基于 OpenGL 3.3 Core 的交互式 3D 场景渲染）
>
> **主场景**：**暮光庭院（Twilight Courtyard）** — 自主搭建的中世纪石拱廊露天庭院、中央动态波纹喷泉、16 盏闪烁灯火与上升火星、体积阳光光柱，以及自主雕刻的原地坐姿理毛赤狐。  
> **第二场景**：**温馨厨房（Cozy Kitchen）** — 完整保留原有延迟 PBR 厨房场景、骨骼动画、窗边光束与上升蒸汽，支持运行期一键无缝切换。

---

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

> 完整 14 张高分辨率展示图与同机位开关对比图位于 [demo/](demo/) 目录，演示录屏脚本与一键复现步骤见 [demo/RECORDING_GUIDE.md](demo/RECORDING_GUIDE.md)。

---

## 二、8-Pass 延迟 + 前向混合渲染管线

```mermaid
flowchart LR
    P1["1. Shadow Map\n4096² AABB 拟合\n+ Alpha Mask 裁剪"] --> P2["2. G-Buffer\nRGBA32F Pos / RGB16F Norm\nAlbedo / ORM / Emissive"]
    P2 --> P3["3. SSAO + Blur\n32 采样半分辨率\n共面剔除"]
    P1 --> P4["4. Deferred Lighting\nCook-Torrance PBR / Blinn-Phong\n16 动态光源 + 半分辨率体积光"]
    P2 --> P4
    P3 --> P4
    P4 --> P5["5. Forward Pass\n双天空盒混合 / Fresnel 波纹水面\nInstanced HDR 火星 / 蒸汽"]
    P5 --> P6["6. HDR Bloom\n10 次乒乓高斯模糊"]
    P6 --> P7["7. ACES Tone Mapping\n曝光与 sRGB 校正"]
    P7 --> P8["8. FXAA\n全屏快速抗锯齿"]
```

---

## 三、课程大作业要求对照清单

| 考核维度 | 实现内容 | 对应源码 / 着色器 |
|---|---|---|
| **3D 几何建模与多模型加载** | Assimp 加载 `.glb` / `.obj`，支持 12×22 m 自主搭建中世纪庭院、壁灯/陶盆/蕨类道具、自主雕刻 46,726 面赤狐与温馨厨房多模型 | `code/src/Model.cpp`, `tools/export_courtyard.py`, `tools/build_grooming_fox.py` |
| **纹理贴图与法线/PBR 材质** | 完整 `BaseColor + Tangent Normal (MikkTSpace) + ORM (AO/Roughness/Metallic) + Emissive`，支持 `ALPHA_MASK` 双面植被 | `code/shaders/gbuffer.vert`, `code/shaders/gbuffer.frag` |
| **光照与阴影系统** | Cook-Torrance PBR 与 Blinn-Phong 实时切换；方向光 + 16 盏带双层值噪声火焰闪烁的点光源；4096² Poisson PCF 软阴影（AABB 拟合 + 世界纹素对齐） | `code/shaders/deferred_lighting.frag`, `code/shaders/shadow_depth.frag`, `code/src/Renderer.cpp` |
| **延迟渲染与多通道调试** | 5 缓冲 G-Buffer（`GL_RGBA32F` 世界坐标），支持 8 种实时调试视图（Final / Albedo / Normal / Position / ORM / Emissive / Shadow / SSAO） | `code/src/Renderer.cpp`, `code/src/main.cpp` |
| **高级光照与后处理** | 32 采样共面剔除 SSAO、双天空盒昼夜平滑渐变与 IBL 反射、半分辨率阴影感知体积光柱（God Rays）、HDR Bloom、ACES 色调映射、FXAA | `code/shaders/ssao.frag`, `code/shaders/sun_shafts.frag`, `code/shaders/skybox.frag`, `code/shaders/bloom_blur.frag`, `code/shaders/tonemap.frag`, `code/shaders/fxaa.frag` |
| **骨骼动画与前向特效** | 18 骨骼蒙皮与四元数 `crossfadeTo` 平滑过渡（原地抬爪舔毛 + 侧身梳毛 + 静息呼吸）；双层法线滚动 Fresnel 喷泉水面；Instanced HDR 上升火星（252 粒子 1 DC） | `code/src/Model.cpp`, `code/src/FountainWater.cpp`, `code/shaders/water.frag`, `code/src/EmberSystem.cpp` |
| **交互控制与运镜性能工具** | Orbit / Free-Fly 双相机、1–5 预设机位、`C` 键 60 秒可中断电影样条运镜、`T` 键昼夜切换、ImGui 全参数调优、双缓冲 8-Pass GPU 硬件耗时统计 | `code/src/Camera.h`, `code/src/CourtyardTour.h`, `code/src/GpuTimer.h`, `code/src/main.cpp` |

---

## 四、核心技术实现亮点

1. **多场景 `IScene` 解耦与按需延迟加载**：`CourtyardScene` 与 `CozyKitchenScene` 共享底层延迟 PBR 管线与双天空盒系统，首次切换时按需初始化，冷启动仅加载默认庭院，且保证温馨厨房回归与基线像素完全一致（`Center RGB=177,119,64`）。
2. **一致的 Alpha Mask 与双面阴影裁剪**：`Model.cpp` 完整解析 glTF `alphaMode`（`MASK`/`BLEND`）、`alphaCutoff` 与 `doubleSided`，在 `gbuffer.frag` 与 `shadow_depth.frag` 中执行一致的 `discard` 与 `glDisable(GL_CULL_FACE)`，并在片元法线着色时使用 `gl_FrontFacing` 翻转背面法线，使蕨类叶片与阴影均无矩形底板。
3. **高精度世界坐标与共面 SSAO 剔除**：G-Buffer 位置缓冲从 `RGBA16F` 升级为 `RGBA32F`，消除大尺度 22 m 庭院下的半精度量化条纹，并在 `ssao.frag` 中加入共面采样点拒绝阈值以消除地面自遮蔽伪影。
4. **场景 AABB 自动拟合 + 世界空间纹素对齐阴影**：`Renderer.cpp` 根据当前场景包围盒在光源视图空间自动紧包正交视锥，并将中心对齐到 4096² 阴影纹素网格，大幅提升阴影解析度并消除动态阴影边缘抖动。
5. **Blender Empty Marker 数据驱动布景**：`Model.cpp` 支持导入仅含变换矩阵、无几何网格的 glTF Empty 节点（`CAM_*`、`LIGHT_*`、`EMBER_*`、`PROP_*`），将 5 组相机、16 盏灯、14 处火星发射点与 24 个道具的坐标和朝向与 Blender 工程解耦。
6. **自主雕刻坐姿理毛赤狐（`fox_groom.glb`）**：由 [tools/build_grooming_fox.py](tools/build_grooming_fox.py) 在 Blender 4.5 中以 3.6 mm 体素融合雕刻出 46,726 三角面水密网格，Cycles 烘焙 1K 3D 程序化毛发 BaseColor/Normal/ARM，装配 18 骨骼与拓扑拉普拉斯平滑权重；在 `CourtyardScene` 中实现 `Groom`（10 s 抬爪舔毛 + 机警张望 + 侧身梳毛）与 `IdleAlert`（5 s 静息摆尾）的 `0.45 s` 四元数平滑交叉混合。
7. **阴影感知半分辨率体积光柱（God Rays）**：`sun_shafts.frag` 在半分辨率沿视线对 4096² 方向光阴影图做 24 步抖动光线步进（Interleaved Gradient Noise），结合高度衰减、指数距离衰减与前向散射相函数，在延迟光照阶段做深度感知双边重建，以极低开销呈现出黄昏穿过石拱廊的柔和光束。
8. **动态双层波纹 Fresnel 喷泉水面**：`FountainWater.cpp` 离线生成 256² 无缝整数频率切线空间斜率图，`water.frag` 在前向 Pass 中叠加两层反向滚动波纹与喷泉中心扩散同心波，按 Schlick Fresnel 混合双天空盒环境反射、受阴影调制的高光闪烁与两盏喷泉壁灯的水面碎金倒影。
9. **精细雕砌大理石材质与艳丽彩绘玻璃穹顶**：
   - **大理石块精细度升级**（[tools/export_courtyard.py](tools/export_courtyard.py)）：离线程序化生成无缝 1K 卡拉拉金脉白大理石（`marble_white`）与深棕黑金大理石（`marble_dark`）完整 PBR 贴图（多尺度域扭曲矿物纹脉、交错砌块倒角灰缝、切线法线微晶体起伏、抛光低粗糙度与灰缝 AO），配合 16 槽古典凹槽石柱、24 柱浮雕喷泉台座、黑白大理石镶嵌黄铜罗盘广场与中轴菱纹步道，同时将主墙与地砖石材提升至 1.5K 细节。
   - **艳丽半透明彩绘玻璃穹顶**（[StainedGlassDome.cpp](code/src/StainedGlassDome.cpp) + [stained_glass.frag](code/shaders/stained_glass.frag)）：精准贴合 16 跨 × 3 层穹顶石肋与 16 扇采光鼓座拱窗，在片元着色器中实时程序化绘制红宝石/紫晶/孔雀蓝/祖母绿/琥珀金玫瑰花窗、铅条镶边与手工玻璃厚度涟漪；支持日光逆光透射、HDR Bloom 辉光、Fresnel 天空反射与夜景灯火内照，同时保留中央 4.2 m 开放天窗直望 2K 针尖星空（[tools/generate_crisp_night_sky.py](tools/generate_crisp_night_sky.py)）与盈凸月。

---

## 五、实测性能与 8-Pass GPU 耗时分析

测试平台：**NVIDIA GeForce RTX 4060 Laptop GPU** · OpenGL 3.3 Core · Visual Studio 2022 Release x64 · 全特效开启（4096² 阴影 + 32 采样 SSAO + 体积光 + 动态水面 + 16 动态光源 + 252 HDR 火星 + Bloom + FXAA），连续测量 300 帧均值（通过 `--1080p --benchmark` 与双缓冲 `GL_TIMESTAMP` 采集）：

| 场景与时段 | 分辨率 | 实测帧率 | 帧耗时 | Shadow | G-Buffer | SSAO | Lighting+Shafts | Forward+Glass+Water | Bloom | ToneMap | FXAA | GPU 合计 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **暮光庭院 · 黄昏** | 1920×1080 | **125.8 FPS** | 7.95 ms | 0.85 ms | 1.89 ms | 1.72 ms | 0.70 ms | 0.09 ms | 0.33 ms | 0.07 ms | 0.11 ms | **5.75 ms** |
| **暮光庭院 · 清晨** | 1920×1080 | **127.9 FPS** | 7.82 ms | 0.82 ms | 1.89 ms | 1.73 ms | 0.67 ms | 0.09 ms | 0.33 ms | 0.05 ms | 0.11 ms | **5.69 ms** |
| **暮光庭院 · 夜景** | 1920×1080 | **129.2 FPS** | 7.74 ms | 0.88 ms | 1.90 ms | 1.72 ms | 0.49 ms | 0.09 ms | 0.32 ms | 0.07 ms | 0.10 ms | **5.58 ms** |
| **温馨厨房 · 回归** | 1280×720 | **291 FPS** | 3.44 ms | — | — | — | — | — | — | — | — | 像素一致 (`177,119,64`) |

- **场景几何规模**：暮光庭院（含精雕大理石柱廊/镶嵌地面、镂空穹顶与彩绘玻璃）总计 **744,746 三角面**、**111 Draw Calls**（预算 ≤ 150 万面 / ≤ 800 DC）。
- **运行时资源体积**：`code/resources/` 总计 **102.45 MB**（预算 ≤ 120 MB），零冗余旧资源。

---

## 六、构建、运行与操作指南

### 1. 直接运行独立发布包（无需开发环境）

将 `release/` 目录整体复制到任意路径后，直接双击运行 `release\CGFinalProject.exe`，或在终端运行：

```powershell
.\release\CGFinalProject.exe --scene courtyard --1080p
```

### 2. 从源码编译与打包（Windows + CMake + VS 2022 x64）

```powershell
# 编译 Release 版本（输出至 build\Release\CGFinalProject.exe）
powershell -ExecutionPolicy Bypass -File build.ps1 -Config Release

# 编译并打包独立发布目录 release\（仅含可执行文件、DLL、shaders 与 resources）
powershell -ExecutionPolicy Bypass -File build.ps1 -Package
```

### 3. 交互快捷键

| 按键 / 操作 | 功能 |
|---|---|
| `1` ～ `5` | 切换 5 个预设机位（庭院：`1` 入口 / `2` 喷泉 / `3` 拱廊 / `4` 灯火 / `5` 赤狐近景特写） |
| `T` | 平滑切换时段预设（黄昏 Sunset → 清晨 Morning → 星空夜景 Night） |
| `C` | 播放 / 停止 60 秒庭院电影样条运镜（任意键鼠操作可立即打断） |
| `Tab` | 显示 / 隐藏 ImGui 控制面板（含材质、光照、后处理开关、8 种调试视图与 GPU 耗时） |
| 鼠标左键 / 右键 / 滚轮 | 环绕旋转 / 平移 / 缩放（Orbit 模式） |
| `W A S D` + `Q E` | 自由飞行漫游（需在面板切换至 Free-Fly 模式，或按键直接微移） |
| `Esc` | 退出程序 |

### 4. 命令行工具参数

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
| **保留的已有渲染器与第二场景** | 基础 OpenGL 3.3 延迟 PBR/Blinn-Phong 框架、`CozyKitchenScene`、厨房几何与程序化贴图（`tools/generate_kitchen_assets.py`）、`AtmosphereFX`、`SteamSystem`、`Camera` | 完整保留并回归验证零退化；`Shader.h` 封装改编自 [LearnOpenGL](https://learnopengl.com/Getting-started/Shaders)（CC BY 4.0） |
| **第三方开源库与素材** | **开源库**：GLFW、GLAD、GLM、Assimp（见 `code/external/assimp/LICENSE`）、stb_image、Dear ImGui<br>**庭院 CC0 素材（Poly Haven）**：`Lantern_01`、`planter_pot_clay`、`fern_02`、`cobblestone_floor_001`、`medieval_blocks_03`、`stone_wall`、`castle_wall_slates`、`satara_night_no_lamps`、`kloppenheim_02`<br>**厨房示例模型（Khronos glTF-Sample-Assets）**：`Fox.glb`（CC0 / CC BY 4.0）、`Avocado.glb`、`WaterBottle.glb`、`BarramundiFish.glb`、`SheenChair.glb`（CC0） | 详细作者、原始链接、许可协议与改动说明见完整台账 [ASSETS.md](ASSETS.md)。本场景仅参考 Sponza 构图比例，**未使用任何 Sponza 模型或贴图**。 |
