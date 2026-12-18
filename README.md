# VisualInspectionTestUI

用于联调 VisualInspection Runtime 的 Qt 测试程序。界面通过 TCP `127.0.0.1:7777` 发送 SW-002 JSON 指令，管理工程、任务、节点、变量、执行和日志。

本机 Qt 使用 `C:\Qt\6.11.2\msvc2022_64`。

## 构建

先启动 `D:\Workspace\VisualInspection\dist\release\VisualInspection.exe`，再编译并运行本程序。

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:/Qt/6.11.2/msvc2022_64
cmake --build build --config Release
C:\Qt\6.11.2\msvc2022_64\bin\windeployqt.exe --release build\bin\Release\VisualInspectionTestUI.exe
build\bin\Release\VisualInspectionTestUI.exe
```

当前 Runtime 没有内置节点工厂，`node.types` 为空时无法创建算法节点。工程、任务、变量、日志和连接类操作仍可测试。
