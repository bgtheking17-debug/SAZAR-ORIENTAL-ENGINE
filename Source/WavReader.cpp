#include "WavReader.h"

#include <array>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace sazar {

namespace {

uint16_t readLe16(const std::array<uint8_t, 4>& buf, size_t offset = 0) {
    return static_cast<uint16_t>(buf[offset]) |
           static_cast<uint16_t>(static_cast<uint16_t>(buf[offset + 1]) << 8);
}

uint32_t readLe32(const std::array<uint8_t, 4>& buf, size_t offset = 0) {
    return static_cast<uint32_t>(buf[offset]) |
           (static_cast<uint32_t>(buf[offset + 1]) << 8) |
           (static_cast<uint32_t>(buf[offset + 2]) << 16) |
           (static_cast<uint32_t>(buf[offset + 3]) << 24);
}

bool readExact(std::ifstream& stream, uint8_t* dst, size_t count) {
    stream.read(reinterpret_cast<char*>(dst), static_cast<std::streamsize>(count));
    return stream.gcount() == static_cast<std::streamsize>(count);
}

bool equalsFourCC(const std::array<uint8_t, 4>& tag, const char* fourcc) {
    return tag[0] == static_cast<uint8_t>(fourcc[0]) &&
           tag[1] == static_cast<uint8_t>(fourcc[1]) &&
           tag[2] == static_cast<uint8_t>(fourcc[2]) &&
           tag[3] == static_cast<uint8_t>(fourcc[3]);
}

} // namespace

WavHeaderInfo WavReader::readHeader(const std::string& filePath) {
    WavHeaderInfo info;

    std::error_code ec;
    const fs::path p(filePath);
    if (!fs::exists(p, ec) || ec || !fs::is_regular_file(p, ec) || ec) {
        info.statusMessage = "WAV file not found or not a regular file.";
        return info;
    }

    std::ifstream stream(p, std::ios::binary);
    if (!stream.is_open()) {
        info.statusMessage = "Unable to open WAV file.";
        return info;
    }

    std::array<uint8_t, 12> riffHeader{};
    if (!readExact(stream, riffHeader.data(), riffHeader.size())) {
        info.statusMessage = "File too short for RIFF/WAVE header.";
        return info;
    }

    std::array<uint8_t, 4> chunkId{riffHeader[0], riffHeader[1], riffHeader[2], riffHeader[3]};
    std::array<uint8_t, 4> formType{riffHeader[8], riffHeader[9], riffHeader[10], riffHeader[11]};

    if (!equalsFourCC(chunkId, "RIFF") || !equalsFourCC(formType, "WAVE")) {
        info.statusMessage = "Not a valid RIFF WAVE container.";
        return info;
    }

    bool foundFmt = false;
    bool foundData = false;

    while (stream.good()) {
        std::array<uint8_t, 8> subHeader{};
        if (!readExact(stream, subHeader.data(), subHeader.size())) {
            break;
        }

        std::array<uint8_t, 4> subId{subHeader[0], subHeader[1], subHeader[2], subHeader[3]};
        std::array<uint8_t, 4> sizeBuf{subHeader[4], subHeader[5], subHeader[6], subHeader[7]};
        const uint32_t subSize = readLe32(sizeBuf, 0);

        if (equalsFourCC(subId, "fmt ") && subSize >= 16) {
            std::array<uint8_t, 16> fmtBytes{};
            if (!readExact(stream, fmtBytes.data(), fmtBytes.size())) {
                info.statusMessage = "Truncated fmt chunk.";
                return info;
            }

            std::array<uint8_t, 4> w0{fmtBytes[0], fmtBytes[1], fmtBytes[2], fmtBytes[3]};
            std::array<uint8_t, 4> w4{fmtBytes[4], fmtBytes[5], fmtBytes[6], fmtBytes[7]};
            std::array<uint8_t, 4> w8{fmtBytes[8], fmtBytes[9], fmtBytes[10], fmtBytes[11]};
            std::array<uint8_t, 4> w12{fmtBytes[12], fmtBytes[13], fmtBytes[14], fmtBytes[15]};

            info.audioFormat = readLe16(w0, 0);
            info.numChannels = readLe16(w0, 2);
            info.sampleRate = readLe32(w4, 0);
            info.byteRate = readLe32(w8, 0);
            info.blockAlign = readLe16(w12, 0);
            info.bitsPerSample = readLe16(w12, 2);
            foundFmt = true;

            const uint64_t remainingInFmt = static_cast<uint64_t>(subSize) - 16ULL;
            if (remainingInFmt > 0) {
                stream.seekg(static_cast<std::streamoff>(remainingInFmt), std::ios::cur);
            }
        } else if (equalsFourCC(subId, "data")) {
            info.dataChunkBytes = subSize;
            foundData = true;
            stream.seekg(static_cast<std::streamoff>(subSize), std::ios::cur);
        } else if (equalsFourCC(subId, "smpl") && subSize >= 36 + 24) {
            // Standard smpl header is 36 bytes followed by sample loops (24 bytes each).
            std::array<uint8_t, 36> smplHeader{};
            if (!readExact(stream, smplHeader.data(), smplHeader.size())) {
                info.statusMessage = "Truncated smpl chunk.";
                return info;
            }
            std::array<uint8_t, 4> numLoopsBuf{
                smplHeader[28], smplHeader[29], smplHeader[30], smplHeader[31]};
            const uint32_t numSampleLoops = readLe32(numLoopsBuf, 0);

            if (numSampleLoops >= 1 && subSize >= 36 + 24) {
                std::array<uint8_t, 24> loopBuf{};
                if (readExact(stream, loopBuf.data(), loopBuf.size())) {
                    std::array<uint8_t, 4> startBuf{loopBuf[8], loopBuf[9], loopBuf[10], loopBuf[11]};
                    std::array<uint8_t, 4> endBuf{loopBuf[12], loopBuf[13], loopBuf[14], loopBuf[15]};
                    info.hasSampleLoop = true;
                    info.loopStartSample = readLe32(startBuf, 0);
                    info.loopEndSample = readLe32(endBuf, 0);
                }
                const uint64_t extraLoops = static_cast<uint64_t>(numSampleLoops - 1) * 24ULL;
                const uint64_t alreadyRead = 36ULL + 24ULL;
                if (static_cast<uint64_t>(subSize) > alreadyRead + extraLoops) {
                    stream.seekg(static_cast<std::streamoff>(
                        static_cast<uint64_t>(subSize) - alreadyRead - extraLoops), std::ios::cur);
                }
            } else {
                const uint64_t rem = static_cast<uint64_t>(subSize) - 36ULL;
                stream.seekg(static_cast<std::streamoff>(rem), std::ios::cur);
            }
        } else {
            stream.seekg(static_cast<std::streamoff>(subSize), std::ios::cur);
        }

        if (!stream.good()) {
            break;
        }

        // RIFF chunks are padded to even byte boundaries.
        if ((subSize & 1U) != 0U) {
            stream.seekg(1, std::ios::cur);
        }
    }

    if (!foundFmt || !foundData || info.sampleRate == 0 || info.numChannels == 0) {
        info.statusMessage = "Incomplete WAVE chunks (missing fmt or data or zero rate/channels).";
        return info;
    }

    info.isValidRiffWave = true;
    info.statusMessage = "Valid RIFF WAVE header parsed.";
    return info;
}

} // namespace sazar
