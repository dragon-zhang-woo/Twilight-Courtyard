# 暮光庭院 · OpenGL 场景搭建方案

> 选题一 · 方案 A 自选素材版｜2026 年 12 月 11 日整理｜提交截止时间为 12 月 17 日 24:00

**建议以 Sponza 的拱廊、中轴和天井为构图参考，用自选建筑模块搭出一座独立庭院。** 保留温馨厨房作为第二场景，复用现有 OpenGL 3.3 延迟渲染管线。先做出一张有说服力的黄昏实机全景，再扩展昼夜变化和动画。

本文补充 [原项目计划](PROJECT_PLAN.md)。以下素材均为候选，尚未定稿。现有工程的两个场景仍是月球和厨房。

## 1. 第一张画面怎么搭

主机位放在入口拱门下，透过拱门看向中央石砌喷泉。两侧柱廊向远处收拢，尽端用一面受夕阳照亮的石墙收住视线。天空保留冷蓝色，暖光集中在喷泉和两侧壁灯，暗处留出层次。

| 区域 | 布置方式 | 实机检查重点 |
| --- | --- | --- |
| 前景 | 拱门压住画面上沿，墙边放一盏灯和一组陶盆 | 石材法线、金属高光、近景贴图清晰度 |
| 中景 | 喷泉作为唯一视觉中心，周围留出一圈可通行的石砖路 | 柱影、底座接触阴影、石砖粗糙度变化 |
| 远景 | 用同一组柱、拱、墙重复拼接回廊，以局部藤蔓打破重复 | 侧面接缝、背面空洞、远处阴影截断 |
| 动态层 | 复用狐狸沿回廊行走，在灯下停步张望；火星只出现在灯火附近 | 脚底贴地、转弯自然、光源和发光模型位置一致 |

**首版范围**控制在一段可重复的拱廊、一座静态喷泉、一种地砖、一套灯具和少量绿植。先点亮 4 盏灯确认构图，再按需要扩到 12～16 盏。水面动画、第二层回廊和额外角色均可后置。

## 2. 自选素材清单

优先确定建筑和喷泉，两者决定整体比例与美术风格。每类先选一个候选，放进同一机位试拍后再补道具。

| 用途 | 优先查看 | 英文搜索词 |
| --- | --- | --- |
| 建筑与拱门 | [Poly Haven 模块化石堡](https://polyhaven.com/a/modular_fort_01)、[建筑模型库](https://polyhaven.com/models/architecture) | `stone archway`、`monastery cloister`、`modular medieval architecture` |
| 中央喷泉 | [Sketchfab 中世纪石泉](https://sketchfab.com/3d-models/medieval-fountain-empty-free-952a9c257db641229902c36abb97e8bc) | `medieval stone fountain`、`courtyard fountain` |
| 地砖与墙面 | [石砖地面](https://polyhaven.com/a/cobblestone_floor_001)、[ambientCG](https://ambientcg.com/)、[CGBookcase](https://www.cgbookcase.com/textures/)、[ShareTextures](https://www.sharetextures.com/) | `cobblestone`、`weathered limestone`、`mossy stone` |
| 壁灯与小道具 | [复古灯笼](https://polyhaven.com/a/Lantern_01)、[陶盆](https://polyhaven.com/a/planter_pot_clay)、[OpenGameArt 道具包](https://opengameart.org/content/medieval-props-pack) | `medieval lantern`、`wall sconce`、`terracotta pot` |
| 绿植 | [蕨类](https://polyhaven.com/a/fern_02)、[Poly Haven 植物库](https://polyhaven.com/models/nature/plants) | `climbing ivy`、`hanging vines`、`fern` |
| 光照参考 | [黄昏天空](https://polyhaven.com/hdris?environment=outdoor&pure_sky=true&time_of_day=sunrise%2Csunset)、[修道院回廊](https://polyhaven.com/a/bellapais_abbey_cloister) | `blue hour sky`、`sunset courtyard` |
| 动画角色 | 优先复用工程里的 [Fox.glb 来源及署名](https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/Fox) | `rigged animal`、`walk cycle` |

**其他素材库。** [Fab](https://www.fab.com/) 和 [BlenderKit](https://www.blenderkit.com/) 可补充写实道具。若整体改走风格化路线，可成套使用 [Quaternius 中世纪村庄](https://quaternius.com/packs/medievalvillage.html)、[Kenney 城堡](https://kenney.nl/assets/castle-kit) 或 [Poly Pizza](https://poly.pizza/)。写实主场景里尽量避免混入明显低多边形的近景模型。

### 下载前核对

- 运行时优先选 **`.glb` 或 `.gltf`**。用 Blender 整理 `.blend`、`.fbx`、`.obj` 后再导出。贴图先用 1K～2K，近景确有模糊再升至 4K。
- 优先选择含**基础色、OpenGL 法线和粗糙度贴图**的资源。核对金属度与环境遮蔽通道，避免石墙呈现金属光泽。
- 优先选 [Poly Haven](https://polyhaven.com/license) 和 [ambientCG](https://docs.ambientcg.com/license/) 的 **CC0 素材**。对 CC BY 素材记录作者、作品名、原始链接、许可链接和改动，汇总到 README。下载免费不代表允许把独立模型文件放进提交包。
- **Sponza 仅作构图参考。** [Khronos 的许可文件](https://github.com/KhronosGroup/glTF-Sample-Assets/blob/main/Models/Sponza/LICENSE.md) 将模型和贴图列在 CryEngine Limited License 下，CC BY 4.0 适用于元数据。如需直接打包模型，先核对对应条款。

## 3. 从 Blender 到 OpenGL

1. **先搭灰模。** 在 Blender 中统一以米为尺度，先用简单几何体确定门高、柱距和通道宽度。保存入口全景、喷泉近景、侧廊逆光、夜景灯火、狐狸跟拍五个机位的参考构图。
2. **先试一个模块。** 通过 Blender MCP 整理一跨拱廊、一盏灯和一盆植物，检查原点、缩放、法线和 UV。导出 GLB，在 OpenGL 中核对朝向、尺寸、贴图和阴影，再重复铺设。
3. **分开静态和动态内容。** 建筑、喷泉等固定构件按区域导出。灯具与角色单独保留，记录灯芯坐标和巡游路径，方便程序控制。建议将运行时模型放在 `code/resources/models/courtyard/`，工作用的 Blender 工程和原始下载包另存。
4. **先复用已有天空盒。** 清晨、黄昏、夜晚分别使用 `morning`、`sunset`、`night`。若换用全景 HDRI，先按 [Skybox.cpp](code/src/Skybox.cpp) 转为 `px/nx/py/ny/pz/nz` 六张 PNG，检查接缝和太阳方向。

## 4. 工程改动与验收

| 顺序 | 对应代码 | 需要完成的工作 |
| --- | --- | --- |
| 1 · 场景接入 | [main.cpp](code/src/main.cpp)、[Scene.cpp](code/src/Scene.cpp) | 新增庭院场景，替换月球入口、初始化、机位和截图逻辑。保留厨房，确认缺少旧月球资源也能启动。 |
| 2 · 植被遮罩 | [Model.cpp](code/src/Model.cpp)、[几何通道](code/shaders/gbuffer.frag)、[阴影通道](code/shaders/shadow_depth.frag) | 读取 glTF 的 `alphaMode` 和 `alphaCutoff`。对 MASK 材质在两个通道传递 UV 并使用相同阈值裁剪，检查叶片及其投影均无矩形底板。 |
| 3 · 阴影范围 | [Renderer.cpp](code/src/Renderer.cpp) | 当前方向光使用固定正交范围。按庭院在光源空间的包围盒调整投影，逐个检查五个机位的柱影和远端墙面。 |
| 4 · 光照与动画 | [延迟光照](code/shaders/deferred_lighting.frag)、[氛围效果](code/src/AtmosphereFX.cpp)、[狐狸动画参考](code/src/Scene.cpp) | 先调黄昏，再联动天空盒、主光和灯火。保留 PBR 与 Blinn-Phong 切换，用同机位对比 SSAO、阴影与 Bloom。 |

## 5. 展示与交付

| 日期 | 可检查的成果 |
| --- | --- |
| 12 月 11～12 日 | 确定素材来源与比例，完成一跨拱廊试导入和庭院全景。若拼装超时，优先做完整的单层回廊。 |
| 12 月 13～14 日 | 完成昼夜切换、狐狸巡游、五个机位。记录测试分辨率、显卡、帧率和帧耗时，录制约两分钟的实机演示。 |
| 12 月 15～16 日 | 整理同机位效果对比图、README、素材署名和答辩 PPT。讲清自主布局、已有渲染器和新增工作的边界。 |
| 12 月 17 日 | 在新目录验证发布包，预留压缩和邮件发送时间，当天 24:00 前提交。 |

**建议演示顺序**为黄昏全景 → 侧廊漫游 → 喷泉材质对比 → 夜景点灯与狐狸巡游 → G-Buffer 和阴影拆解 → 切换厨房。

- [ ] 从入口绕行一周，确认没有悬空物体、穿墙、贴图丢失或阴影突然消失。
- [ ] 录屏前关闭调试界面，保留同一机位、同一曝光下的效果开关对比图。
- [ ] 在打包前备份需要保留的发布文件。[build.ps1](build.ps1) 的 `-Package` 会重建 `release/`，并复制构建输出中的整个资源目录。检查旧月球大模型和原始素材包未被带入。
- [ ] 将 `release/` 单独复制到新路径，双击程序，验证两套场景、贴图、动画和切换功能。提交包包含 `code/`、`release/`、`demo/` 和 `README.md`，另备现场展示 PPT。
