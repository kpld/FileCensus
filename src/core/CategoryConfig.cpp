#include "core/CategoryConfig.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace fc {

namespace {

std::string toLowerAscii(std::string s) {
    for (char& ch : s) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return s;
}

// Minimal, dependency-free JSON parser tailored for categories.json.
// Note: Only ever used for our own small categories.json config file — never on scanned data files.
class SimpleJsonParser {
public:
    explicit SimpleJsonParser(const std::string& src) : m_s(src), m_pos(0) {}

    bool parseCategories(std::vector<std::pair<std::string, std::vector<std::string>>>& outCats,
                         std::string& outFallback,
                         std::string& err) {
        skipWs();
        if (!consume('{')) {
            err = "Expected '{' at start of categories config";
            return false;
        }
        while (true) {
            skipWs();
            if (peek() == '}') {
                ++m_pos;
                return true;
            }
            std::string key;
            if (!parseString(key)) {
                err = "Expected string key in root object";
                return false;
            }
            skipWs();
            if (!consume(':')) {
                err = "Expected ':' after key";
                return false;
            }
            skipWs();
            if (key == "categories") {
                if (!parseCategoryArray(outCats, err)) return false;
            } else if (key == "fallbackCategory") {
                if (!parseString(outFallback)) {
                    err = "Expected string for fallbackCategory";
                    return false;
                }
            } else {
                if (!skipValue(err)) return false;
            }
            skipWs();
            if (peek() == ',') {
                ++m_pos;
            } else if (peek() == '}') {
                ++m_pos;
                return true;
            } else {
                err = "Expected ',' or '}' in root object";
                return false;
            }
        }
    }

private:
    const std::string& m_s;
    std::size_t m_pos;

    char peek() const {
        return m_pos < m_s.size() ? m_s[m_pos] : '\0';
    }

    void skipWs() {
        while (m_pos < m_s.size() &&
               (m_s[m_pos] == ' ' || m_s[m_pos] == '\t' || m_s[m_pos] == '\r' || m_s[m_pos] == '\n')) {
            ++m_pos;
        }
    }

    bool consume(char c) {
        if (peek() == c) {
            ++m_pos;
            return true;
        }
        return false;
    }

    bool parseString(std::string& out) {
        out.clear();
        if (!consume('"')) return false;
        while (m_pos < m_s.size()) {
            char c = m_s[m_pos++];
            if (c == '"') return true;
            if (c == '\\') {
                if (m_pos >= m_s.size()) return false;
                char esc = m_s[m_pos++];
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    default: out.push_back(esc); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parseStringArray(std::vector<std::string>& out, std::string& err) {
        out.clear();
        if (!consume('[')) {
            err = "Expected '[' for extensions array";
            return false;
        }
        skipWs();
        if (peek() == ']') {
            ++m_pos;
            return true;
        }
        while (true) {
            skipWs();
            std::string val;
            if (!parseString(val)) {
                err = "Expected string inside extensions array";
                return false;
            }
            out.push_back(std::move(val));
            skipWs();
            if (peek() == ',') {
                ++m_pos;
            } else if (peek() == ']') {
                ++m_pos;
                return true;
            } else {
                err = "Expected ',' or ']' in extensions array";
                return false;
            }
        }
    }

    bool parseCategoryArray(std::vector<std::pair<std::string, std::vector<std::string>>>& out, std::string& err) {
        out.clear();
        if (!consume('[')) {
            err = "Expected '[' for categories";
            return false;
        }
        skipWs();
        if (peek() == ']') {
            ++m_pos;
            return true;
        }
        while (true) {
            skipWs();
            if (!consume('{')) {
                err = "Expected '{' for category object";
                return false;
            }
            std::string name;
            std::vector<std::string> exts;
            while (true) {
                skipWs();
                if (peek() == '}') {
                    ++m_pos;
                    break;
                }
                std::string k;
                if (!parseString(k)) {
                    err = "Expected key in category object";
                    return false;
                }
                skipWs();
                if (!consume(':')) {
                    err = "Expected ':' in category object";
                    return false;
                }
                skipWs();
                if (k == "name") {
                    if (!parseString(name)) {
                        err = "Expected string for category name";
                        return false;
                    }
                } else if (k == "extensions") {
                    if (!parseStringArray(exts, err)) return false;
                } else {
                    if (!skipValue(err)) return false;
                }
                skipWs();
                if (peek() == ',') {
                    ++m_pos;
                } else if (peek() == '}') {
                    ++m_pos;
                    break;
                } else {
                    err = "Expected ',' or '}' in category object";
                    return false;
                }
            }
            if (!name.empty()) {
                out.emplace_back(std::move(name), std::move(exts));
            }
            skipWs();
            if (peek() == ',') {
                ++m_pos;
            } else if (peek() == ']') {
                ++m_pos;
                return true;
            } else {
                err = "Expected ',' or ']' in categories array";
                return false;
            }
        }
    }

    bool skipValue(std::string& err) {
        skipWs();
        char c = peek();
        if (c == '"') {
            std::string dummy;
            return parseString(dummy);
        }
        if (c == '{') {
            ++m_pos;
            skipWs();
            if (peek() == '}') { ++m_pos; return true; }
            while (true) {
                skipWs();
                std::string dummy;
                if (!parseString(dummy)) { err = "Invalid skipped object key"; return false; }
                skipWs();
                if (!consume(':')) { err = "Expected ':' in skipped object"; return false; }
                if (!skipValue(err)) return false;
                skipWs();
                if (peek() == ',') { ++m_pos; }
                else if (peek() == '}') { ++m_pos; return true; }
                else { err = "Invalid skipped object"; return false; }
            }
        }
        if (c == '[') {
            ++m_pos;
            skipWs();
            if (peek() == ']') { ++m_pos; return true; }
            while (true) {
                if (!skipValue(err)) return false;
                skipWs();
                if (peek() == ',') { ++m_pos; }
                else if (peek() == ']') { ++m_pos; return true; }
                else { err = "Invalid skipped array"; return false; }
            }
        }
        while (m_pos < m_s.size() && m_s[m_pos] != ',' && m_s[m_pos] != '}' && m_s[m_pos] != ']' &&
               !std::isspace(static_cast<unsigned char>(m_s[m_pos]))) {
            ++m_pos;
        }
        return true;
    }
};

} // namespace

CategoryConfig::CategoryConfig() {
    loadDefaults();
}

void CategoryConfig::loadDefaults() {
    m_extToCategory.clear();
    m_order.clear();
    m_fallback = "Other";

    const std::vector<std::pair<std::string, std::vector<std::string>>> defaults = {
        {"Documents", {"pdf", "doc", "docx", "xls", "xlsx", "ppt", "pptx", "txt", "md", "odt", "rtf", "csv"}},
        {"Images", {"jpg", "jpeg", "png", "gif", "bmp", "tiff", "tif", "svg", "webp", "ico", "heic"}},
        {"Videos", {"mp4", "mkv", "avi", "mov", "wmv", "flv", "webm", "m4v"}},
        {"Audio", {"mp3", "wav", "flac", "ogg", "aac", "m4a", "wma"}},
        {"Archives", {"zip", "rar", "7z", "tar", "gz", "bz2", "xz", "tgz"}},
        {"Design/CAD", {"dwg", "dxf", "step", "stp", "iges", "igs", "sldprt", "sldasm", "stl", "obj", "psd", "ai"}},
        {"Code", {"c", "cpp", "cc", "cxx", "h", "hpp", "py", "js", "ts", "jsx", "tsx", "java", "cs", "go", "rs", "json", "xml", "yaml", "yml", "cmake", "sh", "ps1", "bat"}}
    };

    for (const auto& [cat, exts] : defaults) {
        m_order.push_back(cat);
        for (const auto& ext : exts) {
            m_extToCategory[ext] = cat;
        }
    }
    m_order.push_back(m_fallback);
}

bool CategoryConfig::loadFromFile(const std::filesystem::path& filePath, std::string* errorMsg) {
    std::ifstream in(filePath, std::ios::binary);
    if (!in.is_open()) {
        if (errorMsg) *errorMsg = "Could not open categories config file";
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    std::string content = ss.str();

    // Strip UTF-8 BOM if present
    if (content.size() >= 3 &&
        static_cast<unsigned char>(content[0]) == 0xEF &&
        static_cast<unsigned char>(content[1]) == 0xBB &&
        static_cast<unsigned char>(content[2]) == 0xBF) {
        content.erase(0, 3);
    }

    std::vector<std::pair<std::string, std::vector<std::string>>> parsedCats;
    std::string fallback = "Other";
    std::string err;
    SimpleJsonParser parser(content);
    if (!parser.parseCategories(parsedCats, fallback, err)) {
        if (errorMsg) *errorMsg = err;
        return false;
    }

    m_extToCategory.clear();
    m_order.clear();
    m_fallback = fallback.empty() ? "Other" : fallback;

    for (const auto& [cat, exts] : parsedCats) {
        if (std::find(m_order.begin(), m_order.end(), cat) == m_order.end()) {
            m_order.push_back(cat);
        }
        for (const auto& ext : exts) {
            std::string normalized = toLowerAscii(ext);
            if (!normalized.empty() && normalized[0] == '.') {
                normalized.erase(0, 1);
            }
            if (!normalized.empty()) {
                m_extToCategory[normalized] = cat;
            }
        }
    }
    if (std::find(m_order.begin(), m_order.end(), m_fallback) == m_order.end()) {
        m_order.push_back(m_fallback);
    }
    return true;
}

const std::string& CategoryConfig::classify(const std::string& lowerExt) const {
    auto it = m_extToCategory.find(lowerExt);
    if (it != m_extToCategory.end()) {
        return it->second;
    }
    return m_fallback;
}

std::vector<CategoryStat> CategoryConfig::aggregate(const std::unordered_map<std::string, ExtStat>& byExt) const {
    std::unordered_map<std::string, CategoryStat> totals;
    for (const auto& cat : m_order) {
        totals[cat] = CategoryStat{cat, 0, 0};
    }

    for (const auto& [ext, stat] : byExt) {
        const std::string& cat = classify(ext);
        auto& entry = totals[cat];
        if (entry.category.empty()) {
            entry.category = cat;
        }
        entry.count += stat.count;
        entry.totalSize += stat.totalSize;
    }

    std::vector<CategoryStat> result;
    result.reserve(totals.size());
    for (const auto& cat : m_order) {
        auto it = totals.find(cat);
        if (it != totals.end() && it->second.count > 0) {
            result.push_back(it->second);
        }
    }

    std::sort(result.begin(), result.end(), [](const CategoryStat& a, const CategoryStat& b) {
        if (a.totalSize != b.totalSize) return a.totalSize > b.totalSize;
        if (a.count != b.count) return a.count > b.count;
        return a.category < b.category;
    });
    return result;
}

} // namespace fc
