// Esteria: Opus voice codec, replaces CODECIPMR6000 (see ComSatSoundCODEC.h).
#include "Engine/Source/ComSat/ComSatSoundCODEC.h"
#include "Engine/Source/ComSat/ComSatAllocator.h"
#include "Engine/Source/ComSat/ComSatSoundLevelCalculator.h"
#include <opus.h>
#include <cstring>
#include <new>

std::atomic<int32_t> ComSat::Sound::CODECOpus::s_targetBitrate(ComSat::Sound::CODECOpus::s_bitrate);

ComSat::Sound::CODECOpus::LocalPlayer::LocalPlayer(ComSat::Allocator& allocator, int32_t channelCount) {
    this->m_allocator = &allocator;
    this->m_channelCount = channelCount;
    this->m_hangover = 0;
    this->m_threshold = 0.5f;
    this->m_bitrate = s_targetBitrate;
    int error = OPUS_OK;
    this->m_encoder = opus_encoder_create(s_sampleRate, 1, OPUS_APPLICATION_VOIP, &error);
    if (this->m_encoder) {
        opus_encoder_ctl(this->m_encoder, OPUS_SET_BITRATE(this->m_bitrate));
        opus_encoder_ctl(this->m_encoder, OPUS_SET_VBR(1));
        opus_encoder_ctl(this->m_encoder, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
        opus_encoder_ctl(this->m_encoder, OPUS_SET_INBAND_FEC(1));
        opus_encoder_ctl(this->m_encoder, OPUS_SET_PACKET_LOSS_PERC(10));
    }
    this->m_decoders = static_cast<::OpusDecoder**>(allocator.Alloc(sizeof(::OpusDecoder*) * channelCount));
    if (this->m_decoders) {
        for (int32_t i = 0; i < channelCount; i++) {
            this->m_decoders[i] = opus_decoder_create(s_sampleRate, 1, &error);
        }
    }
}

ComSat::Sound::CODECOpus::LocalPlayer::~LocalPlayer() {
    if (this->m_decoders) {
        for (int32_t i = 0; i < this->m_channelCount; i++) {
            if (this->m_decoders[i]) {
                opus_decoder_destroy(this->m_decoders[i]);
            }
        }
        this->m_allocator->Free(this->m_decoders);
        this->m_decoders = nullptr;
    }
    if (this->m_encoder) {
        opus_encoder_destroy(this->m_encoder);
        this->m_encoder = nullptr;
    }
}

bool ComSat::Sound::CODECOpus::LocalPlayer::CompressRawData(const uint8_t* pcm, uint32_t size, uint8_t* data, uint32_t* bits, bool* voice) {
    if (!this->m_encoder || size != s_bytesPerFrame || *bits < static_cast<uint32_t>(s_maxEncodedFrameLength)) {
        return false;
    }
    // Voice activation, same hangover rule as IPMR6000 (2 s after the level last crossed the threshold).
    if (this->m_hangover > 0) {
        this->m_hangover--;
    }
    float level;
    float decibels;
    ComSat::Sound::LevelCalculator16Bit::CalculateLevelForFrame(pcm, size, level, decibels);
    if (this->m_threshold <= decibels) {
        this->m_hangover = s_hangoverFrames;
    }
    if (this->m_hangover <= 0) {
        *voice = false;
        return true;
    }
    int32_t bitrate = s_targetBitrate;
    if (bitrate != this->m_bitrate) {
        opus_encoder_ctl(this->m_encoder, OPUS_SET_BITRATE(bitrate));
        this->m_bitrate = bitrate;
    }
    opus_int32 bytes = opus_encode(this->m_encoder, reinterpret_cast<const opus_int16*>(pcm), s_samplesPerFrame, data, s_maxEncodedFrameLength / 8);
    if (bytes <= 0) {
        return false;
    }
    *bits = static_cast<uint32_t>(bytes) * 8;
    *voice = true;
    return true;
}

bool ComSat::Sound::CODECOpus::LocalPlayer::DecompressEncodedData(int32_t channel, const uint8_t* data, uint32_t bits, uint8_t* pcm, uint32_t* size) {
    if (bits > static_cast<uint32_t>(s_maxEncodedFrameLength) || *size < s_bytesPerFrame) {
        return false;
    }
    if (channel < 0 || channel >= this->m_channelCount || !this->m_decoders || !this->m_decoders[channel]) {
        return false;
    }
    // No data means a lost frame: let Opus conceal it.
    int samples = opus_decode(this->m_decoders[channel], bits ? data : nullptr, static_cast<opus_int32>(bits / 8), reinterpret_cast<opus_int16*>(pcm), s_samplesPerFrame, 0);
    if (samples != s_samplesPerFrame) {
        memset(pcm, 0, s_bytesPerFrame);
    }
    *size = s_bytesPerFrame;
    return samples == s_samplesPerFrame;
}

ComSat::Sound::CODECOpus::CODECOpus(const ComSat::Initialization& init, ComSat::Allocator& allocator) : CODEC(allocator), m_players(allocator) {
    this->m_maxChannels = init.m_maxChannels;
    this->m_initialized = false;
}

ComSat::Sound::CODECOpus::~CODECOpus() {
    this->Shutdown();
}

bool ComSat::Sound::CODECOpus::Init() {
    if (this->m_initialized) {
        this->Shutdown();
    }
    this->m_initialized = true;
    return true;
}

bool ComSat::Sound::CODECOpus::Reset() {
    return this->Init();
}

void ComSat::Sound::CODECOpus::Shutdown() {
    LocalPlayer* localPlayer = nullptr;
    ComSat::MapKey<uint8_t> key(0xFF);
    uint32_t iterator = 0;
    while (this->m_players.Next(iterator, key, localPlayer)) {
        LocalPlayer* removed;
        this->m_players.Remove(key, removed);
        ComSat::Delete(*this->m_allocator, localPlayer);
    }
    this->m_initialized = false;
}

bool ComSat::Sound::CODECOpus::InitLocalPlayer(uint8_t player, float threshold) {
    if (!this->m_initialized) {
        return false;
    }
    uint32_t index;
    if (this->m_players.Find(ComSat::MapKey<uint8_t>(player), index)) {
        return false;
    }
    LocalPlayer* localPlayer = new (this->m_allocator->Alloc(sizeof(LocalPlayer))) LocalPlayer(*this->m_allocator, this->m_maxChannels);
    localPlayer->m_threshold = ComSat::Sound::LevelCalculator16Bit::GetMaxDecibelLevel() * threshold;
    this->m_players.Insert(ComSat::MapKey<uint8_t>(player), localPlayer);
    return true;
}

bool ComSat::Sound::CODECOpus::RemoveLocalPlayer(uint8_t player) {
    if (!this->m_initialized) {
        return false;
    }
    LocalPlayer* localPlayer = nullptr;
    if (this->m_players.Remove(ComSat::MapKey<uint8_t>(player), localPlayer)) {
        ComSat::Delete(*this->m_allocator, localPlayer);
    }
    return true;
}

void ComSat::Sound::CODECOpus::ResetPlayerChannelEncoder(uint8_t player) {
    LocalPlayer* localPlayer;
    if (this->m_initialized && this->m_players.Get(ComSat::MapKey<uint8_t>(player), localPlayer) && localPlayer->m_encoder) {
        opus_encoder_ctl(localPlayer->m_encoder, OPUS_RESET_STATE);
    }
}

void ComSat::Sound::CODECOpus::ResetPlayerChannelDecoder(uint8_t player, int32_t channel) {
    LocalPlayer* localPlayer;
    if (this->m_initialized && this->m_players.Get(ComSat::MapKey<uint8_t>(player), localPlayer) && localPlayer->m_decoders && channel >= 0 && channel < localPlayer->m_channelCount && localPlayer->m_decoders[channel]) {
        opus_decoder_ctl(localPlayer->m_decoders[channel], OPUS_RESET_STATE);
    }
}

bool ComSat::Sound::CODECOpus::CompressRawData(uint8_t player, const uint8_t* pcm, uint32_t size, uint8_t* data, uint32_t* bits, bool* voice) {
    LocalPlayer* localPlayer;
    return this->m_initialized && this->m_players.Get(ComSat::MapKey<uint8_t>(player), localPlayer) && localPlayer->CompressRawData(pcm, size, data, bits, voice);
}

bool ComSat::Sound::CODECOpus::DecompressEncodedData(uint8_t player, int32_t channel, const uint8_t* data, uint32_t bits, uint8_t* pcm, uint32_t* size) {
    LocalPlayer* localPlayer;
    return this->m_initialized && this->m_players.Get(ComSat::MapKey<uint8_t>(player), localPlayer) && localPlayer->DecompressEncodedData(channel, data, bits, pcm, size);
}

void ComSat::Sound::CODECOpus::SetThreshold(uint8_t player, float threshold) {
    LocalPlayer* localPlayer;
    if (this->m_players.Get(ComSat::MapKey<uint8_t>(player), localPlayer)) {
        localPlayer->m_threshold = ComSat::Sound::LevelCalculator16Bit::GetMaxDecibelLevel() * threshold;
    }
}

void ComSat::Sound::CODECOpus::GenerateSilence(uint8_t* pcm, uint32_t size) {
    memset(pcm, 0, size);
}

void ComSat::Sound::CODECOpus::ApplyVoiceEffects(uint8_t player, uint8_t* pcm, uint32_t* size) {
}
