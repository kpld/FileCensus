# FileCensus（文件清点）

[English](README.md)

一个 Windows 优先的 **C++17 + Qt 6 (Widgets)** 桌面小工具，面向大规模文件系统（本地盘、映射盘、UNC 网络共享）提供**严格只读元数据**的快速扫描与清点报表。

![FileCensus 截图](docs/images/screenshot.png)

*真实扫描：847,137 个文件 / 93.27 GB，23.79 秒扫完。占比最大的是 Qt 调试符号（.pdb，24.55%）。*

## 设计硬边界

- **只读元数据**：仅调用目录枚举与文件属性接口获取文件名、大小与修改时间；**绝不打开任何被扫描文件读取内容**（不 read、不 mmap、不计算哈希）。
- **零联网**：无任何网络请求与遥测，所有报表仅保存在本地。
- **零写入目标目录**：扫描过程对被扫描路径零写入。
- **内存恒定**：仅在内存中维护扩展名聚合表、目录节点回滚数组与 Top-100 最小堆，不保存全量文件清单。

## 核心功能

- **多根路径扫描**：支持对话框添加、拖拽添加/删除多个本地目录、盘符或 UNC 路径。
- **安全遍历**：基于显式栈的迭代式遍历，默认**不跟随**符号链接/NTFS 目录联结（防环路，可手动开启）；单目录无权限不中断全程。
- **实时节流进度与协作取消**：后台线程扫描，~200 ms 节流刷新 UI，取消后 1 秒内停止并保留自洽的部分结果（标注 `部分结果`）。
- **多维度视图**：
  - **总览条**：总文件数、总大小、整体修改日期跨度、扫描耗时、根路径数。
  - **按扩展名**（主表）：扩展名、文件数、总大小、占比、最早/最晚修改时间，支持任意列按真实数值/时间排序。
  - **按类别**：基于可编辑的 `categories.json` 在扫描后二次聚合，不占用热路径。
  - **最大文件夹 Top 50**：按深度从深到浅回滚累加子树总大小，O(目录数) 完成。
  - **最大文件 Top 100**：固定容量最小堆 O(N log 100) 维护。
  - **读不到清单**：记录所有权限拒绝或失效路径及原因。
- **报表导出**：支持导出 UTF-8（含 BOM，Excel 友好）CSV 与结构化 JSON 报表。

## 构建说明（Windows / MSVC + Qt 6）

```powershell
# 1. 配置（将 CMAKE_PREFIX_PATH 指向本机 Qt 6 MSVC 套件）
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="D:/Qt/6.9.3/msvc2022_64"

# 2. 编译 Release（同时产出 filecensus_cli.exe 与 FileCensus.exe）
cmake --build build --config Release

# 3. 部署 Qt 运行时 DLL（便于双击直接运行或打包 zip）
D:\Qt\6.9.3\msvc2022_64\bin\windeployqt.exe --release --no-translations build\Release\FileCensus.exe
```

## 命令行用法

```powershell
.\build\Release\filecensus_cli.exe D:\Data --json report.json --csv report.csv
```

可选参数：
- `--follow-symlinks`：跟随符号链接与目录联结（默认关）
- `--no-hidden`：排除隐藏/系统文件（默认含）
- `--categories <path>`：指定自定义类别配置 JSON
- `--json <path>` / `--csv <path>`：导出 JSON / CSV 报表

## 测试与验收

```powershell
# 1. 生成可控测试树（默认 200,000 文件，可调至 1,000,000）与期望值 JSON
python tools/gen_test_tree.py --output D:/tmp/fc_test --files 200000 --expected D:/tmp/expected.json --clean

# 2. 运行自动化验收（全量比对 + 取消部分结果一致 + 无权限目录处理）
python tools/verify_census.py --cli build/Release/filecensus_cli.exe --tree D:/tmp/fc_test --expected D:/tmp/expected.json
```

## 目录结构

```
FileCensus/
├── CMakeLists.txt
├── config/categories.json      # 内置通用类别配置（用户可编辑）
├── resources/                  # Windows 图标与版本信息资源
├── src/
│   ├── core/                   # 纯 C++17 扫描核心（零 Qt 依赖）
│   ├── cli/                    # 控制台版本
│   └── gui/                    # Qt 6 Widgets 桌面界面
└── tools/                      # 测试树生成器与自动化验收脚本
```
