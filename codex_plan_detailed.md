# 暮光庭院 · Codex 细化方案与执行简报

> 本文细化 [codex_plan.md](codex_plan.md)，并给出可以直接交给 Codex 的分阶段任务卡。
> 方向保持不变：**选题一，自选素材搭建独立庭院；Sponza 只作构图参考；保留温馨厨房作为第二场景。**
> 日期：2026-12-11 | 功能冻结：12-14 晚 | 提交截止：12-17 24:00

---

# A 部分 · 对原方案的细化

## A1. 原方案已经做对的
- **Sponza 只作参考**：Khronos 版 Sponza 的模型和贴图使用 CryEngine 有限许可，直接打包进提交物存在许可风险。改为自己搭庭院，原创性也更强。（这一点取代此前 DEV_PLAN 中“直接加载 Sponza”的建议。）
- 围绕“先出一张黄昏全景”推进，先灰模、再试一个模块、最后铺开。
- 静态建筑与动态灯具/角色分开导出。

## A2. 需要补充的 9 个空白

| # | 空白 | 补充内容（详见下文） |
|---|---|---|
| 1 | 比例只有描述，没有数值 | A3 给出统一的尺寸表和坐标约定 |
| 2 | 灯芯坐标、巡游路径、机位都靠“记录” | A4：在 Blender 里用 **命名空物体（Marker）** 标记，随 GLB 一起导出，程序自动读取 |
| 3 | 引擎缺陷只列了 alpha 和阴影两项 | 还有 **gPosition 半精度**、**双面材质**、**场景切换写死**、**月球大模型会被打包**，共 6 项 |
| 4 | 没有量化验收标准 | A5 给出性能 / 资源预算，每个关卡都有可检查的标准 |
| 5 | 项目不是 git 仓库 | 先 `git init`，每张任务卡完成后提交一次，可以随时回滚 |
| 6 | 视觉验收依赖人眼逐个机位查看 | 新增 `--capture-courtyard <dir>`，一条命令自动输出 5 机位 × 3 时段的截图 |
| 7 | 素材署名没有固定格式 | 用 `ASSETS.md` 台账，下载一项登记一项 |
| 8 | 只写了 Blender MCP，没有备选 | 同时提供 Blender 命令行 + Python 脚本的路线 |
| 9 | 关卡之间缺少“停下来给人看”的节点 | B 部分设 4 个 Gate，每个 Gate 交付截图后由用户确认，再进入下一阶段 |

## A3. 尺度与坐标约定（所有素材以此为准）

- **坐标**：Y 轴向上、单位为米；原点在喷泉底座中心的地面上（y = 0）；**+Z 指向尽端石墙，−Z 是入口拱门**。Blender 中 Z 轴向上，glTF 导出时勾选 `+Y Up` 自动转换。
- **尺寸表**

| 构件 | 尺寸 |
|---|---|
| 内院（露天） | 宽 12 m（X）× 长 22 m（Z） |
| 两侧回廊 | 进深 3.2 m；柱距（一跨）3.6 m，每侧 6 跨 |
| 柱 / 拱 | 柱高 3.6 m，拱顶 4.8 m，檐口 6.0 m |
| 入口拱门 | 宽 3.0 m × 高 4.2 m，位于 z = −12 |
| 尽端石墙 | 位于 z = +12，高 7 m，正对入口 |
| 喷泉 | 直径 3.5 m，中心 (0, 0, 2)，周围留 2 m 宽的环形石砖路 |
| 壁灯 | 灯芯离地 2.4 m，安装在回廊内墙上，隔跨布置 |
| 狐狸 | 身高约 0.55 m（使用 `normalizedGroundMatrix`） |

- **黄昏主光方向**：太阳从西南方向、仰角约 12° 照入。这样尽端墙和东侧回廊被照亮，西侧柱子在内院地面投下斜向长影，与原方案的构图一致。

## A4. Blender → 引擎的数据约定（Marker 机制）

在 Blender 中放置空物体（Empty），按名字前缀区分用途，随 GLB 导出为没有网格的节点；`Model` 加载时收集这些节点的世界矩阵：

| 前缀 | 示例 | 引擎中的用途 |
|---|---|---|
| `LIGHT_` | `LIGHT_sconce_W3`、`LIGHT_fountain_0` | 自动生成点光源；名字后缀查表得到颜色 / 半径 / 闪烁类型 |
| `PATH_` | `PATH_fox_00` … `PATH_fox_11` | 按序号连成狐狸巡游路径（Catmull-Rom 样条） |
| `STOP_` | `STOP_fox_03` | 狐狸到此停步，播放 Survey 张望 |
| `CAM_` | `CAM_1_entrance`、`CAM_2_fountain` | 机位预设（Empty 的 −Z 轴即相机朝向） |
| `EMBER_` | `EMBER_sconce_W3` | 火星发射点（只放在灯火附近） |

这样在 Blender 里一次布景，灯光、路径、机位就全部对齐，**发光模型和点光源位置自然一致**，不需要人工抄坐标。

**导出文件划分**（全部放在 `code/resources/models/courtyard/`）：
- `courtyard_static.glb`：建筑、地面、喷泉、植物（按区域合并网格）
- `courtyard_markers.glb`：只包含 Empty（也可以并入 static，单独放一个文件便于反复调整）
- `lantern.glb`：灯具单件，程序在每个 `LIGHT_sconce_*` 处实例化
- 狐狸继续使用 `khronos/Fox.glb`
- 原始下载包和 `.blend` 工程放在 **`FinalProject/art_src/`**（不在 `code/` 内，不会被打包）

## A5. 预算与量化验收

| 指标 | 上限 / 目标 |
|---|---|
| 全场景三角形数 | ≤ 1.5 M |
| 每帧 draw call（网格 × 实例） | ≤ 800 |
| 单张贴图 | ≤ 2K（远景 1K）；法线贴图使用 OpenGL 约定（+Y） |
| `code/resources` 总体积 | ≤ 120 MB（目前厨房 + Khronos 素材约 35 MB） |
| 帧率（1080p，全部特效开启，RTX 4060 Laptop） | ≥ 120 FPS |
| 点光源 | ≤ 24（现有 `MAX_POINT_LIGHTS`），首版 4 盏，最终 12~16 盏 |
| 冷启动加载 | ≤ 8 s |

## A6. 需要提前修的引擎问题（代码中已确认）

| 问题 | 位置 | 修复 |
|---|---|---|
| 不支持 Alpha Mask | `gbuffer.frag` 没有 discard；`shadow_depth.*` 没有 UV | 读取 `AI_MATKEY_GLTF_ALPHAMODE/ALPHACUTOFF`，两个 Pass 都做裁剪 |
| 双面材质 | 全局背面剔除 | 读取 `AI_MATKEY_TWOSIDED`；按 Mesh 切换剔除；`gl_FrontFacing` 翻转法线 |
| 阴影范围写死 | `Renderer.cpp:231-233`（中心点固定，`ortho ±5.4`） | 由场景提供 AABB；在光空间紧包围拟合，并做 texel snapping |
| 位置精度 | `Renderer.cpp:154` 用的是 `RGBA16F` | 改为 `GL_RGBA32F` |
| 场景切换写死 | `main.cpp` 中的 `sceneIdx==0` 分支和两套 Preset 数组 | 抽象出 `IScene` 接口 |
| 月球/边缘行者残留 | `models/moon/`（107.5 MB）、`textures/moon_scene/`、`skybox/space/`、`MoonScene.*`、`EarthRenderer.*`、`earth*` 着色器 | 已确认彻底放弃，T00/T01 全部移出 `code/` 到 `_archive/moon/`，并同步把 `Skybox.cpp` 改为只加载 3 套天空盒 |

---

# B 部分 · Codex 执行简报

## B0. 交给 Codex 的启动提示词（直接复制）

```text
你在 d:\ComputerGraphics\FinalProject 中工作，这是一个已经可以运行的 OpenGL 3.3 延迟渲染 PBR 项目
（C++17 / CMake / VS2022，GLFW + GLAD + GLM + stb + ImGui + Assimp 5.4）。
任务：彻底移除已放弃的边缘行者（月球）场景，新增「暮光庭院」作为主场景，并保留「温馨厨房」作为第二场景。
请先完整阅读 codex_plan.md 和 codex_plan_detailed.md，然后严格按 B 部分的任务卡顺序执行。

硬性规则：
1. 不要重写渲染管线，只做任务卡列出的增量修改；厨房场景必须始终可以运行。
2. 每张任务卡完成后：build.ps1 编译通过 → 运行冒烟测试 → git commit（消息以卡号开头，例如 "T03: ..."）。
3. 到达 Gate 时停下来，向用户汇报：完成了什么、截图路径、FPS、遗留问题。得到确认后再继续。
4. 不要删除文件。需要移除的移到 FinalProject/_archive/，原始素材放 FinalProject/art_src/。
5. 每下载一项素材，都在 ASSETS.md 中登记：名称 / 作者 / 链接 / 许可 / 改动；只使用 CC0 或 CC-BY 素材；
   不要把 Sponza 的模型或贴图放进 code/。
6. 不要复制外部仓库的代码；公式参考 LearnOpenGL，代码自己写。
7. 遇到无法解决的问题（素材缺失、许可不明、需要联网或账号），停下来询问，不要擅自换方向。
```

## B1. 常用命令

```powershell
# 编译（Release）
powershell -ExecutionPolicy Bypass -File build.ps1
# 冒烟测试（必须在 exe 所在目录运行，shaders/ 和 resources/ 使用相对路径）
Push-Location build\Release; .\CGFinalProject.exe --scene kitchen --smoke-test; Pop-Location
Push-Location build\Release; .\CGFinalProject.exe --scene courtyard --smoke-test; Pop-Location
# 自动截图（T06 完成后可用）
Push-Location build\Release; .\CGFinalProject.exe --capture-courtyard ..\..\demo\_wip; Pop-Location
# 打包
powershell -ExecutionPolicy Bypass -File build.ps1 -Package
```

## B2. 阶段与关卡

```mermaid
flowchart LR
    P0["P0 安全基线<br/>T00"] --> P1["P1 引擎准备<br/>T01-T06"]
    P1 --> G1{"Gate 1<br/>灰模庭院"}
    G1 --> P2["P2 素材与拼装<br/>T07-T10"]
    P2 --> G2{"Gate 2<br/>黄昏首图"}
    G2 --> P3["P3 光照与动画<br/>T11-T14"]
    P3 --> G3{"Gate 3<br/>15 张截图 + 性能"}
    G3 --> P4["P4 加分项与打磨<br/>T15-T18"]
    P4 --> G4{"Gate 4<br/>功能冻结 12/14"}
    G4 --> P5["P5 交付<br/>T19-T21"]
```

| 阶段 | 计划日期 |
|---|---|
| P0 + P1 → Gate 1 | 12/11 |
| P2 → Gate 2 | 12/12 |
| P3 → Gate 3 | 12/13 |
| P4 → Gate 4 | 12/14 |
| P5 | 12/15 ~ 12/17 |

---

## B3. 任务卡

### P0 · 安全基线

**T00 · 版本控制与彻底清理边缘行者残留**
- 执行 `git init`；`.gitignore` 包含：`build/`、`release/`、`*.pdb`、`art_src/`、`_archive/`、`demo/_wip/`。
- **彻底移走边缘行者（月球）相关资源与外围文件**（统一移入 `_archive/moon/`，避免进入 `code/` 和 `release/`）：
  - 资源：`code/resources/models/moon/`（107.5 MB）、`code/resources/textures/moon_scene/`（6.1 MB）、`code/resources/skybox/space/`
  - 根目录临时物：`demo_moon/`、`demo_moon_hq/`、`大卫露西.png`
  - 工具脚本：`tools/autorig_custom_glb.py`、`tools/enhance_hq_faces.py`、`tools/generate_moon_assets.py`、`tools/ref_crops/`
- 先做厨房场景基线编译与冒烟测试（注意：移走 `skybox/space/` 时同步把 `Skybox.cpp` 中的 `names[4]` 改为只加载 `sunset / morning / night` 三套），将厨房 FPS 写入 `docs/baseline.txt`。
- **验收**：首次提交成功；`code/resources` 体积减少约 114 MB；厨房场景正常启动。

### P1 · 引擎准备（不依赖新素材）

**T01 · 剥离月球代码 + IScene 抽象**
- 彻底移出月球/地球渲染代码到 `_archive/moon/src/` 与 `_archive/moon/shaders/`：`MoonScene.h/.cpp`、`EarthRenderer.h/.cpp`、`earth.vert/.frag`、`earth_halo.vert/.frag`。
- 清理 `main.cpp` 中所有月球残留（`kMoonPresets`、`--capture-moon`、ImGui 月球选项）。
- 新建 `src/IScene.h`，提供以下接口：
  `init / update / drawOpaque / drawForward / environment(preset,t) / pointLights(preset,t) / shadowBounds() / cameraPresets() / onGui() / name()`。
- `CozyKitchenScene` 改为继承 `IScene`；`main.cpp` 改用 `std::vector<std::unique_ptr<IScene>>`（默认 0=暮光庭院，1=温馨厨房）；首次切换到某个场景时才调用 `init`。
- 新增 `CourtyardScene`，先放一个平面和几个立方体作为占位；`--scene courtyard` 可以启动。
- **验收**：全仓库搜索 `MoonScene` / `EarthRenderer` / `David` / `Lucy` 无代码残留；厨房场景画面、FPS 与基线一致（±5%）；两场景可来回切换。

**T02 · Alpha Mask + 双面**
- `MaterialPBR` 增加 `int alphaMode`（0 Opaque / 1 Mask / 2 Blend，Blend 按 Mask 处理）、`float alphaCutoff = 0.5`、`bool doubleSided`。
- `gbuffer.frag`：`if (uAlphaMask == 1 && albedo.a < uAlphaCutoff) discard;`；双面材质用 `gl_FrontFacing` 翻转 N。
- `shadow_depth.vert/.frag`：传入 `aTexCoord`，绑定 albedo，用同一阈值 discard。
- `Mesh::draw`：按 `doubleSided` 切换 `GL_CULL_FACE`。
- **验收**：在占位场景里放 Poly Haven `fern_02`（或任意 MASK 叶片），叶片和它的阴影都没有矩形底板。

**T03 · gPosition 改为 32F**
- 修改 `Renderer.cpp` 的 `createFramebuffers`。
- **验收**：在 20 m 尺度的占位场景中，SSAO 调试视图（F8 或面板切换）没有条纹。

**T04 · 阴影拟合**
- `Renderer::render` 接收 `ShadowFit{min,max}`；把 AABB 的 8 个角点变换到 `lightView` 空间求 min/max 得到 ortho；near/far 留 2 m 余量；把 ortho 原点按 `worldUnitsPerTexel` 取整对齐。
- 厨房场景返回原来的范围，保证画面不变。
- **验收**：占位庭院（24 m × 18 m）四角都有阴影；相机平移时阴影边缘不闪。

**T05 · Marker 节点读取**
- `Model` 增加 `std::vector<std::pair<std::string, glm::mat4>> markers;`：递归遍历 `aiNode` 时，把名字以 `LIGHT_ / PATH_ / STOP_ / CAM_ / EMBER_` 开头的节点和它的全局矩阵存下来（同时把 `globalInverseTransform` 等变换考虑进去）。
- 提供辅助函数：`markersWithPrefix(prefix)`，按名字排序后返回。
- **验收**：在测试 GLB 中放 3 个 Empty，启动时打印出的坐标与 Blender 中一致（注意 Z-up 转 Y-up）。

**T06 · 自动截图**
- 参考现有的 `--capture-gallery` 逻辑，新增 `--capture-courtyard <dir>`：依次遍历 `cameraPresets() × 3 个时段`，每组预热 30 帧后截图，命名为 `cam{i}_{preset}.png`，最后额外输出一张 G-Buffer 四宫格。
- **验收**：一条命令生成 ≥ 15 张截图后自动退出。

> **🚦 Gate 1**：使用 Blender 灰模（按 A3 尺寸，只用立方体、圆柱和拱形，导出为 `courtyard_static.glb` + markers），在引擎中跑出 5 个机位截图，并附 FPS。由用户确认比例和构图。

### P2 · 素材与拼装

**T07 · 素材下载与台账**
- 首批（全部来自 Poly Haven，CC0，直接选 **2K glTF** 下载）：`modular_fort_01`（拱、墙、柱模块）、`cobblestone_floor_001`（地砖贴图）、`Lantern_01`、`planter_pot_clay`、`fern_02`；喷泉候选为 Sketchfab 中世纪石泉（**下载前核对许可，CC-BY 要登记作者**）。
- 天空盒复用现有的 `sunset / morning / night`。如果要换 HDRI，用 Blender 或脚本转成 6 张 `px/nx/py/ny/pz/nz` 的 PNG（每面 1024²）。
- 原始包放在 `art_src/downloads/`，在 `ASSETS.md` 中登记。
- **需要联网**；无法下载时停下来，列出需要用户手动下载的链接。

**T08 · 单跨试导入**
- 在 Blender 中用 `modular_fort_01` 拼出 **一跨**拱廊（2 根柱 + 1 道拱 + 一段内墙 + 地面），加 1 盏灯和 1 盆植物。
- Blender 整理清单：Apply Scale/Rotation；原点放在构件底部；检查法线朝外（Recalculate Outside）；贴图分辨率改为 1K~2K；材质只用 Principled BSDF；叶片材质的 Blend Mode 设为 **Alpha Clip**。
- glTF 导出设置：格式 GLB、`+Y Up`、Apply Modifiers、导出 Tangents、导出自定义属性关闭、Materials = Export；**Empty 要一起导出**。
- **备选路线**（没有 Blender MCP 时）：`blender -b art_src/courtyard.blend -P tools/export_courtyard.py`，脚本按集合（Collection）导出 static / markers / lantern 三个文件。
- **验收**：引擎中这一跨的尺寸与 A3 一致，贴图、法线、阴影正常，石墙不呈金属感（检查 Rough/Metal 调试视图，metal 应约等于 0）。

**T09 · 庭院拼装**
- 按 A3 尺寸用阵列或复制铺出两侧各 6 跨、入口拱门、尽端墙；用藤蔓和植物打破重复；**看不见的背面不用补模型，但要保证 5 个机位都看不到空洞**。
- 静态网格按区域合并（入口 / 西廊 / 东廊 / 尽端 / 内院）以减少 draw call；导出前检查三角形总数 ≤ 1.5 M。
- 放置全部 Marker：`LIGHT_*` 先放 4 个，`PATH_fox_*` 12 个，`STOP_*` 3 个，`CAM_*` 5 个，`EMBER_*` 跟随灯位。

**T10 · 喷泉、灯具与道具**
- 喷泉放在 (0, 0, 2)；`lantern.glb` 由程序在每个 `LIGHT_sconce_*` 处实例化，灯芯材质的 emissive 与点光源颜色一致。
- 陶盆、蕨类放在前景墙边，每个回廊段放 1~2 组。

> **🚦 Gate 2（黄昏首图）**：交付 `cam1_sunset.png`（入口拱门下看向喷泉）+ 5 机位截图 + FPS + 三角形数 / draw call 数。由用户确认美术风格后，再进入 P3。

### P3 · 光照与动画

**T11 · 时段预设**
- `CourtyardScene::environment(preset)` 实现清晨 / 黄昏 / 夜晚三套：太阳方向（黄昏为西南方向、仰角 12°）、颜色、强度、天空 / 地面环境光、曝光建议值。
- 切换时 1.5 s 内平滑插值（`EnvironmentLighting` 逐字段 lerp）；天空盒在 `skybox.frag` 中用 `uSkyboxB + uBlend` 混合两张 cubemap。
- **验收**：黄昏时尽端墙被照亮、内院有斜向柱影；夜晚以暖色灯火为主，天空保持冷蓝。

**T12 · 灯火**
- 由 `LIGHT_*` 生成点光源，名字后缀查表：`sconce`（2700K 暖黄，半径 5 m）、`fountain`（2200K，半径 6 m）。
- 闪烁：`I = base * (0.82 + 0.13*noise(t*6+seed) + 0.05*noise(t*19+seed))`；灯具 emissive 跟随同一系数。
- 三套时段的光源倍率：清晨 0、黄昏 0.6、夜晚 1.3；先 4 盏，确认构图后扩到 12~16 盏。
- ImGui 中提供逐盏灯的颜色 / 半径 / 倍率滑块，以及“打印当前参数”按钮，方便把调好的值写回代码。

**T13 · 狐狸巡游**
- 参考 `Scene.cpp` 中现有的路径点逻辑，改为读取 `PATH_fox_*`：Catmull-Rom 闭合样条 + 弧长查表实现匀速；朝向沿切线、用 slerp 平滑转身；到 `STOP_*` 时切到 Survey 片段，2.5 s 后恢复 Walk。
- 切换片段时做 0.3 s 交叉淡入淡出（`Animator` 增加双片段采样：T/S 用 lerp，R 用 slerp）。
- **验收**：脚底贴地（y 与地面误差 < 2 cm），转弯时不突然变向，不穿柱子。

**T14 · 火星**
- 复用 `SteamSystem` / `AtmosphereFX` 的结构，新建 `EmberSystem`：在每个 `EMBER_*` 处发射，加法混合，HDR 颜色 > 1 以触发 Bloom；只在黄昏和夜晚开启。

> **🚦 Gate 3**：`--capture-courtyard` 生成 15 张截图；同时提供 1080p 下三套时段的 FPS 和帧耗时，以及厨房场景的回归截图。

### P4 · 加分项与打磨（按顺序做，12/14 晚上到点就停）

| 卡号 | 内容 | 工时 | 说明 |
|---|---|---|---|
| T15 | GPU 分 Pass 计时（`glQueryCounter`，双缓冲） | 1 h | 报告中的性能表格数据来源 |
| T16 | 电影运镜：按 `CAM_*` 顺序做样条插值，C 键播放 60 s | 1.5 h | 录制演示视频用 |
| T17 | 屏幕空间体积光（黄昏阳光穿过拱门） | 2 h | 视觉提升最明显 |
| T18 | 喷泉水面：法线贴图双层滚动 + 菲涅耳反射天空盒（前向 Pass） | 2 h | 让喷泉成为视觉中心 |

> **🚦 Gate 4（功能冻结）**：Release 版连续运行 10 分钟不崩溃；走完 A7 检查清单；之后只修 bug，不再加功能。

### P5 · 交付

**T19 · 截图与视频素材**：在 `demo/` 中放置同机位、同曝光的开关对比图（PBR / Blinn-Phong、SSAO 开 / 关、阴影开 / 关、G-Buffer 四宫格），以及 5 张主图。视频由用户录制，Codex 提供运镜和截图脚本。
**T20 · README**：项目简介、管线图、功能对照 PDF 的清单、实现说明（Alpha Mask、阴影拟合、Marker 机制、样条巡游、动画混合）、快捷键、性能表、**原创工作 vs 已有渲染器 vs 第三方素材**三栏边界说明、ASSETS 署名。
**T21 · 打包**：修改 `build.ps1 -Package`，确保不会复制 `art_src/`、`_archive/` 或月球资源；把 `release/` 复制到新路径后双击，验证两套场景、贴图、动画、切换都正常；记录压缩包体积。

---

## A7. 环绕检查清单（Gate 2 / Gate 4 时使用）
- [ ] 从入口出发自由飞行绕庭院一周：没有悬空物体、穿墙、贴图丢失，阴影不会突然消失
- [ ] 5 个机位都看不到模型背面的空洞或接缝
- [ ] 叶片和藤蔓没有矩形底板，它们的阴影也没有
- [ ] 石材 metal ≈ 0（Rough/Metal 调试视图）
- [ ] 灯具发光位置 = 点光源位置；火星只出现在灯附近
- [ ] 狐狸脚底贴地、不穿柱
- [ ] 厨房场景回归截图与基线一致

## A8. 风险与降级

| 风险 | 降级方案 |
|---|---|
| 12/12 晚 Gate 2 未通过（拼装超时） | 只做单侧回廊 + 尽端墙，另一侧用墙面封闭；首图构图不变 |
| `modular_fort_01` 风格或比例不合适 | 换 Poly Haven 建筑库中其他石质模块，或用 ambientCG 石材贴图 + 自建拱形网格 |
| 喷泉许可不明 | 用 Blender 自建（圆柱 + 倒角 + 石材贴图），约 1 h |
| 体积光 / 水面没有按时完成 | 直接放弃，不影响冻结 |
| Blender MCP 不可用 | 使用 B3-T08 的命令行脚本路线 |
