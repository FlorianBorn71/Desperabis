#pragma once

#include <Sound.h>
#include <Asset/SoundSample.h>
#include <wrl/client.h>
#define XAUDIO2_HELPER_FUNCTIONS
#include <xaudio2.h>
#undef XAUDIO2_HELPER_FUNCTIONS

class AudioPlayer final : public Desperabis::AudioHandler
{
public:
    explicit AudioPlayer(std::vector<std::shared_ptr<const SoundSample>> samples);
    ~AudioPlayer() override;
    AudioPlayer(const AudioPlayer&) = delete;
    AudioPlayer& operator=(const AudioPlayer&) = delete;

    std::uint16_t GetSampleCount() const override;
    bool IsChannelPlaying(std::size_t channel) const override;
    void PlaySample(std::size_t channel, std::uint8_t sample, std::uint8_t volume) override;
    void StopAllSamples() override;
    void StopSample(std::size_t channel) override;
    std::size_t GetSampleLength(std::uint8_t sample) const override;
    void BeginAmbientLoopCreation(std::size_t capacityFrames) override;
    void CopyAmbient(std::uint8_t sample, std::size_t offsetFrames) override;
    void MixAmbient(std::uint8_t sample, std::size_t offsetFrames, std::uint8_t existingWeight) override;
    void EndAmbientLoopCreation(std::size_t loopLengthFrames) override;
    void StartAmbientPlayback() override;
    void StopAmbientPlayback() override;
    void SetAmbientPaused(bool paused) override;
    void SetAmbientIndoor(bool indoors) override;
    void SetAmbientGain(float gain) override;
    void CreateMusicPlayback(const std::vector<std::uint8_t>& pcm, bool looping,
        std::size_t startFrame = 0, std::size_t loopStartFrame = 0,
        std::uint32_t repeatCount = XAUDIO2_LOOP_INFINITE) override;
    void StartUnderwaterPlayback(std::uint8_t sample, std::uint8_t volume) override;
    void StopUnderwaterPlayback() override;
    void SetSettingsVolumes(float soundGain, float musicGain);

private:
    friend class AudioPlayerVolumeTest;
    friend class AudioPlayerAmbientTest;

    struct ComApartment
    {
        ComApartment();
        ~ComApartment();
        ComApartment(const ComApartment&) = delete;
        ComApartment& operator=(const ComApartment&) = delete;
    };

    struct DestroyVoice
    {
        void operator()(IXAudio2Voice* voice) const { voice->DestroyVoice(); }
    };

    std::unique_ptr<IXAudio2SourceVoice, DestroyVoice> CreateChannel(bool enableFilter = false, bool ambient = false);
    IXAudio2SourceVoice* GetChannel(std::size_t channel) const;
    const std::vector<byte>& GetSamplePcm(std::uint8_t sample) const;
    void ValidateAmbientWrite(std::size_t offset, std::size_t length) const;

    ComApartment m_com;
    std::vector<std::shared_ptr<const SoundSample>> m_samples;
    Microsoft::WRL::ComPtr<IXAudio2> m_engine;
    std::unique_ptr<IXAudio2MasteringVoice, DestroyVoice> m_masteringVoice;
    std::unique_ptr<IXAudio2SubmixVoice, DestroyVoice> m_effectsMix, m_ambientMix;
    std::vector<byte> m_ambientPcm;
    std::size_t m_ambientLoopLength = 0;
    std::size_t m_ambientPlayBegin = 0, m_ambientLoopBegin = 0;
    bool m_buildingAmbient = false;
    bool m_loopAmbient = true;
    std::uint32_t m_ambientRepeatCount = XAUDIO2_LOOP_INFINITE;
    bool m_ambientIndoors = false;
    float m_ambientGain = 1.f;
    std::unique_ptr<IXAudio2SourceVoice, DestroyVoice> m_ambientVoice;
    std::unique_ptr<IXAudio2SourceVoice, DestroyVoice> m_underwaterVoice;
    std::array<std::unique_ptr<IXAudio2SourceVoice, DestroyVoice>, Desperabis::SoundChannelCount> m_channels;
};
