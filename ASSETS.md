# 第三方素材与原创资产台账（ASSETS.md）

> 本文记录「暮光庭院（Twilight Courtyard）」与「温馨厨房（Cozy Kitchen）」两个场景使用的全部第三方开源素材及其协议、作者、原始链接与本地处理方式。Poly Haven 原始下载包保存在 `art_src/downloads/`（不进入 `code/` 与 `release/`），运行时仅保留优化后的 GLB / 贴图与天空盒。

---

## 一、暮光庭院的 Poly Haven 环境素材（CC0，不含骨骼角色）

| 资产名称 | 类型 | 作者 | 原始链接 | 协议 | 协议链接 | 用途与改动说明 |
|---|---|---|---|---|---|---|
| **Lantern 01** (`Lantern_01`) | 3D 模型（1K glTF） | Rajil Jose Macatangay | https://polyhaven.com/a/Lantern_01 | CC0 1.0 Universal | https://polyhaven.com/license | 柱廊壁灯本体；在 Blender 中规范原点/朝向、将透明玻璃片替换为暖色自发光灯芯并挂接于 `LIGHT_sconce_*`，打包为 `lantern.glb` |
| **Planter Pot Clay** (`planter_pot_clay`) | 3D 模型（1K glTF） | Amal Kumar | https://polyhaven.com/a/planter_pot_clay | CC0 1.0 Universal | https://polyhaven.com/license | 前景入口与回廊石砖旁的陶土花盆；在 Blender 中规范底部原点并导出为 `planter_pot.glb` |
| **Fern 02** (`fern_02`) | 3D 模型（1K glTF） | Rob Tuytel, Rico Cilliers | https://polyhaven.com/a/fern_02 | CC0 1.0 Universal | https://polyhaven.com/license | 陶盆与石墙边缘的蕨类绿植；确认 Alpha Mask 与双面材质设置，打包为 `fern.glb` |
| **Cobblestone Floor 001** (`cobblestone_floor_001`) | PBR 贴图（2K） | Rob Tuytel | https://polyhaven.com/a/cobblestone_floor_001 | CC0 1.0 Universal | https://polyhaven.com/license | 内院与回廊石砖地面的 Base Color / OpenGL Normal (`nor_gl`) / ARM (`AO/Roughness/Metallic`) |
| **Medieval Blocks 03** (`medieval_blocks_03`) | PBR 贴图（2K） | Rob Tuytel | https://polyhaven.com/a/medieval_blocks_03 | CC0 1.0 Universal | https://polyhaven.com/license | 拱廊墙体、门拱、檐口、尽端墙与外廊墙面的风化石材 PBR 贴图 |
| **Stone Wall** (`stone_wall`) | PBR 贴图（2K） | Dario Barresi, Charlotte Baglioni | https://polyhaven.com/a/stone_wall | CC0 1.0 Universal | https://polyhaven.com/license | 石柱、拱券饰边、喷泉基座与石阶的浅色雕刻石材 PBR 贴图 |
| **Castle Wall Slates** (`castle_wall_slates`) | PBR 贴图（2K） | Rob Tuytel | https://polyhaven.com/a/castle_wall_slates | CC0 1.0 Universal | https://polyhaven.com/license | 矮墙压顶、柱础、石墩与深色石材收边 PBR 贴图 |
| **Satara Night (No Lamps)** (`satara_night_no_lamps`) | 2K HDRI | Greg Zaal | https://polyhaven.com/a/satara_night_no_lamps | CC0 1.0 Universal | https://polyhaven.com/license | 早期夜景天空盒参考源；最终版本已升级为本项目原创程序化 2048² 星空立方体贴图（`tools/generate_crisp_night_sky.py`） |
| **Kloppenheim 02** (`kloppenheim_02`) | 2K HDRI | Greg Zaal | https://polyhaven.com/a/kloppenheim_02 | CC0 1.0 Universal | https://polyhaven.com/license | 黄昏暮色天空盒烘培参考源（`code/resources/skybox/sunset/` 升级选项） |

> 说明：本场景以经典的 Sponza 中庭构图（中轴、双侧柱廊、露天内院）作为建筑比例参考，**未使用任何 Sponza 模型或贴图**（规避 CryEngine Limited License 限制）。

---

## 二、双场景共用骨骼角色与厨房静物（Khronos glTF-Sample-Assets）

| 资产名称 | 类型 | 来源链接 | 协议 | 用途说明 |
|---|---|---|---|---|
| **Fox** (`Fox.glb`) | 骨骼动画模型（24 骨骼 / 3 动画片段） | https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/Fox | PixelMannen 模型（2014，CC0）<br>tomkranis 绑定和动画（2014，CC BY 4.0）<br>@AsoboStudio 与 @scurest 转换为 glTF（2017，CC BY 4.0） | 厨房狐狸与庭院的第二只巡逻狐狸共用 `code/resources/models/khronos/Fox.glb`。原文件未改动，场景分别控制位置、缩放和动作。庭院喷泉边的理毛赤狐为独立原创模型 |
| **Avocado** (`Avocado.glb`) | 静态 PBR 模型 | https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/Avocado | CC0（Microsoft，2017） | 温馨厨房中岛台静物道具 |
| **WaterBottle** (`WaterBottle.glb`) | 静态 PBR 模型 | https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/WaterBottle | CC0（Microsoft，2017） | 温馨厨房金属/粗糙度 PBR 道具 |
| **BarramundiFish** (`BarramundiFish.glb`) | 静态 PBR 模型 | https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/BarramundiFish | CC0（Microsoft，2017） | 温馨厨房案板静物道具 |
| **SheenChair** (`SheenChair.glb`) | 静态 PBR 模型 | https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/SheenChair | CC0（© 2020 Wayfair, LLC，Eric Chadwick 制作） | 温馨厨房餐椅 |

---

**Fox 署名与改动记录**  依据 [Khronos Fox 版权说明](https://github.com/KhronosGroup/glTF-Sample-Assets/blob/main/Models/Fox/README.md#legal)，PixelMannen 制作模型（2014，CC0），tomkranis 完成绑定与动画（© 2014，CC BY 4.0），@AsoboStudio 和 @scurest 完成 glTF 转换（© 2017，CC BY 4.0）。`Survey`、`Walk`、`Run` 为原始动作。项目新增的路径、停留逻辑、动作混合及调试面板属于运行时代码。分发时请保留此署名和协议链接。

上述 Khronos 示例文件按原模型引入。许可全文见 [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) 和 [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)。

## 三、自建资产与渲染代码
- **暮光庭院建筑、精细大理石雕砌与镂空彩绘穹顶**（`tools/export_courtyard.py` → `art_src/courtyard.blend` → `courtyard_static.glb` / `courtyard_markers.glb`；彩绘玻璃前向着色彩色花窗见 `code/src/StainedGlassDome.cpp` + `code/shaders/stained_glass.frag`）：由本项目在 Blender 中按 12×22 m 尺度自主建模，离线程序化合成卡拉拉金脉白大理石与深棕大理石 PBR 贴图（BaseColor / Tangent Normal / ARM），构建 16 槽古典凹槽大理石柱、24 柱雕花喷泉、黑白大理石镶嵌黄铜罗盘铺装及正上方 16 肋石质青铜穹顶与实时半透明玫瑰花窗彩绘玻璃。
- **2048² 高精程序化星空夜景天空盒**（`tools/generate_crisp_night_sky.py` → `code/resources/skybox/night/`）：原创 3D 球面无缝生成，含银河星云与暗尘带、约 2.3 万颗 Moffat 望远镜点扩散黑体色温星点，以及与夜月光向对齐的盈凸月与月晕。
- **暮光庭院高精度坐姿理毛赤狐**（`tools/build_grooming_fox.py` → `art_src/fox_groom/fox_groom.blend` → `code/resources/models/courtyard/fox_groom.glb`）：由本项目在 Blender 4.5 中通过 3.6 mm 体素融合雕刻建模（46,726 三角面、凹耳廓、内嵌琥珀虹膜眼球、湿润鼻头、细腻胡须与蓬松白尖大尾）、Cycles 烘焙 1K 3D 程序化毛发 PBR 贴图（BaseColor / Tangent Normal / ARM）、装配 18 骨骼与拓扑平滑蒙皮权重，并编排 `Groom`（10 s 抬爪舔毛 + 机警张望 + 侧身梳毛）与 `IdleAlert`（5 s 呼吸摆尾）两套自然流畅骨骼动画。
- **温馨厨房主体几何与程序化贴图**（`tools/generate_kitchen_assets.py` → `cozy_kitchen.obj`）：原创程序化建模。
- **OpenGL 3.3 延迟 PBR 渲染引擎与全部 GLSL 着色器**（`code/src/`、`code/shaders/`）：基于项目已有管线迭代。[Shader.h](code/src/Shader.h) 的程序封装改编自 Joey de Vries 的 [LearnOpenGL](https://learnopengl.com/Getting-started/Shaders)（[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)），按本项目的加载、报错与 uniform 接口调整。
