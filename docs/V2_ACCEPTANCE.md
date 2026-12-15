# 角色② · 双场景验收记录

本文记录 V2 第二部分的阶段验收，测试基线为 `7ff4874`，该阶段渲染代码为 `7f4979c`。后续引擎整合、输入法和厨房跟拍的测试见[整合与发布验收](V2_INTEGRATION.md)。操作演示及模型加载原理见 [答辩讲稿](V2_ANIMATION.md)。

## 测量条件与性能

Windows，Visual Studio 2022 x64 Release，NVIDIA GeForce RTX 4060 Laptop GPU。使用默认黄昏、1 号机位、全特效、1920 × 1080。每次基准预热 60 帧，随后统计 300 帧。最终测试在连续巡游退出后串行执行。厨房改动前后分别取三次中位数。庭院改动前只测了一次，供参考。

| 场景 | 改动前 FPS | 改动后 FPS | 验收 |
|---|---|---|---|
| 庭院 | 127.452 | 129.586、131.121、126.289 | 中位数 129.586，目标 ≥120 |
| 厨房 | 182.012、179.825、181.778 | 181.968、180.488、182.354 | 中位数 181.968，相对 181.778 变化 +0.10%，容差 ±5% |

厨房首次跨时段测得原版 163.712、154.296、171.113 FPS，新版 180.586、181.285、180.008 FPS。两个中位数相差 +10.31%，超过双向容差，因此保留原始记录并另外做同一时段复核。将 `git archive 7ff4874 code` 导出的原版在独立目录重新编译，按原版、新版、新版、原版、原版、新版依次执行相同厨房命令。上表厨房一行采用这六次交替实测。原版自身也出现了明显波动，不能把首轮差异归因于代码优化。

| 项目 | 实测结果 |
|---|---|
| Release、场景切换 | 编译通过，庭院 → 厨房 → 庭院通过，厨房 720p 冒烟中心 RGB 为 177,119,64 |
| 1080p 连续巡游 | 600.01 秒，28,908 帧，OpenGL 错误为 0，程序正常退出 |
| 庭院几何规模 | 启动统计由 744,746 增至 745,322 个三角形，112 次绘制调用，增加 1 次。此处沿用场景的网格统计口径，多阶段实际 GPU 命令数另计 |
| 资源 | `code/resources` 共 107,427,662 字节，约 107.43 MB。巡逻狐狸复用已有 GLB |
| 缺失资源 | 隔离运行目录不含 Khronos Fox.glb，程序报告停用巡逻狐狸，原创赤狐仍在，庭院 60 帧冒烟通过 |

连续巡游限速 60 FPS，用于排查崩溃和 OpenGL 错误。其间也运行了截图及验证程序。上表的性能值来自单独的不限速基准测试。

## 动画与路径验证

- CTest 使用真实 GLB 校验 18 骨骼的 Groom、IdleAlert，以及 24 骨骼的 Survey、Walk、Run。覆盖 0.1、1、3 倍速，定位末帧、单步、零时长切换、2 秒混合、过渡暂停和恢复。
- 在独立的离屏测试入口对正式 ImGui 控件注入点击。切换到手动模式后，时间轴从 1.459 秒单步到 1.49233 秒，再退回 1.459 秒。重播回到 0 秒，切换 Survey 到 Walk 成功。第二个实例状态未变。
- 固定步长模拟 36,000 帧，按顺序进入停留点 50 次，每次停留 150 帧（60 Hz 下 2.5 秒）。路径切线有效，未检测到位移突跳。实机检查覆盖喷泉双狐同框、理毛特写及厨房面板。
- 沿路线采样得到的最小水平距离分别为理毛赤狐 1.969 米、五号机位 1.105 米、喷泉中心 2.935 米、最近花盆 2.300 米。距离按锚点计算，无法证明每个网格在所有姿态下完全无交叠。

## 复现

在仓库根目录使用 PowerShell 执行。日常检查可把最后一条的 600 改为 60。

```powershell
.\build.ps1 -Config Release
cmake -S tools/animation_checks -B build/animation_checks -G "Visual Studio 17 2022" -A x64
cmake --build build/animation_checks --config Release --parallel
ctest --test-dir build/animation_checks -C Release -V
$app = '.\build\Release\CGFinalProject.exe'
& $app --test-switch
& $app --scene kitchen --smoke-test
foreach ($scene in @('courtyard','kitchen','kitchen','kitchen','courtyard','courtyard')) {
    & $app --scene $scene --1080p --time 0 --benchmark
}
& $app --1080p --soak 600
```

## 协作与发布

`main` 用于开发与合并，`feature/*` 可临时使用。验收通过的提交由仓库所有者或使用同一身份的本机 Codex 快进到 `release`，正式打包从该分支取源码。两条长期分支都禁止强推和删除。GitHub API 已核查[发布更新权限](https://github.com/dragon-zhang-woo/Twilight-Courtyard/rules/29348342)和[历史保护规则](https://github.com/dragon-zhang-woo/Twilight-Courtyard/rules/29348346)。这些规则约束分支引用，GitHub Releases 页面与标签另行管理。
