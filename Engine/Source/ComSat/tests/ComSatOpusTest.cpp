// Round-trips a voice-like tone through CODECOpus and checks size, level and shape survive.
#include "Engine/Source/ComSat/ComSatNetwork.h"
#include "Engine/Source/ComSat/ComSatSoundCODEC.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

using ComSat::Sound::CODECOpus;

// Not assert(): Release builds drop asserts, and these checks make the calls under test.
#define CHECK(x) do { if (!(x)) { printf("FAILED line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

// Defined here so the linker does not pull ComSatInterface.obj (and the whole voice manager) from the library.
ComSat::Allocator::~Allocator() {
}

class MallocAllocator : public ComSat::Allocator {
    public:
    void* Alloc(uint32_t size) override { return calloc(1, size); }
    void Free(void* ptr) override { free(ptr); }
};

int main() {
    MallocAllocator allocator;
    ComSat::Initialization init = {};
    init.m_maxChannels = 4;
    CODECOpus codec(init, allocator);
    CHECK(codec.Init());
    CHECK(codec.InitLocalPlayer(0, 0.0f));

    const int frames = 50;
    const int n = CODECOpus::s_samplesPerFrame;
    std::vector<int16_t> input(frames * n), output(frames * n);
    for (size_t i = 0; i < input.size(); i++) {
        double t = static_cast<double>(i) / CODECOpus::s_sampleRate;
        input[i] = static_cast<int16_t>(8000.0 * sin(2 * M_PI * 220.0 * t) + 4000.0 * sin(2 * M_PI * 660.0 * t));
    }

    uint32_t totalBytes = 0;
    for (int f = 0; f < frames; f++) {
        uint8_t encoded[128];
        uint32_t bits = 1024;
        bool voice = false;
        CHECK(codec.CompressRawData(0, reinterpret_cast<uint8_t*>(&input[f * n]), CODECOpus::s_bytesPerFrame, encoded, &bits, &voice));
        CHECK(voice);
        CHECK(bits >= static_cast<uint32_t>(CODECOpus::s_minEncodedFrameLength) && bits <= static_cast<uint32_t>(CODECOpus::s_maxEncodedFrameLength) && bits % 8 == 0);
        totalBytes += bits / 8;
        uint32_t size = 2048;
        CHECK(codec.DecompressEncodedData(0, 1, encoded, bits, reinterpret_cast<uint8_t*>(&output[f * n]), &size));
        CHECK(size == CODECOpus::s_bytesPerFrame);
    }

    // Lost frame: decoder conceals instead of failing.
    std::vector<int16_t> concealed(n);
    uint32_t size = 2048;
    CHECK(codec.DecompressEncodedData(0, 1, nullptr, 0, reinterpret_cast<uint8_t*>(concealed.data()), &size));

    // Skip the first 10 frames (encoder warm-up) and find the codec delay by best correlation.
    const int start = 10 * n;
    const int length = 30 * n;
    double bestCorrelation = 0.0;
    int bestLag = 0;
    for (int lag = 0; lag < n; lag++) {
        double xy = 0, xx = 0, yy = 0;
        for (int i = start; i < start + length; i++) {
            double x = input[i], y = output[i + lag];
            xy += x * y;
            xx += x * x;
            yy += y * y;
        }
        double c = xy / sqrt(xx * yy + 1.0);
        if (c > bestCorrelation) {
            bestCorrelation = c;
            bestLag = lag;
        }
    }
    double inEnergy = 0, outEnergy = 0;
    for (int i = start; i < start + length; i++) {
        inEnergy += static_cast<double>(input[i]) * input[i];
        outEnergy += static_cast<double>(output[i + bestLag]) * output[i + bestLag];
    }
    double kbps = totalBytes * 8.0 / (frames * 0.02) / 1000.0;
    double gain = sqrt(outEnergy / inEnergy);
    printf("Opus round trip: %.1f kbps, delay %d samples, correlation %.3f, gain %.3f\n", kbps, bestLag, bestCorrelation, gain);
    CHECK(bestCorrelation > 0.95);
    CHECK(gain > 0.8 && gain < 1.25);
    CHECK(kbps < 50.0);

    // Quality setting: a lower target bitrate takes effect on the next frames.
    CODECOpus::s_targetBitrate = 16000;
    uint32_t lowBytes = 0;
    for (int f = 0; f < frames; f++) {
        uint8_t encoded[128];
        uint32_t bits = 1024;
        bool voice = false;
        CHECK(codec.CompressRawData(0, reinterpret_cast<uint8_t*>(&input[f * n]), CODECOpus::s_bytesPerFrame, encoded, &bits, &voice));
        lowBytes += bits / 8;
    }
    double lowKbps = lowBytes * 8.0 / (frames * 0.02) / 1000.0;
    printf("Low quality: %.1f kbps\n", lowKbps);
    CHECK(lowKbps < kbps * 0.7);
    CODECOpus::s_targetBitrate = CODECOpus::s_bitrate;

    CHECK(codec.RemoveLocalPlayer(0));

    // Packet signature: the voice relay (EsteriaWoW mod-esteria-voice/relay) checks the same vector.
    uint8_t key[16];
    for (int i = 0; i < 16; i++) {
        key[i] = static_cast<uint8_t>(i);
    }
    uint8_t signedPacket[] = { 0, 0, 0, 0, 0, 5, 0, 'h', 'e', 'l', 'l', 'o' };
    CHECK(ComSat::Network::ComputeSignature(key, signedPacket, sizeof(signedPacket)) == 0xDF27FDDBu);
    puts("ComSatOpusTest passed");
    return 0;
}
