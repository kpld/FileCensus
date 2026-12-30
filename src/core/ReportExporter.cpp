#include "core/ReportExporter.h"

#include <cmath>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace fc {

namespace {

bool toLocalTm(std::time_t t, std::tm& outTm) {
#ifdef _WIN32
    return localtime_s(&outTm, &t) == 0;
#else
    return localtime_r(&t, &outTm) != nullptr;
#endif
}

bool toUtcTm(std::time_t t, std::tm& outTm) {
#ifdef _WIN32
    return gmtime_s(&outTm, &t) == 0;
#else
    return gmtime_r(&t, &outTm) != nullptr;
#endif
}

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

std::string csvEscape(const std::string& s) {
    bool needsQuote = false;
    for (char c : s) {
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            needsQuote = true;
            break;
        }
    }
    if (!needsQuote) return s;
    std::string out;
    out.reserve(s.size() + 4);
    out.push_back('"');
    for (char c : s) {
        if (c == '"') out += "\"\"";
        else out.push_back(c);
    }
    out.push_back('"');
    return out;
}

} // namespace

std::string formatSize(uint64_t bytes) {
    static const char* kUnits[] = {"B", "KB", "MB", "GB", "TB", "PB"};
    double val = static_cast<double>(bytes);
    int unit = 0;
    while (val >= 1024.0 && unit < 5) {
        val /= 1024.0;
        ++unit;
    }
    std::ostringstream oss;
    if (unit == 0) {
        oss << bytes << " B";
    } else {
        oss << std::fixed << std::setprecision(val >= 100.0 ? 1 : 2) << val << " " << kUnits[unit];
    }
    return oss.str();
}

std::string formatTimestamp(int64_t epochSeconds, bool valid) {
    if (!valid) return "";
    std::time_t tt = static_cast<std::time_t>(epochSeconds);
    std::tm tmVal{};
    if (!toLocalTm(tt, tmVal)) return "";
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d",
                  tmVal.tm_year + 1900, tmVal.tm_mon + 1, tmVal.tm_mday,
                  tmVal.tm_hour, tmVal.tm_min, tmVal.tm_sec);
    return buf;
}

std::string currentIso8601Local() {
    std::time_t now = std::time(nullptr);
    std::tm localTm{};
    std::tm utcTm{};
    if (!toLocalTm(now, localTm) || !toUtcTm(now, utcTm)) {
        return "";
    }
    // Compute local offset in minutes
    std::tm utcCopy = utcTm;
    utcCopy.tm_isdst = -1;
    std::tm localCopy = localTm;
    localCopy.tm_isdst = -1;
    double diffSec = std::difftime(std::mktime(&localCopy), std::mktime(&utcCopy));
    int offsetMin = static_cast<int>(std::llround(diffSec / 60.0));
    char sign = offsetMin >= 0 ? '+' : '-';
    int absMin = std::abs(offsetMin);

    char buf[40];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d%c%02d:%02d",
                  localTm.tm_year + 1900, localTm.tm_mon + 1, localTm.tm_mday,
                  localTm.tm_hour, localTm.tm_min, localTm.tm_sec,
                  sign, absMin / 60, absMin % 60);
    return buf;
}

bool exportJson(const ScanResult& result, const std::filesystem::path& outputPath, std::string* errorMsg) {
    std::ofstream out(outputPath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        if (errorMsg) *errorMsg = "Failed to open output JSON file for writing";
        return false;
    }

    out << "{\n";
    out << "  \"tool\": \"FileCensus\",\n";
    out << "  \"version\": \"" << FILECENSUS_VERSION << "\",\n";
    out << "  \"generatedAt\": \"" << jsonEscape(result.generatedAt) << "\",\n";
    out << "  \"partial\": " << (result.partial ? "true" : "false") << ",\n";

    out << "  \"roots\": [";
    for (std::size_t i = 0; i < result.roots.size(); ++i) {
        if (i > 0) out << ", ";
        out << "\"" << jsonEscape(result.roots[i]) << "\"";
    }
    out << "],\n";

    out << "  \"totals\": {\n";
    out << "    \"files\": " << result.totalFiles << ",\n";
    out << "    \"sizeBytes\": " << result.totalSize << ",\n";
    out << "    \"oldest\": \"" << jsonEscape(formatTimestamp(result.oldest, result.hasValidTime())) << "\",\n";
    out << "    \"newest\": \"" << jsonEscape(formatTimestamp(result.newest, result.hasValidTime())) << "\",\n";
    out << "    \"oldestEpoch\": " << (result.hasValidTime() ? result.oldest : 0) << ",\n";
    out << "    \"newestEpoch\": " << (result.hasValidTime() ? result.newest : 0) << ",\n";
    out << "    \"scanSeconds\": " << std::fixed << std::setprecision(3) << result.scanSeconds << "\n";
    out << "  },\n";

    // byExtension
    out << "  \"byExtension\": [\n";
    for (std::size_t i = 0; i < result.byExtSorted.size(); ++i) {
        const auto& row = result.byExtSorted[i];
        out << "    { \"ext\": \"" << jsonEscape(row.ext) << "\""
            << ", \"count\": " << row.count
            << ", \"sizeBytes\": " << row.totalSize
            << ", \"oldest\": \"" << jsonEscape(formatTimestamp(row.oldest, row.hasValidTime())) << "\""
            << ", \"newest\": \"" << jsonEscape(formatTimestamp(row.newest, row.hasValidTime())) << "\""
            << ", \"oldestEpoch\": " << (row.hasValidTime() ? row.oldest : 0)
            << ", \"newestEpoch\": " << (row.hasValidTime() ? row.newest : 0)
            << " }" << (i + 1 < result.byExtSorted.size() ? "," : "") << "\n";
    }
    out << "  ],\n";

    // byCategory
    out << "  \"byCategory\": [\n";
    for (std::size_t i = 0; i < result.byCategory.size(); ++i) {
        const auto& cat = result.byCategory[i];
        out << "    { \"category\": \"" << jsonEscape(cat.category) << "\""
            << ", \"count\": " << cat.count
            << ", \"sizeBytes\": " << cat.totalSize
            << " }" << (i + 1 < result.byCategory.size() ? "," : "") << "\n";
    }
    out << "  ],\n";

    // largestFolders
    out << "  \"largestFolders\": [\n";
    for (std::size_t i = 0; i < result.largestFolders.size(); ++i) {
        const auto& f = result.largestFolders[i];
        out << "    { \"path\": \"" << jsonEscape(f.path) << "\""
            << ", \"sizeBytes\": " << f.sizeBytes
            << ", \"files\": " << f.files
            << " }" << (i + 1 < result.largestFolders.size() ? "," : "") << "\n";
    }
    out << "  ],\n";

    // largestFiles
    out << "  \"largestFiles\": [\n";
    for (std::size_t i = 0; i < result.largestFiles.size(); ++i) {
        const auto& f = result.largestFiles[i];
        out << "    { \"path\": \"" << jsonEscape(f.path) << "\""
            << ", \"sizeBytes\": " << f.sizeBytes
            << ", \"modified\": \"" << jsonEscape(formatTimestamp(f.modified, f.hasModified)) << "\""
            << " }" << (i + 1 < result.largestFiles.size() ? "," : "") << "\n";
    }
    out << "  ],\n";

    // unreadable
    out << "  \"unreadable\": [\n";
    for (std::size_t i = 0; i < result.unreadable.size(); ++i) {
        const auto& u = result.unreadable[i];
        out << "    { \"path\": \"" << jsonEscape(u.path) << "\""
            << ", \"reason\": \"" << jsonEscape(u.reason) << "\""
            << " }" << (i + 1 < result.unreadable.size() ? "," : "") << "\n";
    }
    out << "  ]\n";
    out << "}\n";

    if (!out.good()) {
        if (errorMsg) *errorMsg = "Error occurred while writing JSON report";
        return false;
    }
    return true;
}

bool exportCsv(const ScanResult& result, const std::filesystem::path& outputPath, std::string* errorMsg) {
    std::ofstream out(outputPath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        if (errorMsg) *errorMsg = "Failed to open output CSV file for writing";
        return false;
    }

    // Write UTF-8 BOM so Microsoft Excel opens Chinese headers/categories cleanly.
    out.write("\xEF\xBB\xBF", 3);

    out << "# FileCensus Report\n";
    out << "GeneratedAt," << csvEscape(result.generatedAt) << "\n";
    out << "Partial," << (result.partial ? "true" : "false") << "\n";
    out << "TotalFiles," << result.totalFiles << "\n";
    out << "TotalSizeBytes," << result.totalSize << "\n";
    out << "ScanSeconds," << std::fixed << std::setprecision(3) << result.scanSeconds << "\n\n";

    out << "# By Extension\n";
    out << "Extension,Files,SizeBytes,SizePercent,OldestModified,NewestModified\n";
    for (const auto& row : result.byExtSorted) {
        double pct = result.totalSize > 0
                         ? (static_cast<double>(row.totalSize) * 100.0 / static_cast<double>(result.totalSize))
                         : 0.0;
        out << csvEscape(row.ext) << ","
            << row.count << ","
            << row.totalSize << ","
            << std::fixed << std::setprecision(2) << pct << "%,"
            << csvEscape(formatTimestamp(row.oldest, row.hasValidTime())) << ","
            << csvEscape(formatTimestamp(row.newest, row.hasValidTime())) << "\n";
    }

    out << "\n# By Category\n";
    out << "Category,Files,SizeBytes,SizePercent\n";
    for (const auto& cat : result.byCategory) {
        double pct = result.totalSize > 0
                         ? (static_cast<double>(cat.totalSize) * 100.0 / static_cast<double>(result.totalSize))
                         : 0.0;
        out << csvEscape(cat.category) << ","
            << cat.count << ","
            << cat.totalSize << ","
            << std::fixed << std::setprecision(2) << pct << "%\n";
    }

    if (!result.unreadable.empty()) {
        out << "\n# Unreadable\n";
        out << "Path,Reason\n";
        for (const auto& u : result.unreadable) {
            out << csvEscape(u.path) << "," << csvEscape(u.reason) << "\n";
        }
    }

    if (!out.good()) {
        if (errorMsg) *errorMsg = "Error occurred while writing CSV report";
        return false;
    }
    return true;
}

} // namespace fc
