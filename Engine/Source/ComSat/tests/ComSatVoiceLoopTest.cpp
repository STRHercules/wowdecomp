// Two voice stacks talk over localhost at the highest quality, through a relay that can delay and drop packets.
// Speech must arrive without gaps and the "talking" sign must not flicker.
#include "Engine/Source/ComSat/ComSatInterface.h"
#include "Engine/Source/ComSat/ComSatSoundCODEC.h"
#include "Engine/Source/ComSat/ComSatSoundGain.h"
#include "Engine/Source/ComSat/ComSatSoundIOSoundEngine.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <winsock2.h>
#include <windows.h>

// Stands in for the sound card: the first stack hears loud noise, the second counts what it would play.
class FakeIO : public ComSat::Sound::IO {
    public:
    int32_t m_micBytes = 0;
    int m_soundFrames = 0;
    int m_silentFrames = 0; // between two loud ones: a gap you hear
    int m_pendingSilence = 0;

    bool Init() override { return true; }
    void Work(uint32_t) override {}
    void Shutdown() override {}
    bool InitLocalPlayer(uint8_t, int32_t, int32_t, int32_t, int32_t, int32_t) override { return true; }
    bool DestroyLocalPlayer(uint8_t) override { return true; }
    bool LocalPlayerChangeOutputDevice(uint8_t, int32_t) override { return true; }
    bool LocalPlayerChangeCaptureDevice(uint8_t, int32_t) override { return true; }
    int32_t LocalPlayerGetCurrentOutputDeviceIndex(uint8_t) override { return 0; }
    int32_t LocalPlayerGetCurrentCaptureDeviceIndex(uint8_t) override { return 0; }
    void SetPlayerPlaybackVolume(uint8_t, int32_t, float) override {}
    bool PlayDataForPlayer(uint8_t, int32_t, uint8_t* data, uint32_t size, double) override {
        for (uint32_t i = 0; i < size; i++) {
            if (data[i]) {
                this->m_soundFrames++;
                this->m_silentFrames += this->m_pendingSilence;
                this->m_pendingSilence = 0;
                return true;
            }
        }
        this->m_pendingSilence += this->m_soundFrames > 0;
        return true;
    }
    int32_t GetRemainingPlaybackBytes(uint8_t, int32_t) override { return 4 * ComSat::Sound::CODECOpus::s_bytesPerFrame; }
    int32_t GetInputBlockSize(uint8_t) override { return ComSat::Sound::CODECOpus::s_bytesPerFrame; }
    int32_t GetPlaybackBlockSize(uint8_t) override { return ComSat::Sound::CODECOpus::s_bytesPerFrame; }
    int32_t ReadDataForPlayer(uint8_t, uint8_t* data, int32_t size) override {
        for (int32_t i = 0; i < size / 2; i++) {
            reinterpret_cast<int16_t*>(data)[i] = static_cast<int16_t>(rand() % 400 - 200);
        }
        this->m_micBytes -= size;
        return size;
    }
    int32_t GetAvailableDataBytes(uint8_t) override { return this->m_micBytes; }
    int32_t EnumerateOutputDevices(ComSat::DeviceInfo*, int32_t) override { return 0; }
    int32_t EnumerateCaptureDevices(ComSat::DeviceInfo*, int32_t) override { return 0; }
    void DebugSetSoundOutputDelay(uint8_t, int32_t) override {}
};

static FakeIO* s_io[2];
static int s_created;

// Defined here so the linker does not pull ComSatSoundIOSoundEngine.obj (and the client's sound engine).
ComSat::Sound::IO::~IO() {
}

ComSat::Sound::IOCallback::~IOCallback() {
}

ComSat::Sound::IO* ComSat::Sound::IO::Create(const ComSat::Initialization&, ComSat::Sound::IOCallback&, ComSat::Allocator&) {
    return s_io[s_created++];
}

unsigned int OsGetProcessorFeatures() {
    return 0xFFFFFFFF;
}

class MallocAllocator : public ComSat::Allocator {
    public:
    void* Alloc(uint32_t size) override { return calloc(1, size); }
    void Free(void* ptr) override { free(ptr); }
};

class Counter : public ComSat::Interface::Callback {
    public:
    int m_starts = 0;
    void NotifyLocalTalkerStart(uint8_t) override {}
    void NotifyLocalTalkerStop(uint8_t) override {}
    void NotifyTalkerStart(uint8_t, uint64_t, uint64_t) override { this->m_starts++; }
    void NotifyTalkerStop(uint8_t, uint64_t, uint64_t) override {}
    void NotifyLocalTalkerVoiceLevel(uint8_t, float, bool) override {}
    void NotifyDeviceError(uint8_t) override {}
};

struct Delayed {
    uint32_t m_due;
    std::vector<char> m_data;
};

struct Scenario {
    const char* m_name;
    int m_jitterMs;    // each packet is held 0..this long
    int m_lossPercent;
    int m_pauseMs;     // key released this long half way through
    int m_maxGaps;     // silent 20 ms frames allowed inside 8 s of speech
    int m_minFrames;
};

static bool Run(const Scenario& scenario, int index) {
    // The stacks are left alive (ComSat keeps one global instance to destroy), so each run gets its own ports.
    const uint16_t port = static_cast<uint16_t>(47811 + 10 * index);
    char relayAddress[32];
    snprintf(relayAddress, sizeof(relayAddress), "127.0.0.1:%d", port + 2);
    srand(1);
    s_created = 0;
    FakeIO* io = new FakeIO[2];
    s_io[0] = &io[0];
    s_io[1] = &io[1];
    static MallocAllocator allocator;
    Counter* counters = new Counter[2];
    const uint8_t key[16] = { 1, 2, 3 };
    SOCKET relay = socket(AF_INET, SOCK_DGRAM, 0);
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(port + 2);
    bind(relay, reinterpret_cast<sockaddr*>(&address), sizeof(address));
    u_long nonBlocking = 1;
    ioctlsocket(relay, FIONBIO, &nonBlocking);
    address.sin_port = htons(port + 1);
    std::vector<Delayed> queue;

    ComSat::Interface* stacks[2];
    for (int i = 0; i < 2; i++) {
        ComSat::Initialization init = {};
        init.m_maxLocalPlayers = 1;
        init.m_maxChannels = 4;
        init.m_port = static_cast<uint16_t>(port + i);
        init.m_time = 1000;
        ComSat::Interface* stack = stacks[i] = ComSat::Interface::Create(init, allocator);
        stack->CallbackSet(counters[i]);
        stack->LocalTalkerCreate(0, 100 + i, 0.6f, 0, 0);
        stack->LocalTalkerThreshold(0, -10.0f); // push to talk: speech below is quieter than the 0.6 above
        stack->DebugSetSequenceDelay(2); // as ComSatClient_Init does
        stack->SessionCreate(7);
        stack->SessionAddLocal(7, 0, 100 + i);
        stack->SessionSetNetworkId(7, 9);
        stack->SessionSetTalkerNetworkIdLocal(7, 100 + i, static_cast<uint8_t>(1 + i));
        stack->SessionAddRemote(7, 101 - i, static_cast<uint8_t>(2 - i), key, relayAddress);
        stack->LocalTalkerSelectSession(0, 7);
    }

    const uint32_t half = 4000;
    const uint32_t end = 2 * half + scenario.m_pauseMs;
    for (uint32_t t = 0; t < end + 1000; t += 10) { // the client's voice thread runs every 10 ms
        bool talking = t < half || (t >= half + scenario.m_pauseMs && t < end);
        stacks[0]->LocalTalkerEnable(0, talking);
        s_io[0]->m_micBytes += ComSat::Sound::CODECOpus::s_bytesPerFrame / 2;
        stacks[0]->Work(1000 + t);
        Sleep(1);
        char buffer[1500];
        for (int size; (size = recv(relay, buffer, sizeof(buffer), 0)) > 0;) {
            if (size > 7 && rand() % 100 >= scenario.m_lossPercent) {
                uint32_t delay = scenario.m_jitterMs ? rand() % (scenario.m_jitterMs + 1) : 0;
                queue.push_back({ t + delay, std::vector<char>(buffer, buffer + size) });
            }
        }
        for (size_t i = 0; i < queue.size();) {
            if (queue[i].m_due <= t) {
                sendto(relay, queue[i].m_data.data(), static_cast<int>(queue[i].m_data.size()), 0, reinterpret_cast<sockaddr*>(&address), sizeof(address));
                queue.erase(queue.begin() + i);
            } else {
                i++;
            }
        }
        stacks[1]->Work(1000 + t);
        if (!talking || (scenario.m_pauseMs && t >= half && t < half + scenario.m_pauseMs + 300)) { // the pause itself
            s_io[1]->m_pendingSilence = 0;
        }
    }
    closesocket(relay);

    int expectedStarts = scenario.m_pauseMs ? 2 : 1;
    bool ok = s_io[1]->m_silentFrames <= scenario.m_maxGaps && s_io[1]->m_soundFrames >= scenario.m_minFrames && counters[1].m_starts == expectedStarts;
    printf("%-22s played %3d of 400 frames, %3d gaps, talking sign lit %2d times (want %d)  %s\n", scenario.m_name, s_io[1]->m_soundFrames, s_io[1]->m_silentFrames, counters[1].m_starts, expectedStarts, ok ? "ok" : "FAILED");
    return ok;
}

int main() {
    WSADATA winsock;
    WSAStartup(0x0202, &winsock);
    ComSat::Sound::CODECOpus::s_targetBitrate = 48000;
    const Scenario scenarios[] = {
        { "clean network", 0, 0, 0, 0, 390 },
        { "delay 0-60 ms", 60, 0, 0, 4, 380 },
        { "delay 0-90 ms", 90, 0, 0, 12, 370 },
        { "3% packets lost", 20, 3, 0, 4, 380 },
        { "3 s pause", 20, 0, 3000, 2, 380 },
        { "10 s pause", 20, 0, 10000, 2, 380 },
    };
    bool ok = true;
    float last = -1.0f;
    for (float x = -5.0f; x <= 5.0f; x += 0.01f) { // louder in is louder out, never past full scale
        float y = ComSat::Sound::SoftLimit(x);
        ok &= y >= last && fabsf(y) <= 1.0f;
        last = y;
    }
    ok &= ComSat::Sound::SoftLimit(0.5f) == 0.5f && ComSat::Sound::PlaybackGain(0.5f) == 1.0f && ComSat::Sound::PlaybackGain(1.0f) == 4.0f && ComSat::Sound::PlaybackGain(0.0f) == 0.0f;
    printf("volume curve %s\n", ok ? "ok" : "FAILED");
    int index = 0;
    for (const Scenario& scenario : scenarios) {
        ok &= Run(scenario, index++);
    }
    puts(ok ? "ComSatVoiceLoopTest passed" : "ComSatVoiceLoopTest FAILED");
    return ok ? 0 : 1;
}
