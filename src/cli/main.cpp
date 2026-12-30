#include "core/CategoryConfig.h"
#include "core/ReportExporter.h"
#include "core/ScanEngine.h"

#include <atomic>
#include <csignal>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

std::atomic<bool> g_cancelFlag{false};

void handleSignal(int) {
    g_cancelFlag.store(true, std::memory_order_relaxed);
}

void printUsage() {
    std::cout << "FileCensus CLI v" << FILECENSUS_VERSION << "\n"
              << "Usage:\n"
              << "  filecensus_cli <root1> [root2 ...] [options]\n\n"
              << "Options:\n"
              << "  --follow-symlinks       Follow symlinks and directory junctions (default: off)\n"
              << "  --no-hidden             Exclude hidden and system files/folders (default: include)\n"
              << "  --categories <path>     Path to custom categories.json\n"
              << "  --json <path>           Export full JSON report\n"
              << "  --csv <path>            Export CSV report\n"
              << "  --cancel-after <n>      Cancel after scanning at least <n> files (for testing)\n"
              << "  -h, --help              Show this help\n";
}

} // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    std::signal(SIGINT, handleSignal);

    fc::ScanOptions options;
    std::filesystem::path categoriesPath;
    std::filesystem::path jsonOut;
    std::filesystem::path csvOut;
    uint64_t cancelAfterFiles = 0;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            printUsage();
            return 0;
        } else if (arg == "--follow-symlinks") {
            options.followSymlinks = true;
        } else if (arg == "--no-hidden") {
            options.includeHiddenSystem = false;
        } else if (arg == "--categories" && i + 1 < argc) {
            categoriesPath = std::filesystem::u8path(argv[++i]);
        } else if (arg == "--json" && i + 1 < argc) {
            jsonOut = std::filesystem::u8path(argv[++i]);
        } else if (arg == "--csv" && i + 1 < argc) {
            csvOut = std::filesystem::u8path(argv[++i]);
        } else if (arg == "--cancel-after" && i + 1 < argc) {
            cancelAfterFiles = std::stoull(argv[++i]);
        } else if (!arg.empty() && arg[0] == '-') {
            std::cerr << "Unknown option: " << arg << "\n";
            printUsage();
            return 2;
        } else {
            options.roots.push_back(std::filesystem::u8path(arg));
        }
    }

    if (options.roots.empty()) {
        printUsage();
        return 1;
    }

    fc::CategoryConfig categories;
    if (!categoriesPath.empty()) {
        std::string err;
        if (!categories.loadFromFile(categoriesPath, &err)) {
            std::cerr << "Warning: failed to load categories config (" << err << "), using defaults.\n";
        }
    } else {
        // Try categories.json next to executable
        std::error_code ec;
        auto exeDir = std::filesystem::u8path(argv[0]).parent_path();
        auto defaultCfg = exeDir / "categories.json";
        if (std::filesystem::exists(defaultCfg, ec)) {
            categories.loadFromFile(defaultCfg);
        }
    }

    fc::ScanEngine engine;
    auto progressCb = [cancelAfterFiles](const fc::ScanProgress& p) {
        if (cancelAfterFiles > 0 && p.scannedFiles >= cancelAfterFiles) {
            g_cancelFlag.store(true, std::memory_order_relaxed);
        }
    };

    fc::ScanResult result = engine.scan(options, categories, g_cancelFlag, progressCb);

    std::cout << "=== FileCensus Summary ===\n";
    std::cout << "Status:       " << (result.partial ? "PARTIAL (cancelled)" : "COMPLETE") << "\n";
    std::cout << "Roots:        " << result.roots.size() << "\n";
    std::cout << "Total Files:  " << result.totalFiles << "\n";
    std::cout << "Total Size:   " << fc::formatSize(result.totalSize) << " (" << result.totalSize << " bytes)\n";
    if (result.hasValidTime()) {
        std::cout << "Date Range:   " << fc::formatTimestamp(result.oldest, true)
                  << " ~ " << fc::formatTimestamp(result.newest, true) << "\n";
    }
    std::cout << "Scan Time:    " << std::fixed << std::setprecision(3) << result.scanSeconds << " s\n";
    std::cout << "Unreadable:   " << result.unreadable.size() << "\n\n";

    std::cout << "--- By Extension (Top 30) ---\n";
    std::cout << std::left << std::setw(14) << "Extension"
              << std::right << std::setw(12) << "Files"
              << std::setw(16) << "Total Size"
              << std::setw(10) << "Share"
              << "  " << std::left << std::setw(21) << "Oldest"
              << "Newest\n";
    const std::size_t maxPrint = std::min<std::size_t>(result.byExtSorted.size(), 30);
    for (std::size_t i = 0; i < maxPrint; ++i) {
        const auto& r = result.byExtSorted[i];
        double pct = result.totalSize > 0
                         ? (static_cast<double>(r.totalSize) * 100.0 / static_cast<double>(result.totalSize))
                         : 0.0;
        std::ostringstream pctStr;
        pctStr << std::fixed << std::setprecision(2) << pct << "%";
        std::cout << std::left << std::setw(14) << r.ext
                  << std::right << std::setw(12) << r.count
                  << std::setw(16) << fc::formatSize(r.totalSize)
                  << std::setw(10) << pctStr.str()
                  << "  " << std::left << std::setw(21) << fc::formatTimestamp(r.oldest, r.hasValidTime())
                  << fc::formatTimestamp(r.newest, r.hasValidTime()) << "\n";
    }

    if (!jsonOut.empty()) {
        std::string err;
        if (!fc::exportJson(result, jsonOut, &err)) {
            std::cerr << "Error exporting JSON: " << err << "\n";
            return 3;
        }
        std::cout << "\nExported JSON: " << jsonOut.u8string() << "\n";
    }

    if (!csvOut.empty()) {
        std::string err;
        if (!fc::exportCsv(result, csvOut, &err)) {
            std::cerr << "Error exporting CSV: " << err << "\n";
            return 4;
        }
        std::cout << "Exported CSV:  " << csvOut.u8string() << "\n";
    }

    return 0;
}
