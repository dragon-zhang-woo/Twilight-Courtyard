# 暮光庭院与温馨厨房

OpenGL 3.3 Core、C++17、Visual Studio 2022 x64。主场景为自主搭建的庭院，第二场景保留厨房的骨骼动画、窗边光束和蒸汽。两者共享延迟 PBR、Blinn-Phong、Shadow Map、SSAO、Bloom 和 FXAA。

在项目目录运行下面的 PowerShell 命令。构建需要 CMake 和 VS 2022 C++ 工具链。

~~~powershell
.\build.ps1 -Config Release
.\build\Release\CGFinalProject.exe --scene courtyard
.\build\Release\CGFinalProject.exe --scene kitchen
.\build\Release\CGFinalProject.exe --test-switch
.\build\Release\CGFinalProject.exe --capture-gallery demo\_wip\kitchen
~~~

庭院按 C 播放或停止 60 秒运镜，按 T 切换黄昏、清晨和夜景。按数字 1–5 切换机位，Tab 隐藏界面，鼠标左键旋转、右键平移、滚轮缩放。可在面板切换自由相机，用 WASD 和 QE 移动，Esc 退出。

素材来源和许可见 [ASSETS.md](ASSETS.md)。厨房模型由项目脚本生成，另含 Khronos 示例模型。参考 [LearnOpenGL](https://learnopengl.com/)。使用 GLFW、GLAD、GLM、Assimp、stb 和 Dear ImGui。
