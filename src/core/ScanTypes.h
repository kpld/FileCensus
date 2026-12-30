#pragma once

#include <cstdint>
#include <filesystem>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

namespace fc {

struct ScanOptions {
    std::vector<std::filesystem::path> roots;
    bool followSymlinks = false;
    bool includeHiddenSystem = true;
    std::size_t topFoldersLimit = 50;
    std::size_t topFilesLimit = 100;
};

struct ExtStat {
    uint64_t count = 0;
    uint64_t totalSize = 0;
    int64_t oldest = std::numeric_limits<int64_t>::max();
    int64_t newest = std::numeric_limits<int64_t>::min();

    void record(uint64_t size, int64_t mtime, bool hasMtime) {
        ++count;
        totalSize += size;
        if (hasMtime) {
            if (mtime < oldest) oldest = mtime;
            if (mtime > newest) newest = mtime;
        }
    }

    bool hasValidTime() const {
        return oldest != std::numeric_limits<int64_t>::max() &&
               newest != std::numeric_limits<int64_t>::min();
    }
};

struct ExtRow {
    std::string ext;
    uint64_t count = 0;
    uint64_t totalSize = 0;
    int64_t oldest = std::numeric_limits<int64_t>::max();
    int64_t newest = std::numeric_limits<int64_t>::min();

    bool hasValidTime() const {
        return oldest != std::numeric_limits<int64_t>::max() &&
               newest != std::numeric_limits<int64_t>::min();
    }
};

struct CategoryStat {
    std::string category;
    uint64_t count = 0;
    uint64_t totalSize = 0;
};

struct FolderStat {
    std::string path;
    uint64_t sizeBytes = 0;
    uint64_t files = 0;
};

struct FileEntry {
    std::string path;
    uint64_t sizeBytes = 0;
    int64_t modified = 0;
    bool hasModified = false;
};

struct UnreadableEntry {
    std::string path;
    std::string reason;
};

struct ScanProgress {
    uint64_t scannedFiles = 0;
    uint64_t scannedDirs = 0;
    std::string currentPath;
    double elapsedSeconds = 0.0;
};

struct ScanResult {
    std::string generatedAt;
    bool partial = false;
    std::vector<std::string> roots;

    uint64_t totalFiles = 0;
    uint64_t totalSize = 0;
    int64_t oldest = std::numeric_limits<int64_t>::max();
    int64_t newest = std::numeric_limits<int64_t>::min();
    double scanSeconds = 0.0;

    std::unordered_map<std::string, ExtStat> byExt;
    std::vector<ExtRow> byExtSorted;
    std::vector<CategoryStat> byCategory;
    std::vector<FolderStat> largestFolders;
    std::vector<FileEntry> largestFiles;
    std::vector<UnreadableEntry> unreadable;

    bool hasValidTime() const {
        return oldest != std::numeric_limits<int64_t>::max() &&
               newest != std::numeric_limits<int64_t>::min();
    }
};

} // namespace fc
