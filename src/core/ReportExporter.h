#pragma once

#include "core/ScanTypes.h"

#include <filesystem>
#include <string>

namespace fc {

// Human-readable byte size formatting (e.g., "1.23 GB").
std::string formatSize(uint64_t bytes);

// Format Unix epoch seconds as local ISO-8601 "YYYY-MM-DDTHH:MM:SS" (or empty string if invalid).
std::string formatTimestamp(int64_t epochSeconds, bool valid = true);

// Current local time as ISO-8601 with timezone offset, e.g. "2026-11-25T16:40:00+08:00".
std::string currentIso8601Local();

// Export full report to JSON (Section 6 schema).
bool exportJson(const ScanResult& result, const std::filesystem::path& outputPath, std::string* errorMsg = nullptr);

// Export extension and category tables to CSV (UTF-8 with BOM for Excel compatibility).
bool exportCsv(const ScanResult& result, const std::filesystem::path& outputPath, std::string* errorMsg = nullptr);

} // namespace fc
