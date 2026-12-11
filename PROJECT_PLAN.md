# 计算机图形学期末大作业（方向一：OpenGL 场景渲染）高分重构与冲刺计划

> **课程**：中山大学《计算机图形学》期末大作业（方向一：OpenGL 3.3+ 可编程渲染管线场景搭建与渲染）  
> **模式**：单人独立完成 | **渲染硬件**：NVIDIA GeForce RTX 4060 Laptop GPU  
> **制定日期**：2026-12-10 | **提交截止**：**2026-12-17 24:00**（剩余 7 天）

---

## 1. 战略调整与现有技术基线

### 1.1 为什么放弃“人脸建模”场景？
- 写实/二次元人脸在实时 OpenGL 管线中涉及次表面散射（SSS）、发丝透贴与微表情形变，极易出现“恐怖谷效应”与 360° 多视角穿帮；投入大量精力在美术修脸上，却对图形学核心评分项提升有限。
- **新策略**：全面转向**“零人脸、360° 无死角、高建筑/硬表面材质细节 + 多光源动态氛围 + 骨骼动画角色”**的场景，把已有 RTX 4060 延迟 PBR 管线的视觉表现力发挥到极致。

### 1.2 已完成并验证的底层引擎（无需重写）
项目工程位于 `d:\ComputerGraphics\FinalProject`，此前成果（温馨厨房 + 月球 v1）已完整备份在 `d:\ComputerGraphics\FinalProject_backup_v1`。当前引擎已 100% 原创实现并验证了全部基础与进阶加分项：

```mermaid
flowchart LR
    A["Assimp 静态 & 骨骼模型 (.obj / .glb)"] --> B["Pass 1: 4096 Shadow Map 深度图"]
    A --> C["Pass 2: MRT G-Buffer (Pos / Normal / Albedo+Rough / Emissive+Metal)"]
    C --> D["Pass 3: 全分辨率 32 采样 SSAO + 双边滤波"]
    B --> E["Pass 4: Deferred Lighting (PBR / Blinn-Phong 切换 + 24 点光源 + 16-tap Poisson 软阴影)"]
    C --> E
    D --> E
    E --> F["Pass 5: Forward 透明与氛围层 (Skybox / 粒子 / 光束)"]
    F --> G["Pass 6: 10-Pass Bloom + ACES ToneMapping + FXAA"]
    G --> H["ImGui 实时控制面板 & 8 种 G-Buffer 调试视图"]
```

- **基础必做项（已全覆盖）**：Assimp 静态模型加载、Assimp 骨骼动画（层级矩阵 + 四元数 `slerp`）、512×512 Cubemap 天空盒、Blinn-Phong 光照、360° 鼠标拖拽旋转与滚轮缩放交互相机、Shadow Map 阴影。
- **高分进阶项（已全覆盖）**：4 通道 `RGBA16F` 延迟渲染（支持 24 盏动态点光源）、Cook-Torrance PBR 与 Blinn-Phong 实时一键对比、32 采样 SSAO + 边缘保持双边滤波、Bloom 辉光 + ACES 色调映射 + FXAA、16× 各向异性过滤、8 种调试视图（Final / Albedo / Normal / WorldPos / Roughness-Metallic / Emissive / Shadow / SSAO）。
- **已保留可切换场景**：**温馨厨房（Cozy Kitchen）** 已实现 309 FPS 流畅运行，可作为双场景切换中的第二场景保留。

---

## 2. 三大高分“零人脸”候选场景方案

| 维度 | 方案 A：经典 Sponza 罗马庭院（**最稳推荐**） | 方案 B：开源素材自由拼装箱庭（创意感最强） | 方案 C：精修温馨厨房 + 硬表面 PBR 展厅（最省时） |
| :--- | :--- | :--- | :--- |
| **核心场景** | Khronos 官方 PBR **Sponza 中庭** + 自主布设 16 盏动态摇曳火盆/灯笼 + 火星与光尘粒子 | Sketchfab / Poly Haven / Quaternius 免费 CC0 建筑（中世纪酒馆 / 赛博霓虹街角 / 浮空岛）+ 3~5 个独立 PBR 道具拼装 | 升级现有 **温馨厨房**（替换 Poly Haven 写实铜锅/吊灯/家具）+ 增设 **科幻硬表面 PBR 展台**（头盔/国际象棋） |
| **骨骼动画（零人脸）** | 庭院中庭沿自定义路径巡逻的科幻机器人 `BrainStem` / 盔甲骑士 / 狐狸 `Fox` | 巡航无人机 / 机械狗 / 全罩骑士 / 奇幻动物 | 已有巡逻小狐狸 `Fox.glb` + 可选机械臂/机器人 |
| **光照与氛围** | 晴日 / 黄昏 / 深夜火光 三套天空盒与光照一键切换 | 夜景霓虹 / 暖色窗灯强对比，凸显 Bloom 与延迟多光源 | 晨光 / 夕阳 / 温馨夜景 室内多暖光源 + 蒸汽/丁达尔光束 |
| **图形学得分优势** | 学术界与老师最熟悉的黄金基准；拱门与石柱天然放大 **Shadow Map、SSAO、PBR 法线** 效果 | 视觉辨识度高、不易与同班撞车；多模型自主编排体现“场景搭建”工作量 | 金属/玻璃/陶瓷是 PBR + IBL 最强项，零穿帮风险 |
| **预计耗时** | **0.5 ~ 1 天** | **1 ~ 2 天** | **0.5 天** |
| **预计资产体积** | 约 20 ~ 60 MB（邮箱打包友好） | 约 30 ~ 60 MB（可控） | 约 15 ~ 30 MB（最轻量） |

> [!TIP]
> **优先推荐：方案 A（Sponza 罗马庭院主场景 + 保留「温馨厨房」双场景切换）**。既具备极高的学术专业度与视觉震撼力，又能通过双场景切换、动态火盆粒子与三套昼夜天空盒做到高辨识度，且能腾出充足时间打磨视频、报告与答辩 PPT。

---

## 3. 权威资源、开源场景与参考项目网址大全

### 3.1 图形学权威 PBR 场景与官方测试模型库（首选）
| 资源名称 | 网址 | 推荐资产与用途 | 许可说明 |
| :--- | :--- | :--- | :--- |
| **Khronos glTF-Sample-Assets（GitHub）** | https://github.com/KhronosGroup/glTF-Sample-Assets | 官方 glTF 2.0 标杆库：`Sponza`、`ABeautifulGame`（奢华象棋）、`DamagedHelmet`、`FlightHelmet`、`BrainStem`（骨骼机器人）、`Fox`（骨骼狐狸）、`CesiumMan` | CC0 / CC-BY（各模型目录内附 LICENSE） |
| **Khronos glTF 资产在线预览** | https://github.khronos.org/glTF-Assets/ | 可在浏览器中先 360° 预览效果再决定下载 | 同上 |
| **McGuire Computer Graphics Archive** | https://casual-effects.com/data/ | 图形学论文标准测试场景：`Crytek Sponza`、`Amazon Lumberyard Bistro`（欧式咖啡馆街景）、`Fireplace Room`、`San Miguel` | 各场景独立标注学术/CC 许可 |
| **Intel GPU Research Samples** | https://www.intel.com/content/www/us/en/developer/topic-technology/graphics-research/samples.html | 新版 4K 扫描级 PBR Sponza 及常春藤/窗帘/烛台扩展包 | 开源研究许可 |
| **NVIDIA ORCA** | https://developer.nvidia.com/orca | 电影/游戏级研究场景（`Bistro`、`Emerald Square` 等，多为 FBX） | CC-BY 4.0 等 |

### 3.2 免费高质量 3D 模型、箱庭、PBR 贴图与骨骼动画网站
| 网站名称 | 网址 | 特点与使用技巧 | 许可说明 |
| :--- | :--- | :--- | :--- |
| **Sketchfab** | https://sketchfab.com | 整套微缩箱庭（Diorama）最丰富；搜索 `diorama` / `medieval tavern` / `cyberpunk alley` / `floating island`，筛选勾选 **Downloadable + Free**，导出 **glTF / GLB** | 按作品页面为准（优先选 CC0 / CC-BY 4.0） |
| **Poly Haven** | https://polyhaven.com | 照片级写实 **HDRI 天空盒**、4K/8K PBR 材质贴图、室内写实家具与道具，可直接接入现有引擎 | **100% CC0（完全无版权限制）** |
| **Quaternius** | https://quaternius.com | 风格化低模建筑套装 + 大量**带骨骼动画的动物/机器人/盔甲骑士**，体积小、风格高度统一 | **100% CC0** |
| **Kenney Assets** | https://kenney.nl/assets | 清爽低模模块化场景资产（城市/地牢/太空/家具），适合快速自由拼装 | **100% CC0** |
| **Mixamo** | https://www.mixamo.com | Adobe 免费骨骼绑定与动作库；挑选**全罩头盔骑士/科幻机器人**（无脸），一键导出行走/巡逻/挥剑动画 | 免费使用（需 Adobe 账号） |

### 3.3 GitHub 开源 OpenGL 框架与文档（仅限架构/Shader 效果参考，禁止直接抄袭代码）
| 项目 / 文档 | 网址 | 可借鉴点 |
| :--- | :--- | :--- |
| **LearnOpenGL（英文原站）** | https://learnopengl.com | 课程指定参考，适合核对 PBR/IBL/SSAO/延迟渲染公式与绘制报告原理图 |
| **LearnOpenGL CN（中文站）** | https://learnopengl-cn.github.io | 中文对照查阅阴影、骨骼动画与后处理章节 |
| **LearnOpenGL 源码** | https://github.com/JoeyDeVries/LearnOpenGL | 官方教程配套代码参考 |
| **St0wy/opengl-scene** | https://github.com/St0wy/opengl-scene | 现代 OpenGL Deferred PBR + CSM 级联阴影 + IBL + SSAO + Bloom 调参思路参考 |
| **azer89/SimpleOpenGL** | https://github.com/azer89/SimpleOpenGL | Deferred + PBR + IBL + SSAO + PCF + Skybox + Assimp 渲染流程参考 |
| **JoshuaSenouf/gl-engine** | https://github.com/JoshuaSenouf/gl-engine | 基于 LearnOpenGL 的模块化延迟 PBR 渲染器 UI 与材质组织参考 |

---

## 4. 学术规范与答辩防雷指南

> [!IMPORTANT]
> 方向一考核的是 **OpenGL 实时渲染管线开发能力**，而非手工 3D 美术雕刻。使用公开 CC0/CC-BY 3D 资产加载到自己手写的引擎中完全合规，但必须严守以下规范：

1. **代码 100% 原创**：绝不直接拷贝上述 GitHub 工程代码；所有 C++ 管线与 GLSL 着色器均基于当前自研的 `FinalProject/code` 迭代，确保每一行核心逻辑都能讲清原理。
2. **透明署名第三方资产**：在 `README.md` 和答辩 PPT 中单列「**原创核心工作 vs 第三方开源资产说明**」，写清所引用的模型名称、作者、来源网址与协议（如 Khronos CC-BY / Poly Haven CC0）。
3. **强化自主场景编排与交互**：不局限于“只加载一个静态模型转圈”，而是通过代码加入自主多点光源布光、昼夜天空盒切换、自定义粒子系统、骨骼角色路径巡逻、双场景切换与实时渲染调试面板。
4. **答辩高频技术 Q&A 准备**：
   - **延迟渲染原理**：G-Buffer 4 张 `RGBA16F` 纹理存储内容，以及如何把多光源复杂度从 $O(N \times M)$ 降至屏幕像素级。
   - **阴影质量优化**：Shadow Acne（阴影粉刺）与 Peter Panning 的成因，如何用斜率/法线偏移 + 4096 贴图 + 16 采样旋转 Poisson Disk PCF 实现软阴影。
   - **PBR 与 Blinn-Phong 对比**：Cook-Torrance 微表面模型（GGX 法线分布 $D$、Smith 几何遮蔽 $G$、Schlick 菲涅耳 $F$）与能量守恒，现场切换展示金属/粗糙度材质差异。
   - **SSAO 去噪**：半球核随机采样 + 4×4 旋转噪声纹理 + 边缘保持双边滤波（避免糊掉几何轮廓）。
   - **骨骼动画蒙皮**：Assimp 骨骼层次遍历、关键帧四元数 `slerp` 插值与 `finalBoneMatrices` 在顶点着色器中的线性混合蒙皮（LBS）。

---

## 5. 7 天单人冲刺排期（2026-12-10 ~ 2026-12-17）

| 日期 | 阶段目标 | 具体执行任务 | 验收标志 |
| :--- | :--- | :--- | :--- |
| **Day 1（12/10 晚 ~ 12/11）** | **定案与核心场景接入** | 选定最终方案（建议方案 A：Khronos PBR `Sponza` 或方案 B 心仪素材）；下载模型并清理无用旧大文件（移除 99 MB 临时人脸模型，保留备份）；接入现有延迟 PBR 管线并修正缩放、法线、Alpha 遮罩与材质参数 | 主场景 + 温馨厨房双场景均可 100+ FPS 流畅运行，360° 观察无穿帮 |
| **Day 2（12/12）** | **动态多光源、骨骼动画与特效** | 布置 12~20 盏动态摇曳火盆/灯笼点光源；接入骨骼动画巡逻角色（如 `BrainStem` / `Fox` / 骑士）及平滑路径；配置晴日/黄昏/深夜三套天空盒与光照预设；加入火星/光尘粒子系统 | 昼夜切换、多点光源、软阴影、Bloom 与骨骼动画全部联动自然 |
| **Day 3（12/13）** | **高分技术亮点加码（选做增强）** | 视进度增补 1 项答辩加分亮点（如：预滤波环境贴图 IBL 增强金属反射 / 自由漫游碰撞或电影运镜预设 / 实时帧耗时与渲染统计面板）；完善 5 组一键展示机位 | ImGui 现场演示流畅，8 种 G-Buffer 视图与 PBR/Blinn-Phong 对比清晰震撼 |
| **Day 4（12/14）** | **截图、录屏与视觉验收** | 在 RTX 4060 下抓取 8~12 张高清对比图（全景、特写、昼夜对比、PBR vs Blinn-Phong、G-Buffer/SSAO/Shadow 拆解、双场景展示）存入 `/demo`；录制 1.5~2.5 分钟高清实机演示视频 | `/demo` 目录图片与视频画质清晰、无卡顿掉帧 |
| **Day 5（12/15）** | **撰写 `README.md` 项目报告** | 整理项目简介、渲染管线架构图、全部功能原理与实现细节、操作快捷键说明、RTX 4060 性能数据、原创与第三方开源资产致谢表 | `README.md` 图文并茂，结构完整专业 |
| **Day 6（12/16）** | **制作答辩 PPT 与演练 Q&A** | 制作 10~12 页答辩 PPT（选题亮点、管线架构、基础与进阶功能对比图、实机 Demo 演示流程、致谢）；对着 5 大技术 Q&A 模拟演练 | PPT 排版清晰，3~5 分钟讲解+现场演示节奏丝滑 |
| **Day 7（12/17 截止前）** | **干净打包与异地独立运行测试** | 清除 `/code` 下所有编译中间文件（`build/`、`*.pdb`、临时目录）；通过 `build.ps1 -Config Release -Package` 生成独立 `/release`；把 `/release` 复制到全新路径双击测试确认无缺失 DLL/资源；打包发送至提交邮箱 | 压缩包体积合理，完全满足 `/code`、`/release`、`/demo`、`/README.md` 四项提交规范 |

---

## 6. 最终提交物核对清单（对照 `FinalProject.pdf`）

- [ ] `/code`：纯净源代码、GLSL 着色器、自包含第三方依赖（GLFW / GLAD / GLM / stb / ImGui / Assimp）、精简后的场景资源与 `CMakeLists.txt`（**已删除 `build/` 等编译中间文件**）
- [ ] `/release`：独立可双击运行的 `CGFinalProject.exe` + `assimp-vc143-mt.dll` + `shaders/` + `resources/`（已在其他目录脱离开发环境验证可启动）
- [ ] `/demo`：高清渲染效果对比截图 + 1.5~2.5 分钟实机交互演示视频
- [ ] `/README.md`：完整的中文项目报告（功能清单、管线架构、实现说明、交互快捷键、第三方资产声明与构建方法）
- [ ] 课堂展示 PPT（本地留存用于现场汇报与答辩演示）
