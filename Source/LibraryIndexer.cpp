#include "LibraryIndexer.h"

#include <sstream>

namespace sazar {

LibraryIndexSummary LibraryIndexer::indexDirectory(const std::string& directoryPath,
                                                 size_t maxFiles) {
    LibraryIndexSummary summary;
    summary.entries = FileAnalyzer::scanDirectory(directoryPath, maxFiles);
    summary.totalFilesScanned = summary.entries.size();

    for (const auto& entry : summary.entries) {
        summary.totalBytesScanned += entry.fileSizeBytes;
        switch (entry.category) {
            case FileCategory::WavAudio:
                ++summary.wavCount;
                break;
            case FileCategory::SoundFont2:
                ++summary.sf2Count;
                break;
            case FileCategory::ZipArchive:
                ++summary.zipCount;
                break;
            case FileCategory::KorgSet:
                ++summary.korgSetCount;
                break;
            case FileCategory::KorgBinaryResource:
                ++summary.korgBinaryCount;
                break;
            case FileCategory::SamplerPatch:
                ++summary.samplerPatchCount;
                break;
            case FileCategory::SystemUpdatePackage:
                ++summary.systemPackageCount;
                break;
            case FileCategory::Unknown:
            default:
                ++summary.unknownCount;
                break;
        }
    }

    return summary;
}

std::string LibraryIndexer::formatSummaryText(const LibraryIndexSummary& summary) {
    std::ostringstream oss;
    oss << "SAZAR Library Index Summary\n"
        << "Total Files: " << summary.totalFilesScanned << "\n"
        << "Total Bytes: " << summary.totalBytesScanned << "\n"
        << "WAV: " << summary.wavCount << "\n"
        << "SF2: " << summary.sf2Count << "\n"
        << "ZIP: " << summary.zipCount << "\n"
        << "SET: " << summary.korgSetCount << "\n"
        << "KORG Binary (PCM/KMP/PCG/KST): " << summary.korgBinaryCount << "\n"
        << "Sampler Patch (TXPROG/TXPERF): " << summary.samplerPatchCount << "\n"
        << "System Package (PKG/UPD): " << summary.systemPackageCount << "\n"
        << "Unknown: " << summary.unknownCount << "\n";
    return oss.str();
}

} // namespace sazar
