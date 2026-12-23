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

## 同名工程测试

1. 在测试 Runtime 中新建两个名称相同的工程，先不保存。工程树应显示不同的会话编号和“未保存”，鼠标悬停可查看编号及路径。
2. 将两个工程分别保存为 `test-a-same.vipro` 和 `test-b-same.vipro`（使用未占用的测试专用路径）。首次保存后，工程树应立即显示对应路径；依次选中两行，确认右侧详情中的编号和路径均正确。
3. 关闭后重新打开两个测试工程，再确认列表和切换结果。将其中一个工程改为不同名称，或关闭其中一个；无重名时行标题恢复为工程名称。

## 工具箱测试

连接后，编辑页左下方通过 `node.types` 显示 Runtime 加载的分组和工具。若列表为空，请先查看 Runtime 启动输出中实际使用的配置路径，再检查配置和对应插件。Runtime 优先读取可执行文件旁的 `software.viconf`，仅在该文件不存在时才回退到 `toolbox.viconf`；两者并存时不合并。修正配置后重启 Runtime 并重新连接。

1. 新建并保存工程，再新建任务。选中任务，双击工具箱中的文本工具（`System.Text`），确认节点 ID 和显示名。示例中的相对路径以工程所在目录为基准。
2. 在“输入参数”中确认文件路径。默认会追加写入工程目录下的 `Output/result.txt`，测试时可双击路径改为专用文件名。
3. 切换到“数据输入 · 1–20”，双击数据 1，选择 String，填写 `ToolboxOK`。新节点可保持空 JSON 配置。
4. 新建 String 工程变量，切换到“输出”，选中 1 · Text，点击“绑定槽位”并选择变量。
5. 保存工程，点击“初始化节点”和“执行节点”。返回编辑页，检查 Text 行、绑定变量和文件内容。

输入先使用绑定变量的有效值，再依次使用实例默认值、工具箱默认值。解除绑定会保留实例默认值。“清除实例值”不会解除绑定。空字符串显示为 `""`，未设置显示为 `—`。星号表示必填。旧版文本布局按 Runtime 提示保留 250～255 号数据输入。
