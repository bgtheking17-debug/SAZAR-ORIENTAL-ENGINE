#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sazar {

enum class FileCategory {
    Unknown,
    WavAudio,
    SoundFont2,
    ZipArchive,
    KorgSet,
    KorgBinaryResource, // PCM, KMP, PCG, KST
    SamplerPatch,       // TXPROG, TXPERF
    SystemUpdatePackage // PKG, UPD
};

struct FileInspectionReport {
    std::string filePath;
    std::string extensionLower;
    uint64_t fileSizeBytes = 0;
    FileCategory category = FileCategory::Unknown;
    std::string headerHex;
    std::string statusNote;
};

class FileAnalyzer {
public:
    static std::string toLowerAscii(std::string input);
    static std::string getExtensionLower(const std::string& filePath);
    static FileCategory classifyByExtension(const std::string& extLower);
    static std::string categoryToString(FileCategory category);
    static FileInspectionReport inspectFile(const std::string& filePath);
    static std::vector<FileInspectionReport> scanDirectory(const std::string& directoryPath,
                                                           size_t maxFiles = 100000);
};

} // namespace sazar
