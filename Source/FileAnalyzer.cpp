#include "FileAnalyzer.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;

namespace sazar {

namespace {

std::string bytesToHex(const std::vector<uint8_t>& bytes) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (size_t i = 0; i < bytes.size(); ++i) {
        if (i > 0) {
            oss << ' ';
        }
        oss << std::setw(2) << static_cast<unsigned int>(bytes[i]);
    }
    return oss.str();
}

bool startsWithAscii(const std::vector<uint8_t>& data, const char* literal) {
    const size_t len = std::char_traits<char>::length(literal);
    if (data.size() < len) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        if (static_cast<char>(data[i]) != literal[i]) {
            return false;
        }
    }
    return true;
}

} // namespace

std::string FileAnalyzer::toLowerAscii(std::string input) {
    std::transform(input.begin(), input.end(), input.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return input;
}

std::string FileAnalyzer::getExtensionLower(const std::string& filePath) {
    fs::path p(filePath);
    return toLowerAscii(p.extension().string());
}

FileCategory FileAnalyzer::classifyByExtension(const std::string& extLower) {
    if (extLower == ".wav") {
        return FileCategory::WavAudio;
    }
    if (extLower == ".sf2") {
        return FileCategory::SoundFont2;
    }
    if (extLower == ".zip") {
        return FileCategory::ZipArchive;
    }
    if (extLower == ".set") {
        return FileCategory::KorgSet;
    }
    if (extLower == ".pcm" || extLower == ".kmp" || extLower == ".pcg" || extLower == ".kst") {
        return FileCategory::KorgBinaryResource;
    }
    if (extLower == ".txprog" || extLower == ".txperf") {
        return FileCategory::SamplerPatch;
    }
    if (extLower == ".pkg" || extLower == ".upd") {
        return FileCategory::SystemUpdatePackage;
    }
    return FileCategory::Unknown;
}

std::string FileAnalyzer::categoryToString(FileCategory category) {
    switch (category) {
        case FileCategory::WavAudio:            return "WAV Audio";
        case FileCategory::SoundFont2:          return "SoundFont 2 (SF2)";
        case FileCategory::ZipArchive:          return "ZIP Archive";
        case FileCategory::KorgSet:             return "KORG SET";
        case FileCategory::KorgBinaryResource:  return "KORG Binary Resource (PCM/KMP/PCG/KST)";
        case FileCategory::SamplerPatch:        return "Sampler Patch (TXPROG/TXPERF)";
        case FileCategory::SystemUpdatePackage: return "System Update Package (PKG/UPD)";
        case FileCategory::Unknown:
        default:                                return "Unknown";
    }
}

FileInspectionReport FileAnalyzer::inspectFile(const std::string& filePath) {
    FileInspectionReport report;
    report.filePath = filePath;
    report.extensionLower = getExtensionLower(filePath);
    report.category = classifyByExtension(report.extensionLower);

    std::error_code ec;
    const fs::path p(filePath);
    if (!fs::exists(p, ec) || ec) {
        report.statusNote = "File does not exist or cannot be accessed.";
        return report;
    }

    if (fs::is_directory(p, ec)) {
        if (report.extensionLower == ".set") {
            report.category = FileCategory::KorgSet;
            report.statusNote = "SET directory detected; inspect contained entries safely.";
        } else {
            report.statusNote = "Directory entry (not a single file).";
        }
        return report;
    }

    report.fileSizeBytes = fs::file_size(p, ec);
    if (ec) {
        report.fileSizeBytes = 0;
        report.statusNote = "Could not read file size.";
        return report;
    }

    std::ifstream stream(p, std::ios::binary);
    if (!stream.is_open()) {
        report.statusNote = "Could not open file in binary mode (may be locked or protected).";
        return report;
    }

    std::vector<uint8_t> header(16, 0);
    stream.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
    const auto bytesRead = static_cast<size_t>(stream.gcount());
    header.resize(bytesRead);
    report.headerHex = bytesToHex(header);

    if (report.fileSizeBytes == 0 || bytesRead == 0) {
        report.statusNote = "Empty file (0 bytes).";
        return report;
    }

    switch (report.category) {
        case FileCategory::WavAudio:
            if (startsWithAscii(header, "RIFF")) {
                report.statusNote = "RIFF header detected; eligible for WAV audio parsing.";
            } else {
                report.statusNote = "WAV extension without RIFF header; verify file integrity.";
            }
            break;
        case FileCategory::SoundFont2:
            if (startsWithAscii(header, "RIFF")) {
                report.statusNote = "RIFF container header detected for SF2.";
            } else {
                report.statusNote = "SF2 extension without standard RIFF header.";
            }
            break;
        case FileCategory::ZipArchive:
            if (header.size() >= 2 && header[0] == 0x50 && header[1] == 0x4B) {
                report.statusNote = "ZIP signature detected; safe archive inspection required.";
            } else {
                report.statusNote = "ZIP extension without PK header.";
            }
            break;
        case FileCategory::KorgSet:
        case FileCategory::KorgBinaryResource:
            report.statusNote = "KORG resource detected; internal layout is proprietary/undocumented in reference set—no layout guessed.";
            break;
        case FileCategory::SamplerPatch:
            report.statusNote = "Sampler patch extension detected; inspect with verified example files.";
            break;
        case FileCategory::SystemUpdatePackage:
            report.statusNote = "System update package detected; not an instrument preset.";
            break;
        case FileCategory::Unknown:
        default:
            report.statusNote = "Unrecognized extension; safe header inspection only.";
            break;
    }

    return report;
}

std::vector<FileInspectionReport> FileAnalyzer::scanDirectory(const std::string& directoryPath,
                                                              size_t maxFiles) {
    std::vector<FileInspectionReport> results;
    std::error_code ec;
    const fs::path root(directoryPath);
    if (!fs::exists(root, ec) || !fs::is_directory(root, ec)) {
        return results;
    }

    fs::recursive_directory_iterator it(
        root, fs::directory_options::skip_permission_denied, ec);
    fs::recursive_directory_iterator end;

    for (; it != end; it.increment(ec)) {
        if (ec) {
            ec.clear();
            continue;
        }
        if (results.size() >= maxFiles) {
            break;
        }
        if (it->is_regular_file(ec) && !ec) {
            results.push_back(inspectFile(it->path().string()));
        }
    }

    return results;
}

} // namespace sazar
