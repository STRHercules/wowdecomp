// Streams of script music/sounds: the decode buffer stays small, and a stream stopped before it ever
// played can be released. Build: see run-stream-buffer-test.cmd. "old" runs the 0xFFFFFFFF request.
#include <windows.h>
#include <psapi.h>
#include <cstdio>
#include <cstring>
#include <vector>
#include "fmod.hpp"

static size_t PrivateMB() {
    PROCESS_MEMORY_COUNTERS_EX c = {};
    GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&c), sizeof(c));
    return c.PrivateUsage >> 20;
}

#define CHECK(x) if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; }

int main(int argc, char** argv) {
    bool old = argc > 1 && !strcmp(argv[1], "old");
    const char* path = argc > 2 ? argv[2] : "stream-buffer-test.wav";
    if (argc <= 2) {
        std::vector<short> pcm(44100 * 2); // two seconds, mono
        unsigned data = unsigned(pcm.size() * 2);
        struct { char riff[4]; unsigned size; char wave[8]; unsigned fmt; short tag, channels; unsigned rate, bps; short align, bits; char id[4]; unsigned bytes; } h =
            { {'R','I','F','F'}, 36 + data, {'W','A','V','E','f','m','t',' '}, 16, 1, 1, 44100, 88200, 2, 16, {'d','a','t','a'}, data };
        FILE* f = fopen(path, "wb");
        CHECK(f);
        fwrite(&h, sizeof(h), 1, f);
        fwrite(pcm.data(), 2, pcm.size(), f);
        fclose(f);
    }

    FMOD::System* system = nullptr;
    CHECK(FMOD::System_Create(&system) == FMOD_OK);
    CHECK(system->setOutput(FMOD_OUTPUTTYPE_NOSOUND) == FMOD_OK);
    CHECK(system->init(32, FMOD_INIT_NORMAL, nullptr) == FMOD_OK);

    FMOD_CREATESOUNDEXINFO info = {};
    info.cbsize = sizeof(info);
    info.decodebuffersize = old ? 0xFFFFFFFF : 0;

    size_t before = PrivateMB();
    DWORD start = GetTickCount();
    FMOD::Sound* sound = nullptr;
    CHECK(system->createStream(path, FMOD_LOOP_NORMAL | FMOD_2D | FMOD_SOFTWARE | FMOD_NONBLOCKING, &info, &sound) == FMOD_OK);

    FMOD_OPENSTATE state = FMOD_OPENSTATE_LOADING;
    FMOD_RESULT result = FMOD_OK;
    while ((result = sound->getOpenState(&state, nullptr, nullptr)) == FMOD_OK && state == FMOD_OPENSTATE_LOADING && GetTickCount() - start < 60000) Sleep(1);
    size_t grown = PrivateMB() - before;
    printf("%s: stream took %zu MB and %lu ms, state %d, result %d\n", old ? "old request" : "default", grown, GetTickCount() - start, state, result);
    CHECK(old || state == FMOD_OPENSTATE_READY);

    // Never played: FMOD never calls it finished, so SEFileSound::IsReadyForRelease must not wait for that.
    bool ready = true;
    Sleep(200);
    system->update();
    sound->readyForRelease(&ready);
    printf("readyForRelease of a never played stream: %d\n", ready);
    CHECK(!ready);
    CHECK(state == FMOD_OPENSTATE_READY || state == FMOD_OPENSTATE_ERROR); // what IsReadyForRelease accepts instead
    start = GetTickCount();
    CHECK(sound->release() == FMOD_OK);
    CHECK(GetTickCount() - start < 250);
    size_t left = PrivateMB() - before;
    printf("after release: %zu MB kept\n", left);
    CHECK(left < 8);
    CHECK(old || grown < 8);

    system->release();
    if (argc <= 2) remove(path);
    puts("PASS");
    return 0;
}
