#include "core/ScanEngine.h"
#include "core/ReportExporter.h"

#include <algorithm>
#include <chrono>
#include <queue>
#include <unordered_set>

#ifdef _WIN32
#include <windows.h>
#endif

namespace fc {

namespace {

namespace fs = std::filesystem;

struct DirNode {
    fs::path path;
    int64_t parentIdx = -1;
    uint32_t depth = 0;
    uint64_t totalSize = 0;
    uint64_t totalFiles = 0;
};

struct MinHeapCompare {
    // Min-heap by sizeBytes so top() is the smallest among top-K largest files.
    bool operator()(const FileEntry& a, const FileEntry& b) const {
        return a.sizeBytes > b.sizeBytes;
    }
};

std::string pathToUtf8(const fs::path& p) {
    return p.u8string();
}

std::string extractLowerExtension(const fs::path& p) {
    std::string ext = p.extension().u8string();
    if (ext.empty() || ext == ".") {
        return "(none)";
    }
    if (ext[0] == '.') {
        ext.erase(0, 1);
    }
    if (ext.empty()) {
        return "(none)";
    }
    for (char& ch : ext) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return ext;
}

int64_t fileTimeToEpochSeconds(fs::file_time_type ft) {
#ifdef _WIN32
    // MSVC std::filesystem::file_time_type uses Windows FILETIME epoch (1601-01-01 00:00:00 UTC).
    // Difference to Unix epoch (1970-01-01 00:00:00 UTC) is 11644473600 seconds.
    constexpr int64_t kWindowsEpochDiffSec = 11644473600LL;
    auto secs = std::chrono::duration_cast<std::chrono::seconds>(ft.time_since_epoch()).count();
    return secs - kWindowsEpochDiffSec;
#else
    auto sctp = std::chrono::time_point_cast<std::chrono::system_clock::duration>(
        ft - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
    // The now()-based conversion carries sub-second jitter, so an exact-second
    // mtime can land at x.9999999 and truncate to x-1. Round to nearest second.
    return std::chrono::duration_cast<std::chrono::seconds>(
               sctp.time_since_epoch() + std::chrono::milliseconds(500))
        .count();
#endif
}

bool isHiddenOrSystem(const fs::path& p) {
#ifdef _WIN32
    DWORD attrs = GetFileAttributesW(p.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        return false;
    }
    return (attrs & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) != 0;
#else
    auto name = p.filename().u8string();
    return !name.empty() && name[0] == '.';
#endif
}

bool isDirectoryReparsePoint(const fs::path& p, fs::file_status symStatus) {
    if (fs::is_symlink(symStatus)) {
        return true;
    }
#ifdef _WIN32
    DWORD attrs = GetFileAttributesW(p.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES) {
        constexpr DWORD kDirReparse = FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT;
        if ((attrs & kDirReparse) == kDirReparse) {
            return true;
        }
    }
#endif
    return false;
}

} // namespace

ScanResult ScanEngine::scan(const ScanOptions& options,
                            const CategoryConfig& categories,
                            std::atomic<bool>& cancelFlag,
                            const ProgressCallback& progressCb) const {
    using Clock = std::chrono::steady_clock;
    const auto startTime = Clock::now();
    auto lastProgressTime = startTime;

    ScanResult result;
    result.roots.reserve(options.roots.size());
    for (const auto& r : options.roots) {
        result.roots.push_back(pathToUtf8(r));
    }

    std::vector<DirNode> dirs;
    dirs.reserve(4096);

    std::vector<std::size_t> stack;
    stack.reserve(1024);

    // Used only when followSymlinks == true to break directory symlink/junction cycles.
    std::unordered_set<std::string> visitedCanonicalDirs;

    // Fixed-capacity min-heap for largest files (Top K, default 100).
    std::priority_queue<FileEntry, std::vector<FileEntry>, MinHeapCompare> largestHeap;

    uint64_t scannedDirs = 0;
    uint64_t filesSinceCheck = 0;
    constexpr uint64_t kCheckBatchSize = 4096;
    constexpr auto kProgressInterval = std::chrono::milliseconds(200);

    auto emitProgress = [&](const std::string& currentPath, bool force) {
        if (!progressCb) return;
        const auto now = Clock::now();
        if (!force && (now - lastProgressTime) < kProgressInterval) {
            return;
        }
        lastProgressTime = now;
        ScanProgress p;
        p.scannedFiles = result.totalFiles;
        p.scannedDirs = scannedDirs;
        p.currentPath = currentPath;
        p.elapsedSeconds = std::chrono::duration<double>(now - startTime).count();
        progressCb(p);
    };

    // Push all roots onto the explicit stack.
    for (const auto& root : options.roots) {
        if (cancelFlag.load(std::memory_order_relaxed)) {
            result.partial = true;
            break;
        }

        std::error_code ec;
        fs::file_status st = options.followSymlinks ? fs::status(root, ec) : fs::symlink_status(root, ec);
        if (ec) {
            result.unreadable.push_back({pathToUtf8(root), ec.message()});
            continue;
        }
        if (!fs::exists(st)) {
            result.unreadable.push_back({pathToUtf8(root), "path does not exist"});
            continue;
        }
        if (!fs::is_directory(st)) {
            // If user passed a single file path, handle it gracefully as a single file.
            if (fs::is_regular_file(st)) {
                std::error_code szEc, tmEc;
                uint64_t sz = fs::file_size(root, szEc);
                if (szEc) {
                    result.unreadable.push_back({pathToUtf8(root), szEc.message()});
                    continue;
                }
                auto ftime = fs::last_write_time(root, tmEc);
                bool hasMtime = !tmEc;
                int64_t mtime = hasMtime ? fileTimeToEpochSeconds(ftime) : 0;

                std::string ext = extractLowerExtension(root);
                result.byExt[ext].record(sz, mtime, hasMtime);
                ++result.totalFiles;
                result.totalSize += sz;
                if (hasMtime) {
                    if (mtime < result.oldest) result.oldest = mtime;
                    if (mtime > result.newest) result.newest = mtime;
                }
                if (options.topFilesLimit > 0) {
                    if (largestHeap.size() < options.topFilesLimit) {
                        largestHeap.push(FileEntry{pathToUtf8(root), sz, mtime, hasMtime});
                    } else if (sz > largestHeap.top().sizeBytes) {
                        largestHeap.pop();
                        largestHeap.push(FileEntry{pathToUtf8(root), sz, mtime, hasMtime});
                    }
                }
            } else {
                result.unreadable.push_back({pathToUtf8(root), "not a directory"});
            }
            continue;
        }

        if (options.followSymlinks) {
            std::error_code canEc;
            auto canon = fs::weakly_canonical(root, canEc);
            if (!canEc) {
                visitedCanonicalDirs.insert(pathToUtf8(canon));
            }
        }

        std::size_t idx = dirs.size();
        dirs.push_back(DirNode{root, -1, 0, 0, 0});
        stack.push_back(idx);
    }

    // Iterative DFS using explicit stack.
    while (!stack.empty()) {
        if (cancelFlag.load(std::memory_order_relaxed)) {
            result.partial = true;
            break;
        }

        const std::size_t dirIdx = stack.back();
        stack.pop_back();

        // Copy path locally because dirs may reallocate when pushing child directories.
        const fs::path currentDirPath = dirs[dirIdx].path;
        const uint32_t currentDepth = dirs[dirIdx].depth;
        ++scannedDirs;

        emitProgress(pathToUtf8(currentDirPath), false);

        std::error_code openEc;
        fs::directory_iterator it(currentDirPath, fs::directory_options::none, openEc);
        if (openEc) {
            result.unreadable.push_back({pathToUtf8(currentDirPath), openEc.message()});
            continue;
        }

        const fs::directory_iterator endIt;
        while (it != endIt) {
            if (++filesSinceCheck >= kCheckBatchSize) {
                filesSinceCheck = 0;
                if (cancelFlag.load(std::memory_order_relaxed)) {
                    result.partial = true;
                    break;
                }
                emitProgress(pathToUtf8(currentDirPath), false);
            }

            const fs::directory_entry& entry = *it;
            const fs::path entryPath = entry.path();

            if (!options.includeHiddenSystem && isHiddenOrSystem(entryPath)) {
                std::error_code incEc;
                it.increment(incEc);
                if (incEc) {
                    result.unreadable.push_back({pathToUtf8(currentDirPath), incEc.message()});
                    break;
                }
                continue;
            }

            std::error_code statusEc;
            fs::file_status symStatus = entry.symlink_status(statusEc);
            if (statusEc) {
                result.unreadable.push_back({pathToUtf8(entryPath), statusEc.message()});
            } else {
                const bool isDirReparse = isDirectoryReparsePoint(entryPath, symStatus);
                const bool isSymlink = fs::is_symlink(symStatus);

                if (!options.followSymlinks && (isSymlink || isDirReparse)) {
                    // Skip symlinks and NTFS junctions by default to prevent cycles and double-counting.
                } else {
                    fs::file_status targetStatus = symStatus;
                    if (options.followSymlinks && (isSymlink || isDirReparse)) {
                        targetStatus = fs::status(entryPath, statusEc);
                    }

                    if (statusEc) {
                        result.unreadable.push_back({pathToUtf8(entryPath), statusEc.message()});
                    } else if (fs::is_directory(targetStatus)) {
                        bool shouldEnter = true;
                        if (options.followSymlinks) {
                            std::error_code canEc;
                            auto canon = fs::weakly_canonical(entryPath, canEc);
                            if (!canEc) {
                                auto [_, inserted] = visitedCanonicalDirs.insert(pathToUtf8(canon));
                                shouldEnter = inserted;
                            }
                        }
                        if (shouldEnter) {
                            std::size_t childIdx = dirs.size();
                            dirs.push_back(DirNode{entryPath, static_cast<int64_t>(dirIdx), currentDepth + 1, 0, 0});
                            stack.push_back(childIdx);
                        }
                    } else if (fs::is_regular_file(targetStatus)) {
                        std::error_code szEc;
                        uint64_t sz = entry.file_size(szEc);
                        if (szEc) {
                            result.unreadable.push_back({pathToUtf8(entryPath), szEc.message()});
                        } else {
                            std::error_code tmEc;
                            auto ftime = entry.last_write_time(tmEc);
                            bool hasMtime = !tmEc;
                            int64_t mtime = hasMtime ? fileTimeToEpochSeconds(ftime) : 0;

                            // O(1) aggregation by lowercase extension.
                            std::string ext = extractLowerExtension(entryPath);
                            result.byExt[ext].record(sz, mtime, hasMtime);

                            ++result.totalFiles;
                            result.totalSize += sz;
                            if (hasMtime) {
                                if (mtime < result.oldest) result.oldest = mtime;
                                if (mtime > result.newest) result.newest = mtime;
                            }

                            // Direct file totals for this directory (rolled up post-scan).
                            dirs[dirIdx].totalSize += sz;
                            dirs[dirIdx].totalFiles += 1;

                            // Bounded min-heap for Top-K largest files.
                            if (options.topFilesLimit > 0) {
                                if (largestHeap.size() < options.topFilesLimit) {
                                    largestHeap.push(FileEntry{pathToUtf8(entryPath), sz, mtime, hasMtime});
                                } else if (sz > largestHeap.top().sizeBytes) {
                                    largestHeap.pop();
                                    largestHeap.push(FileEntry{pathToUtf8(entryPath), sz, mtime, hasMtime});
                                }
                            }
                        }
                    }
                }
            }

            std::error_code incEc;
            it.increment(incEc);
            if (incEc) {
                result.unreadable.push_back({pathToUtf8(currentDirPath), incEc.message()});
                break;
            }
        }

        if (result.partial) {
            break;
        }
    }

    // Post-scan Step 1: Roll up directory subtree sizes bottom-up (deepest to shallowest), O(D log D) sort + O(D) rollup.
    if (!dirs.empty()) {
        std::vector<std::size_t> order(dirs.size());
        for (std::size_t i = 0; i < dirs.size(); ++i) {
            order[i] = i;
        }
        std::sort(order.begin(), order.end(), [&dirs](std::size_t a, std::size_t b) {
            return dirs[a].depth > dirs[b].depth;
        });

        for (std::size_t idx : order) {
            int64_t parent = dirs[idx].parentIdx;
            if (parent >= 0) {
                dirs[static_cast<std::size_t>(parent)].totalSize += dirs[idx].totalSize;
                dirs[static_cast<std::size_t>(parent)].totalFiles += dirs[idx].totalFiles;
            }
        }

        // Extract Top-K largest folders.
        const std::size_t folderTopK = std::min(options.topFoldersLimit, dirs.size());
        if (folderTopK > 0) {
            std::partial_sort(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(folderTopK), order.end(),
                              [&dirs](std::size_t a, std::size_t b) {
                                  if (dirs[a].totalSize != dirs[b].totalSize) {
                                      return dirs[a].totalSize > dirs[b].totalSize;
                                  }
                                  return dirs[a].totalFiles > dirs[b].totalFiles;
                              });
            result.largestFolders.reserve(folderTopK);
            for (std::size_t i = 0; i < folderTopK; ++i) {
                const auto& d = dirs[order[i]];
                result.largestFolders.push_back(FolderStat{pathToUtf8(d.path), d.totalSize, d.totalFiles});
            }
        }
    }

    // Post-scan Step 2: Drain bounded min-heap into descending largestFiles list.
    result.largestFiles.reserve(largestHeap.size());
    while (!largestHeap.empty()) {
        result.largestFiles.push_back(largestHeap.top());
        largestHeap.pop();
    }
    std::sort(result.largestFiles.begin(), result.largestFiles.end(), [](const FileEntry& a, const FileEntry& b) {
        if (a.sizeBytes != b.sizeBytes) return a.sizeBytes > b.sizeBytes;
        return a.path < b.path;
    });

    // Post-scan Step 3: Build sorted extension rows (by totalSize desc, then count desc).
    result.byExtSorted.reserve(result.byExt.size());
    for (const auto& [ext, st] : result.byExt) {
        result.byExtSorted.push_back(ExtRow{ext, st.count, st.totalSize, st.oldest, st.newest});
    }
    std::sort(result.byExtSorted.begin(), result.byExtSorted.end(), [](const ExtRow& a, const ExtRow& b) {
        if (a.totalSize != b.totalSize) return a.totalSize > b.totalSize;
        if (a.count != b.count) return a.count > b.count;
        return a.ext < b.ext;
    });

    // Post-scan Step 4: Secondary aggregation by category (never on hot path).
    result.byCategory = categories.aggregate(result.byExt);

    const auto endTime = Clock::now();
    result.scanSeconds = std::chrono::duration<double>(endTime - startTime).count();
    result.generatedAt = currentIso8601Local();

    emitProgress("", true);
    return result;
}

} // namespace fc
