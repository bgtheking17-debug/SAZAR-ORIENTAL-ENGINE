#include "SampleEngine.h"
#include "WavReader.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace sazar {

namespace {

uint16_t readLe16(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) |
           static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

uint32_t readLe32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

bool equalsFourCC(const uint8_t* p, const char* fourcc) {
    return p[0] == static_cast<uint8_t>(fourcc[0]) &&
           p[1] == static_cast<uint8_t>(fourcc[1]) &&
           p[2] == static_cast<uint8_t>(fourcc[2]) &&
           p[3] == static_cast<uint8_t>(fourcc[3]);
}

float decodeSample(const uint8_t* raw, uint16_t audioFormat, uint16_t bitsPerSample) {
    if (audioFormat == 1) { // Uncompressed PCM
        if (bitsPerSample == 8) {
            const int v = static_cast<int>(raw[0]) - 128;
            return static_cast<float>(v) / 128.0f;
        }
        if (bitsPerSample == 16) {
            const int16_t v = static_cast<int16_t>(readLe16(raw));
            return static_cast<float>(v) / 32768.0f;
        }
        if (bitsPerSample == 24) {
            int32_t v = static_cast<int32_t>(raw[0]) |
                        (static_cast<int32_t>(raw[1]) << 8) |
                        (static_cast<int32_t>(raw[2]) << 16);
            if ((v & 0x00800000) != 0) {
                v |= ~0x00FFFFFF;
            }
            return static_cast<float>(v) / 8388608.0f;
        }
        if (bitsPerSample == 32) {
            const int32_t v = static_cast<int32_t>(readLe32(raw));
            return static_cast<float>(v) / 2147483648.0f;
        }
    } else if (audioFormat == 3 && bitsPerSample == 32) { // IEEE 32-bit float
        float f = 0.0f;
        std::memcpy(&f, raw, sizeof(float));
        return f;
    }
    return 0.0f;
}

} // namespace

LoadedSample SampleEngine::loadWavFromFile(const std::string& filePath) {
    LoadedSample out;
    const WavHeaderInfo header = WavReader::readHeader(filePath);
    if (!header.isValidRiffWave) {
        out.statusMessage = header.statusMessage.empty() ? "Invalid WAV header." : header.statusMessage;
        return out;
    }

    if (header.numChannels == 0 || header.sampleRate == 0) {
        out.statusMessage = "Invalid channel count or sample rate.";
        return out;
    }

    const uint16_t bytesPerSample = static_cast<uint16_t>(header.bitsPerSample / 8U);
    if (bytesPerSample == 0 ||
        !((header.audioFormat == 1 && (header.bitsPerSample == 8 || header.bitsPerSample == 16 ||
                                      header.bitsPerSample == 24 || header.bitsPerSample == 32)) ||
          (header.audioFormat == 3 && header.bitsPerSample == 32))) {
        out.statusMessage = "Unsupported WAV format or bit depth.";
        return out;
    }

    std::ifstream stream(filePath, std::ios::binary);
    if (!stream.is_open()) {
        out.statusMessage = "Unable to open WAV file for reading sample data.";
        return out;
    }

    std::array<uint8_t, 12> riff{};
    stream.read(reinterpret_cast<char*>(riff.data()), 12);
    if (stream.gcount() != 12) {
        out.statusMessage = "Failed reading RIFF header.";
        return out;
    }

    while (stream.good()) {
        std::array<uint8_t, 8> sub{};
        stream.read(reinterpret_cast<char*>(sub.data()), 8);
        if (stream.gcount() != 8) {
            break;
        }

        const uint32_t chunkSize = readLe32(&sub[4]);
        if (equalsFourCC(&sub[0], "data")) {
            const size_t frameSizeBytes = static_cast<size_t>(header.numChannels) * bytesPerSample;
            if (frameSizeBytes == 0) {
                out.statusMessage = "Zero frame size.";
                return out;
            }

            const size_t totalFrames = static_cast<size_t>(chunkSize) / frameSizeBytes;
            out.samples.resize(totalFrames * static_cast<size_t>(header.numChannels), 0.0f);

            std::vector<uint8_t> frameBuf(frameSizeBytes, 0);
            for (size_t f = 0; f < totalFrames; ++f) {
                stream.read(reinterpret_cast<char*>(frameBuf.data()),
                            static_cast<std::streamsize>(frameSizeBytes));
                if (stream.gcount() != static_cast<std::streamsize>(frameSizeBytes)) {
                    out.samples.resize(f * static_cast<size_t>(header.numChannels));
                    break;
                }
                for (uint16_t ch = 0; ch < header.numChannels; ++ch) {
                    const size_t offset = static_cast<size_t>(ch) * bytesPerSample;
                    out.samples[f * static_cast<size_t>(header.numChannels) + ch] =
                        decodeSample(&frameBuf[offset], header.audioFormat, header.bitsPerSample);
                }
            }

            out.sampleRate = header.sampleRate;
            out.numChannels = header.numChannels;
            out.hasLoop = header.hasSampleLoop;
            out.loopStart = header.loopStartSample;
            out.loopEnd = header.loopEndSample;
            out.loaded = true;
            out.statusMessage = "WAV sample data loaded.";
            return out;
        }

        stream.seekg(static_cast<std::streamoff>(chunkSize), std::ios::cur);
        if ((chunkSize & 1U) != 0U) {
            stream.seekg(1, std::ios::cur);
        }
    }

    out.statusMessage = "No data chunk found in WAV file.";
    return out;
}

void SampleEngine::renderVoiceStereo(const LoadedSample& sample,
                                     PlaybackVoice& voice,
                                     size_t numFrames,
                                     std::vector<float>& outputStereo) {
    outputStereo.assign(numFrames * 2U, 0.0f);
    if (!voice.active || !sample.loaded || sample.samples.empty() || sample.numChannels == 0) {
        voice.active = false;
        return;
    }

    const size_t totalFrames = sample.samples.size() / static_cast<size_t>(sample.numChannels);
    if (totalFrames == 0) {
        voice.active = false;
        return;
    }

    const double ratio = (voice.pitchRatio > 0.0) ? voice.pitchRatio : 1.0;

    for (size_t i = 0; i < numFrames; ++i) {
        if (!voice.active) {
            break;
        }

        if (sample.hasLoop && sample.loopEnd > sample.loopStart &&
            static_cast<size_t>(sample.loopEnd) <= totalFrames) {
            if (voice.position >= static_cast<double>(sample.loopEnd)) {
                const double span = static_cast<double>(sample.loopEnd - sample.loopStart);
                while (voice.position >= static_cast<double>(sample.loopEnd) && span > 0.0) {
                    voice.position -= span;
                }
            }
        } else if (voice.position >= static_cast<double>(totalFrames)) {
            voice.active = false;
            break;
        }

        const size_t idx0 = std::min<size_t>(static_cast<size_t>(voice.position), totalFrames - 1U);
        const size_t idx1 = std::min<size_t>(idx0 + 1U, totalFrames - 1U);
        const float frac = static_cast<float>(voice.position - static_cast<double>(idx0));

        float chL = 0.0f;
        float chR = 0.0f;

        if (sample.numChannels == 1) {
            const float s0 = sample.samples[idx0];
            const float s1 = sample.samples[idx1];
            const float mono = s0 + frac * (s1 - s0);
            chL = mono;
            chR = mono;
        } else {
            const size_t nCh = static_cast<size_t>(sample.numChannels);
            const float l0 = sample.samples[idx0 * nCh];
            const float l1 = sample.samples[idx1 * nCh];
            const float r0 = sample.samples[idx0 * nCh + 1U];
            const float r1 = sample.samples[idx1 * nCh + 1U];
            chL = l0 + frac * (l1 - l0);
            chR = r0 + frac * (r1 - r0);
        }

        outputStereo[i * 2U] += chL * voice.gain;
        outputStereo[i * 2U + 1U] += chR * voice.gain;

        voice.position += ratio;
    }
}

} // namespace sazar
