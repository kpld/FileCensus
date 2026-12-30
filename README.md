# FileCensus

[中文说明](README.zh-CN.md)

A Windows-first **C++17 + Qt 6 (Widgets)** desktop tool for fast, **strictly read-only metadata** census of large file systems: local drives, mapped drives, and UNC network shares.

![FileCensus screenshot](docs/images/screenshot.png)

*A real scan: 847,137 files / 93.27 GB in 23.79 s. The biggest share turned out to be Qt debug symbols (.pdb, 24.55%).*

## Hard design boundaries

- **Read-only metadata only**: directory enumeration and file attributes (name, size, modified time) only. Scanned files are never opened — no reads, no mmap, no hashing.
- **Zero network**: no network requests, no telemetry. Reports stay on the local machine.
- **Zero writes to scanned paths**: scanning never writes into the directories being scanned.
- **Constant memory**: only the extension aggregation table, directory rollup array, and a Top-100 min-heap are kept in memory — never the full file list.

## Features

- **Multiple scan roots**: add local folders, drive letters, or UNC paths via dialog or drag-and-drop.
- **Safe traversal**: explicit-stack iterative walk; symlinks and NTFS junctions are **not** followed by default (loop protection, can be enabled); a permission-denied directory never aborts the scan.
- **Throttled progress with cooperative cancel**: background scan thread, UI refresh throttled to ~200 ms; cancel stops within a second and keeps a self-consistent partial result, labelled as such.
- **Views**:
  - **Overview**: total files, total size, overall modified-date span, scan time, root count.
  - **By extension** (main table): extension, file count, total size, share, earliest/latest modified time; every column sorts by real numeric/time values.
  - **By category**: post-scan re-aggregation from an editable `categories.json`, off the hot path.
  - **Top 50 folders**: subtree sizes rolled up deepest-first, O(directories).
  - **Top 100 files**: fixed-capacity min-heap, O(N log 100).
  - **Unreadable list**: every permission-denied or vanished path, with the reason.
- **Report export**: UTF-8 CSV (with BOM, Excel-friendly) and structured JSON.

## Build (Windows / MSVC + Qt 6)

```powershell
# 1. Configure (point CMAKE_PREFIX_PATH at your Qt 6 MSVC kit)
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="D:/Qt/6.9.3/msvc2022_64"

# 2. Build Release (produces filecensus_cli.exe and FileCensus.exe)
cmake --build build --config Release

# 3. Deploy the Qt runtime DLLs (for double-click runs or zip packaging)
D:\Qt\6.9.3\msvc2022_64\bin\windeployqt.exe --release --no-translations build\Release\FileCensus.exe
```

## Command line

```powershell
.\build\Release\filecensus_cli.exe D:\Data --json report.json --csv report.csv
```

Options:

- `--follow-symlinks`: follow symlinks and directory junctions (off by default)
- `--no-hidden`: exclude hidden/system files (included by default)
- `--categories <path>`: use a custom category config JSON
- `--json <path>` / `--csv <path>`: export JSON / CSV reports

## Testing

```powershell
# 1. Generate a controlled test tree (default 200,000 files, up to 1,000,000) with expected values
python tools/gen_test_tree.py --output D:/tmp/fc_test --files 200000 --expected D:/tmp/expected.json --clean

# 2. Run automated verification (full comparison + cancel consistency + unreadable-path handling)
python tools/verify_census.py --cli build/Release/filecensus_cli.exe --tree D:/tmp/fc_test --expected D:/tmp/expected.json
```

## Layout

```
FileCensus/
├── CMakeLists.txt
├── config/categories.json      # built-in category config (user-editable)
├── resources/                  # Windows icon and version resources
├── src/
│   ├── core/                   # pure C++17 scan core (zero Qt dependency)
│   ├── cli/                    # command-line version
│   └── gui/                    # Qt 6 Widgets desktop UI
└── tools/                      # test-tree generator and verification script
```
