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

## 工具箱测试

连接后，编辑页左下方通过 `node.types` 显示 Runtime 加载的分组和工具。若列表为空，请检查 Runtime 目录中的 `toolbox.viconf` 和对应的插件，再重启 Runtime 并重新连接。

1. 新建并保存工程，再新建任务。选中任务，双击工具箱中的文本工具（`System.Text`），确认节点 ID 和显示名。示例中的相对路径以工程所在目录为基准。
2. 在“输入参数”中确认文件路径。默认会追加写入工程目录下的 `Output/result.txt`，测试时可双击路径改为专用文件名。
3. 切换到“数据输入 · 1–20”，双击数据 1，选择 String，填写 `ToolboxOK`。新节点可保持空 JSON 配置。
4. 新建 String 工程变量，切换到“输出”，选中 1 · Text，点击“绑定槽位”并选择变量。
5. 保存工程，点击“初始化节点”和“执行节点”。返回编辑页，检查 Text 行、绑定变量和文件内容。

输入先使用绑定变量的有效值，再依次使用实例默认值、工具箱默认值。解除绑定会保留实例默认值。“清除实例值”不会解除绑定。空字符串显示为 `""`，未设置显示为 `—`。星号表示必填。旧版文本布局按 Runtime 提示保留 250～255 号数据输入。
