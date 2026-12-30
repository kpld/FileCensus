#pragma once

#include "core/ScanTypes.h"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace fc {

class CategoryConfig {
public:
    CategoryConfig();

    // Load from JSON config file. Returns true on success; falls back to built-in defaults on failure.
    bool loadFromFile(const std::filesystem::path& filePath, std::string* errorMsg = nullptr);

    // Reset to built-in general-purpose category set.
    void loadDefaults();

    // Map a lowercase extension (without dot) to its category name.
    const std::string& classify(const std::string& lowerExt) const;

    // Aggregate byExt map into ordered CategoryStat vector (executed post-scan, never on hot path).
    std::vector<CategoryStat> aggregate(const std::unordered_map<std::string, ExtStat>& byExt) const;

    const std::vector<std::string>& categoryOrder() const { return m_order; }
    const std::string& fallbackCategory() const { return m_fallback; }

private:
    std::unordered_map<std::string, std::string> m_extToCategory;
    std::vector<std::string> m_order;
    std::string m_fallback = "Other";
};

} // namespace fc
