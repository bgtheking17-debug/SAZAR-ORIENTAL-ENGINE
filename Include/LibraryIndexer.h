#pragma once

#include "FileAnalyzer.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace sazar {

struct LibraryIndexSummary {
    size_t totalFilesScanned = 0;
    uint64_t totalBytesScanned = 0;
    size_t wavCount = 0;
    size_t sf2Count = 0;
    size_t zipCount = 0;
    size_t korgSetCount = 0;
    size_t korgBinaryCount = 0;
    size_t samplerPatchCount = 0;
    size_t systemPackageCount = 0;
    size_t unknownCount = 0;
    std::vector<FileInspectionReport> entries;
};

class LibraryIndexer {
public:
    // Scans a local folder safely and summarizes discovered file types and sizes.
    static LibraryIndexSummary indexDirectory(const std::string& directoryPath,
                                              size_t maxFiles = 100000);

    // Formats a plain summary report suitable for logs or UI display.
    static std::string formatSummaryText(const LibraryIndexSummary& summary);
};

} // namespace sazar
