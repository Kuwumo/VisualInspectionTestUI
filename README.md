# VisualInspectionTestUI

用于联调 VisualInspection Runtime 的 Qt 测试程序。界面通过 TCP `127.0.0.1:7777` 发送 SW-002 JSON 指令，管理工程、任务、节点、变量、执行和日志。

本机 Qt 使用 `C:\Qt\6.11.2\msvc2022_64`。

## 构建

先启动 `D:\Workspace\VisualInspection\dist\release\VisualInspection.exe`，再编译并运行本程序。

```bat
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:/Qt/6.11.2/msvc2022_64
cmake --build build --config Release
build\bin\Release\VisualInspectionTestUI.exe
```

在 Windows 上，链接成功后 CMake 会自动调用 `windeployqt`，将 Qt 运行库和插件部署到可执行文件所在目录。使用 VS Code 的 CMake Tools 构建 Debug 时，可直接运行 `build\bin\Debug\VisualInspectionTestUI.exe`。

## 工具箱测试

连接后，编辑页左下方通过 `node.types` 显示 Runtime 加载的分组和工具。若列表为空，请检查 Runtime 目录中的 `software.viconf` 和对应的插件。仅在该配置不存在时回退到 `toolbox.viconf`。

1. 新建并保存工程，再新建任务。选中任务，双击工具箱中的文本工具（`System.Text`），确认节点 ID 和显示名。示例中的相对路径以工程所在目录为基准。
2. 在“输入参数”中确认文件路径。默认会追加写入工程目录下的 `Output/result.txt`，测试时可双击路径改为专用文件名。
3. 切换到“数据输入 · 1–20”，双击数据 1，选择 String，填写 `ToolboxOK`。新节点可保持空 JSON 配置。
4. 新建 String 工程变量，切换到“输出”，选中 1 · Text，点击“绑定槽位”并选择变量。
5. 保存工程，点击“初始化节点”和“执行节点”。返回编辑页，检查 Text 行、绑定变量和文件内容。

输入先使用绑定变量的有效值，再依次使用实例默认值、工具箱默认值。解除绑定会保留实例默认值。“清除实例值”不会解除绑定。空字符串显示为 `""`，未设置显示为 `—`。星号表示必填。旧版文本布局按 Runtime 提示保留 250～255 号数据输入。

## 任务与变量联调

使用支持 VIPR v10 的 Runtime，TCP 协议版本仍为 1。旧工程保存后会升级为 v10，旧版 Runtime 无法再读取，联调时建议使用工程副本。

1. 连续新建两个同名任务。任务树显示序号和名称，悬停可查看 Runtime 返回的 UUID。切换任务时检查节点和任务变量是否相互独立。
2. 在第二个任务中新建 Int32 临时变量，初始值填 15，勾选“单独设置当前值”并填 42。未勾选时两值相同，初始值留空则使用类型默认值。Array 使用 JSON 数组，Struct 和 Enum 使用协议定义的 JSON 对象。
3. 选中变量，点击“修改初始值”并填 19。保存、关闭并重开工程，切换到第二个任务，确认初始值为 19、当前值为 42。点击“重置当前值”后，两值均为 19。

## 引用上游节点输出

节点变量独立于工程和任务变量。节点输入通过默认值和绑定配置，公开输出在节点的“输出”页只读显示。输出还可写入工程变量或任务变量。

1. 在同一任务中依次添加两个文本节点。在第一个节点的“数据输入”中将数据 1 设为 String，填写 `ToolboxOK`。
2. 选择第二个节点的数据 1，点击“绑定槽位”，作用域选“上游节点输出”。选择第一个节点和 `1 · Text`。列表仅提供本任务中位于当前节点之前的节点，并按输入类型过滤公开输出。
3. 点击“执行 → 执行当前任务”，检查第二个节点的数据来源和 Text 输出。单独执行第二个节点会读取第一个节点已有的当前值，不会触发第一个节点执行。
4. 保存并重开工程，核对输出初始值、当前值和绑定关系。删除上游节点前，先在下游输入槽位点击“解除绑定”，否则 Runtime 会返回 `NODE_IN_USE`。
