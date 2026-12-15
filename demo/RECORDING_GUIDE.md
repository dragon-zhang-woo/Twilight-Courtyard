# 演示视频录制指南（T19）

本程序已内置 **60 秒电影样条运镜（`C` 键）** 与 **平滑昼夜渐变（`T` 键）**，可直接配合 Windows 游戏栏（`Win + Alt + R`）或 OBS Studio 录制 1080p 60fps 演示视频。

## 一键录制步骤（推荐 75 秒完整版）

1. **以 1080p 启动发布版**：
   ```powershell
   .\release\CGFinalProject.exe --scene courtyard --1080p
   ```
   （或开发目录运行 `.\build\Release\CGFinalProject.exe --scene courtyard --1080p`）
2. **开始录屏**，按 `Tab` 隐藏 ImGui 控制面板，画面从 **1 号入口黄昏全景** 起幅。
3. **第 0–60 秒（主场景电影运镜）**：
   - 按 **`C`** 启动 60 秒自动样条运镜（依次掠过入口拱门 → 中央喷泉与动态波纹水面 → 拱廊体积光柱 → 夜景提灯火星 → 小狐狸原地梳毛特写）。
   - 建议在运镜至 **第 20 秒** 时按一次 **`T`** 平滑切换至 **清晨**；在 **第 35 秒** 时再按一次 **`T`** 切换至 **星空夜景**（16 盏壁灯点亮、火焰微闪、火星升腾、水面映出星光与暖光）。
4. **第 60–75 秒（实时交互与双场景展示）**：
   - 按 **`Tab`** 展开 ImGui 面板，演示：
     - 勾选切换 **PBR / Blinn-Phong**、**Shadows**、**SSAO**、**Sun shafts**、**Fountain water** 及 **G-Buffer 调试视图**；
     - 展开 **GPU passes (ms)** 展示 8 阶段实时 GPU 耗时；
     - 在顶部 **Scene** 下拉框切换至 **Cozy Kitchen** 展示第二场景（骨骼动画、窗边光束与上升蒸汽）。
5. 停止录屏，将导出视频保存至 `demo/demo_video.mp4`。

## 补录厨房跟拍

以 `.\release\CGFinalProject.exe --scene kitchen --view 5 --1080p` 启动。保持自动巡逻和默认速度，录制约 25 秒可覆盖狐狸经过餐椅的过程。先展示面板与跟拍构图，再按 `Tab` 让狐狸居中。如果手动拖动了镜头，按 `5` 恢复跟拍。

## 一键重新生成全部 1080p 静态截图

```powershell
.\build\Release\CGFinalProject.exe --scene courtyard --1080p --capture-courtyard demo\_wip\final_1080p
.\build\Release\CGFinalProject.exe --scene kitchen --1080p --capture-gallery demo\_wip\kitchen
```
