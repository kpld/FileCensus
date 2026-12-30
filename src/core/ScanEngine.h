#pragma once

#include "core/CategoryConfig.h"
#include "core/ScanTypes.h"

#include <atomic>
#include <functional>

namespace fc {

using ProgressCallback = std::function<void(const ScanProgress&)>;

class ScanEngine {
public:
    ScanEngine() = default;

    // Runs a strictly read-only metadata scan over options.roots.
    // Never opens any data file for reading, never writes to scanned directories, never uses network.
    ScanResult scan(const ScanOptions& options,
                    const CategoryConfig& categories,
                    std::atomic<bool>& cancelFlag,
                    const ProgressCallback& progressCb = nullptr) const;
};

} // namespace fc
