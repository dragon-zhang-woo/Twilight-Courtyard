# OpenGL 3.3+ RTX Ultra 双场景延迟 PBR 渲染器（赛博朋克月球 & 温馨厨房）

中山大学计算机图形学期末大作业（方向一：用 OpenGL 搭建并渲染一个场景）。本项目使用 **OpenGL 3.3 Core** 可编程渲染管线与 C++17，强制调用 **NVIDIA RTX 4060** 独显，内置两套完整场景（ImGui 一键实时切换）：

1. **《赛博朋克：边缘行者》月球望地球（默认启动场景）**：大卫（霓虹黄夹克 + 白色上臂反光条 + 高领 + 刺猬头）与露西（白色露肩短夹克 + 背部四孔接口 + 深紫紧身衣 + 粉紫渐变冰蓝波波头）并肩坐在陨石坑月面上，伴随**骨骼绑定呼吸与温柔转头互望动画**，眺望正前方使用 NASA 2K 贴图渲染的**自转巨型地球**（独立漂移云层 + 云影 + 海洋高光 + 夜面城市灯光 + 瑞利大气蓝光晕），支持 **经典蓝地球 / 超梦霓虹 / 月食夜景** 三种氛围与经典台词底座开关。
2. **温馨厨房（Cozy Kitchen）**：L 型精装厨房微缩场景，含 Khronos PBR 道具、`Fox.glb` 巡游骨骼动画、三套昼夜天空盒、14 盏室内暖色点光源、灶台热气蒸汽与窗边体积阳光光束。

## 已实现功能清单

| 功能模块 | 实现细节 |
|---|---|
| **Assimp 静态模型加载** | 统一 `Model` / `Mesh` 加载器，同时支持 `.obj`/`.mtl` 与 `.glb`（glTF 2.0 内嵌 PBR 贴图与节点层级变换），加载温馨厨房主体及 Khronos 官方 PBR 道具（`Avocado.glb`、`WaterBottle.glb`、`BarramundiFish.glb`、`SheenChair.glb`） |
| **Assimp 骨骼动画加载** | 加载 `Fox.glb`（24 根骨骼、3 段动画：`Survey` / `Walk` / `Run`），CPU 递归遍历骨骼树并执行四元数球面插值（`slerp`），GPU 顶点蒙皮同时作用于 **G-Buffer 几何通道**与 **Shadow Map 深度通道**；小狐狸在厨房地毯上自动巡游并不时停下张望 |
| **天空盒背景** | 6 面立方体贴图（`GL_TEXTURE_CUBE_MAP` + Mipmap），内置 **暖阳黄昏 / 清晨阳光 / 温馨夜晚** 三套大气天空盒，透过大厨房木格窗实时呈现 |
| **交互摄像机** | 支持 **Orbit 环绕模式**（左键拖动旋转、右键平移、滚轮缩放）与 **Free-Fly 自由漫游模式**（WASD/QE 走入厨房近距离观察），支持 `1`–`5` 一键切换预设机位 |
| **Shadow Map 阴影** | **4096×4096** 高精度方向光深度缓冲 + 法线偏移去阴影痤疮 + **16 采样旋转泊松盘（Poisson Disk）软阴影**，阳光穿过窗格木棂在地板和中岛上投射细腻窗格光影，动态骨骼动画角色同样投射实时阴影 |
| **延迟渲染（Deferred Shading）** | 4 通道浮点 MRT G-Buffer（WorldPos / Normal+AO / Albedo+Roughness / Emissive+Metallic），单次光照 Pass 高效支持 **14 盏室内暖色点光源**（3 盏吊灯、4 盏橱柜/置物架底灯、抽油烟机灯、闪烁灶火、烤箱暖光、闪烁餐桌蜡烛、窗户天光反弹）；内置 **8 种** G-Buffer / Shadow / SSAO 调试可视化视图 |
| **SSAO 环境光遮蔽（RTX Ultra）** | 全分辨率 **32 采样半球 SSAO**（4×4 随机旋转核）+ **法线/深度边缘保持双边滤波**，为橱柜、墙角、桌面餐具及小狐狸脚底提供真实柔和的接触阴影 |
| **Blinn-Phong 与 PBR 实时切换** | 光照 Pass 支持一键切换传统 **Blinn-Phong** 与 **Cook-Torrance PBR**（GGX 法线分布 + Smith 几何遮蔽 + Schlick 菲涅尔 + 室内暖色混合天空盒 IBL）；配合 **1024×1024 PBR 贴图 + 16× 各向异性过滤** |
| **温馨氛围与后处理（拓展）** | 浮点 HDR 帧缓冲 + 10-Pass Ping-Pong 高斯模糊 **Bloom 泛光** + **ACES 电影级色调映射** + **NVIDIA FXAA 抗锯齿** + Gamma 2.2；铜汤锅上方**热气蒸汽粒子** + 窗边**体积阳光光束与浮尘微粒**；导出 `NvOptimusEnablement` 强制调用 **RTX 4060** 独显（实测 1280×720 全特效 **~309 FPS**）；**ImGui 实时调参控制台** |

## 目录结构

```text
FinalProject/
├── code/              # 完整 C++17 源码、GLSL 着色器、模型纹理资源与第三方库
│   ├── CMakeLists.txt
│   ├── src/           # main.cpp, Scene.*, Renderer.*, Model.*, Skybox.*, SteamSystem.*, Texture.*, Camera.h, Shader.h
│   ├── shaders/       # shadow_depth.*, gbuffer.*, deferred_lighting.frag, skybox.*, steam.*, bloom_blur.frag, post_process.frag
│   ├── resources/     # models/ (kitchen + khronos), textures/ (PBR Albedo/Normal/ORM), skybox/ (sunset/morning/night)
│   └── external/      # GLFW 3.5.1, GLAD, GLM, stb_image, Dear ImGui 1.91.8, Assimp 5.4.3
├── release/           # 可直接双击运行的 Release 成品（CGFinalProject.exe + assimp-vc143-mt.dll + shaders/ + resources/）
├── demo/              # 实拍效果图集（日落/清晨/夜晚、特写、PBR vs Blinn-Phong 对比、G-Buffer 调试图）
├── tools/             # 资产与依赖构建脚本（generate_kitchen_assets.py, build_assimp.ps1）
└── README.md
```

## 操作说明

- **鼠标左键拖动**：旋转视角（Orbit 模式绕厨房旋转；Free-Fly 模式自由环顾）
- **鼠标滚轮**：缩放拉近 / 推进
- **鼠标右键拖动**：平移观察焦点
- **W / A / S / D / Q / E**：移动相机 / 漫游厨房
- **数字键 `1`–`5`**：切换预设机位（全景 / 中岛烛光 / 灶台热气 / 窗边水槽 / 骨骼动画小狐狸）
- **`TAB` 键**：显示 / 隐藏 ImGui 控制面板（录屏截图时可一键隐藏）
- **`ESC` 键**：退出程序

## 编译与打包

```powershell
# 编译 Release 并同步打包到 release/
powershell -ExecutionPolicy Bypass -File build.ps1 -Config Release -Package

# 编译 Debug
powershell -ExecutionPolicy Bypass -File build.ps1 -Config Debug

# 批量渲染高清演示截图到 demo/
.\release\CGFinalProject.exe --capture-gallery .\demo
```

> 亦可使用 Visual Studio 2022 打开 `build/CGFinalProject.sln`，直接以 `Debug | x64` 或 `Release | x64` 调试运行。

## 参考与致谢

- 渲染管线结构与骨骼动画公式参考 [LearnOpenGL](https://learnopengl.com/)（CC BY 4.0）
- PBR 道具与骨骼动画模型（`Fox.glb`、`Avocado.glb`、`WaterBottle.glb`、`BarramundiFish.glb`、`SheenChair.glb`）来自 [KhronosGroup/glTF-Sample-Assets](https://github.com/KhronosGroup/glTF-Sample-Assets)
- 第三方开源库：GLFW、GLAD、GLM、Assimp、stb_image、Dear ImGui
