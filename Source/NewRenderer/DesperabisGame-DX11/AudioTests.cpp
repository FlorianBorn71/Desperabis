#include "pch.h"
#include "AudioPlayer.h"
#include <Asset/AssetManager.h>
#include <IO/FileManagerBuiltIn.h>
#include <GameContext.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <thread>
#include <xaudio2fx.h>

// This fixture registers only SAMP; no graphics resources or device are needed.
void RegisterFiles_BuiltInShaders() {}
void RegisterFiles_BuiltInTextures() {}
void RegisterFiles_BuiltInStrings() {}
void RegisterFiles_BuiltInANIMS() {}
void RegisterFiles_BuiltInGRAFIK() {}
void RegisterFiles_BuiltInLEVEL() {}
void RegisterFiles_BuiltInVEKT() {}
void RegisterFiles_BuiltInMapIcons() {}

namespace
{
    void Check(bool condition, const char* message)
    {
        if (!condition) { throw std::runtime_error(message); }
    }

    template<typename Exception, typename Action>
    void Reject(Action action)
    {
        try { action(); }
        catch (const Exception&) { return; }
        throw std::runtime_error("Expected audio input rejection.");
    }

    class TestRenderer final : public Renderer
    {
    public:
        TestRenderer() { g_Instance = this; }
        ~TestRenderer() { g_Instance = nullptr; }
        void RenderSceneElements(const VisibilityResult&, const RenderingSettings&, ProfilingStats&) override {}
        void CreateTexture(Texture&, TextureLoadingContext&) override { throw std::runtime_error("Unexpected GPU asset."); }
        void CloneTextureRuntime(Texture&, Texture&) override { throw std::runtime_error("Unexpected GPU asset."); }
        std::shared_ptr<IGraphicsRuntimeObject> CreateModelBuffers(ModelConversionContext&) override
        {
            throw std::runtime_error("Unexpected GPU asset.");
        }
        void ConfigureVisibility(IVisibilityContext&) override {}
    };

    std::vector<byte> ReadFile(const std::filesystem::path& filename)
    {
        std::ifstream input(filename, std::ios::binary);
        Check(static_cast<bool>(input), "Cannot read reference sample file.");
        return {std::istreambuf_iterator<char>(input), {}};
    }

    FUTURE(int) AwaitValue()
    {
        CO_RETURN 42;
    }

    FUTURE(void) AwaitFailure()
    {
        throw std::runtime_error("Expected await test failure.");
        CO_RETURN;
    }

    FUTURE(void) TestAwaitMacros()
    {
        Check((CO_AWAIT AwaitValue()) == 42, "CO_AWAIT lost its return value.");
        CO_RETURN;
    }

    void TestSampleFades()
    {
        auto& settings = AssetSettings::Instance();
        struct RestoreDuration
        {
            float fadeIn;
            float fadeOut;
            ~RestoreDuration()
            {
                auto& settings = AssetSettings::Instance();
                settings.soundFadeInMilliseconds = fadeIn;
                settings.soundFadeOutMilliseconds = fadeOut;
            }
        } restore{settings.soundFadeInMilliseconds, settings.soundFadeOutMilliseconds};
        const std::vector<byte> raw{0, 0, 255, 255, 42, 255};
        SoundSample sample;
        const auto load = [&]
        {
            AssetStream stream(raw);
            sample.Read(stream);
        };
        settings.soundFadeInMilliseconds = 0.3f; // Four samples at 11025 Hz.
        settings.soundFadeOutMilliseconds = 0.f;
        load();
        Check(sample.GetPcm() == raw &&
            sample.GetPlaybackPcm() == std::vector<byte>({128, 85, 213, 255, 42, 255}),
            "Fade-in must scale around unsigned PCM silence and leave the remaining bytes unchanged.");
        settings.soundFadeInMilliseconds = 0.f;
        load();
        Check(sample.GetPlaybackPcm() == raw, "Zero fade duration must preserve bit-exact playback.");
        settings.soundFadeOutMilliseconds = 0.3f;
        load();
        Check(sample.GetPcm() == raw &&
            sample.GetPlaybackPcm() == std::vector<byte>({0, 0, 255, 213, 99, 128}),
            "Fade-out must preserve the prefix and end exactly at unsigned PCM silence.");
        settings.soundFadeInMilliseconds = 0.3f;
        load();
        Check(sample.GetPlaybackPcm() == std::vector<byte>({128, 85, 213, 213, 99, 128}),
            "Overlapping fades must use the lower gain, applied once to raw PCM.");
        settings.soundFadeOutMilliseconds = 0.f;
        settings.soundFadeInMilliseconds = 1000.f;
        load();
        Check(sample.GetPlaybackPcm().size() == raw.size() && sample.GetPlaybackPcm().front() == 128 &&
            sample.GetPlaybackPcm().back() == raw.back(), "Long fades must be clamped to the sample length.");
        settings.soundFadeOutMilliseconds = 1000.f;
        load();
        Check(sample.GetPlaybackPcm() == std::vector<byte>({128, 102, 179, 179, 111, 128}),
            "Long overlapping fades must be clamped and retain both silent endpoints.");
        settings.soundFadeInMilliseconds = 0.f;
        const std::vector<byte> oneByte{255};
        AssetStream oneByteStream(oneByte);
        sample.Read(oneByteStream);
        Check(sample.GetPlaybackPcm() == std::vector<byte>({128}), "A single-byte fade-out must be safe.");
        settings.soundFadeInMilliseconds = 0.001f;
        settings.soundFadeOutMilliseconds = 0.001f;
        load();
        Check(sample.GetPlaybackPcm() == std::vector<byte>({128, 0, 255, 255, 42, 128}),
            "Single-frame fades must change only the two endpoints.");
        const auto prepared = sample.GetPlaybackPcm();
        for (const float invalid : {-1.f, std::numeric_limits<float>::infinity(),
            std::numeric_limits<float>::quiet_NaN()})
        {
            settings.soundFadeInMilliseconds = invalid;
            Reject<std::invalid_argument>(load);
            settings.soundFadeInMilliseconds = 0.f;
            settings.soundFadeOutMilliseconds = invalid;
            Reject<std::invalid_argument>(load);
            settings.soundFadeOutMilliseconds = 0.f;
            Check(sample.GetPcm() == raw && sample.GetPlaybackPcm() == prepared,
                "Invalid fade settings must not mutate a previously loaded sample.");
        }
        sample.Reset();
        Check(sample.GetPcm().empty() && sample.GetPlaybackPcm().empty(),
            "Reset must release both raw and prepared PCM.");
    }
}

class AudioPlayerVolumeTest
{
public:
    static void Run()
    {
        class ToneSample final : public SoundSample
        {
        public:
            ToneSample()
            {
                std::vector<byte> pcm(SampleRate);
                for (std::size_t i = 0; i < pcm.size(); ++i)
                {
                    pcm[i] = (i / 25) % 2 == 0 ? 192 : 64;
                }
                AssetStream stream(pcm);
                Read(stream);
                m_loaded = true;
            }
        };

        AudioPlayer audio({std::make_shared<ToneSample>()});
        auto* output = audio.m_masteringVoice.get();
        XAUDIO2_VOICE_DETAILS details{};
        output->GetVoiceDetails(&details);
        Microsoft::WRL::ComPtr<IUnknown> meter;
        Check(SUCCEEDED(XAudio2CreateVolumeMeter(meter.GetAddressOf())), "Cannot create output volume meter.");
        XAUDIO2_EFFECT_DESCRIPTOR effect{meter.Get(), TRUE, details.InputChannels};
        XAUDIO2_EFFECT_CHAIN chain{1, &effect};
        Check(SUCCEEDED(output->SetEffectChain(&chain)), "Cannot attach output volume meter.");
        // Keep the test tone quiet; compare relative gains with a fixed mastering level.
        Check(SUCCEEDED(output->SetVolume(0.01f)), "Cannot lower volume test output.");
        std::vector<float> rms(details.InputChannels);
        XAUDIO2FX_VOLUMEMETER_LEVELS levels{nullptr, rms.data(), details.InputChannels};
        float fullVolumeRms = 0.f;
        for (const std::uint8_t volume : {255, 128, 64, 0})
        {
            audio.PlaySample(0, 1, volume);
            const auto start = std::chrono::steady_clock::now();
            for (const int milliseconds : {200, 450, 700})
            {
                std::this_thread::sleep_until(start + std::chrono::milliseconds(milliseconds));
                Check(audio.IsChannelPlaying(0), "Volume test sample ended too early.");
                Check(SUCCEEDED(output->GetEffectParameters(0, &levels, sizeof(levels))),
                    "Cannot read mixed output volume.");
                const float measured = *std::max_element(rms.begin(), rms.end());
                if (volume == 255 && milliseconds == 200)
                {
                    fullVolumeRms = measured;
                    Check(fullVolumeRms > 0.001f, "Volume meter did not receive the full-volume test signal.");
                }
                const float expected = fullVolumeRms * static_cast<float>(volume) / 255.f;
                Check(std::abs(measured - expected) < fullVolumeRms * 0.03f,
                    "Mixed output must retain the requested volume throughout sample playback.");
            }
            const auto deadline = start + std::chrono::seconds(3);
            while (audio.IsChannelPlaying(0) && std::chrono::steady_clock::now() < deadline)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            Check(!audio.IsChannelPlaying(0), "Volume test sample did not finish.");
        }
        const auto measure = [&]
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
            Check(SUCCEEDED(output->GetEffectParameters(0, &levels, sizeof(levels))), "Cannot read settings volume output.");
            return *std::max_element(rms.begin(), rms.end());
        };
        audio.SetSettingsVolumes(0.25f, 0.f);
        audio.PlaySample(0, 1, 255);
        Check(std::abs(measure() - fullVolumeRms * 0.25f) < fullVolumeRms * 0.03f,
            "Effects slider must attenuate actual output independently of muted music.");
        audio.SetSettingsVolumes(0.5f, 0.f);
        Check(std::abs(measure() - fullVolumeRms * 0.5f) < fullVolumeRms * 0.03f,
            "Effects slider must change a currently playing sample without restarting it.");
        audio.StopAllSamples();
        audio.CreateMusicPlayback(audio.GetSamplePcm(1), true);
        audio.StartAmbientPlayback();
        audio.SetSettingsVolumes(0.f, 0.4f);
        Check(std::abs(measure() - fullVolumeRms * 0.4f) < fullVolumeRms * 0.03f,
            "Music slider must change actual loop output independently of muted effects.");
        audio.SetSettingsVolumes(1.f, 0.2f);
        Check(std::abs(measure() - fullVolumeRms * 0.2f) < fullVolumeRms * 0.03f,
            "Changing effects volume must not override an existing music gain.");
        audio.SetAmbientGain(0.5f);
        Check(std::abs(measure() - fullVolumeRms * 0.1f) < fullVolumeRms * 0.03f,
            "Screen fades must multiply, not replace, user music volume.");
        auto introThenSilence = audio.GetSamplePcm(1);
        const auto loopStart = introThenSilence.size();
        introThenSilence.resize(loopStart * 2, 128);
        audio.SetAmbientGain(1.f);
        audio.SetSettingsVolumes(0.f, 1.f);
        audio.CreateMusicPlayback(introThenSilence, false, loopStart, loopStart);
        audio.StartAmbientPlayback();
        Check(measure() < fullVolumeRms * 0.03f,
            "A nonzero initial music position must skip the audible opening immediately.");
        audio.CreateMusicPlayback(introThenSilence, true, 0, loopStart);
        audio.StartAmbientPlayback();
        Check(measure() > fullVolumeRms * 0.9f, "The initial music opening must remain audible.");
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        Check(measure() < fullVolumeRms * 0.03f, "The music must reach its silent repeating section.");
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
        Check(measure() < fullVolumeRms * 0.03f,
            "Looping must repeat only the selected section, not replay the audible opening.");
        Reject<std::invalid_argument>([&] { audio.SetSettingsVolumes(-1.f, 1.f); });
        Reject<std::invalid_argument>([&] { audio.SetSettingsVolumes(1.f, std::numeric_limits<float>::quiet_NaN()); });
    }
};

class AudioPlayerAmbientTest
{
public:
    static void Run()
    {
        struct RestoreDuration
        {
            float fadeIn = AssetSettings::Instance().soundFadeInMilliseconds;
            float fadeOut = AssetSettings::Instance().soundFadeOutMilliseconds;
            ~RestoreDuration()
            {
                auto& settings = AssetSettings::Instance();
                settings.soundFadeInMilliseconds = fadeIn;
                settings.soundFadeOutMilliseconds = fadeOut;
            }
        } restore;
        AssetSettings::Instance().soundFadeInMilliseconds = 0.f;
        AssetSettings::Instance().soundFadeOutMilliseconds = 0.f;
        class Sample final : public SoundSample
        {
        public:
            explicit Sample(const std::vector<byte>& pcm)
            {
                AssetStream stream(pcm);
                Read(stream);
                m_loaded = true;
            }
        };
        AudioPlayer audio({
            std::make_shared<Sample>(std::vector<byte>{0, 64, 128, 255}),
            std::make_shared<Sample>(std::vector<byte>{255, 128, 64, 0}),
            std::make_shared<Sample>(std::vector<byte>(4, 128)),
            std::make_shared<Sample>(std::vector<byte>(SoundSample::SampleRate, 128))
        });
        Check(SUCCEEDED(audio.m_masteringVoice->SetVolume(0.f)), "Cannot mute ambient test output.");
        Check(audio.GetSampleLength(1) == 4, "Ambient lengths must count PCM frames.");
        Reject<std::out_of_range>([&] { audio.GetSampleLength(0); });
        Reject<std::out_of_range>([&] { audio.GetSampleLength(5); });
        Reject<std::logic_error>([&] { audio.StartAmbientPlayback(); });
        Reject<std::logic_error>([&] { audio.EndAmbientLoopCreation(1); });
        Reject<std::logic_error>([&] { audio.CopyAmbient(1, 0); });
        Reject<std::logic_error>([&] { audio.MixAmbient(1, 0, 100); });
        Reject<std::invalid_argument>([&] { audio.BeginAmbientLoopCreation(0); });
        Reject<std::invalid_argument>([&]
        {
            audio.BeginAmbientLoopCreation(static_cast<std::size_t>(XAUDIO2_MAX_BUFFER_BYTES) + 1);
        });

        audio.BeginAmbientLoopCreation(2048);
        Check(std::all_of(audio.m_ambientPcm.begin(), audio.m_ambientPcm.end(),
            [](byte value) { return value == 128; }), "Ambient gaps must start as unsigned PCM silence.");
        Reject<std::logic_error>([&] { audio.StartAmbientPlayback(); });
        audio.CopyAmbient(1, 8);
        Check(std::equal(audio.m_ambientPcm.begin() + 8, audio.m_ambientPcm.begin() + 12,
            std::vector<byte>{0, 64, 128, 255}.begin()), "Ambient base copy must be byte-exact.");
        audio.MixAmbient(2, 8, 100);
        const std::vector<byte> expected{154, 102, 88, 99};
        Check(std::equal(expected.begin(), expected.end(), audio.m_ambientPcm.begin() + 8),
            "Ambient must use unsigned weighted blending with denominator 256.");
        audio.MixAmbient(2, 8, 200);
        const std::vector<byte> source{255, 128, 64, 0};
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            Check(audio.m_ambientPcm[8 + i] == (expected[i] * 200 + source[i] * 55) >> 8,
                "Overlapping ambient placements must mix into the previous output.");
        }
        audio.MixAmbient(3, 0, 100);
        Check(audio.m_ambientPcm[0] == 127, "Ambient blending must preserve the native silence bias.");
        const auto snapshot = audio.m_ambientPcm;
        Reject<std::out_of_range>([&] { audio.CopyAmbient(1, 2047); });
        Reject<std::out_of_range>([&]
        {
            audio.MixAmbient(1, (std::numeric_limits<std::size_t>::max)(), 100);
        });
        Reject<std::out_of_range>([&] { audio.CopyAmbient(0, 0); });
        Reject<std::out_of_range>([&] { audio.EndAmbientLoopCreation(0); });
        Reject<std::out_of_range>([&] { audio.EndAmbientLoopCreation(2049); });
        Check(audio.m_ambientPcm == snapshot, "Rejected ambient writes must not mutate PCM.");
        audio.EndAmbientLoopCreation(1024);
        Check(audio.m_ambientLoopLength == 1024 && audio.m_ambientPcm.size() == 2048,
            "Ambient logical length must be independent of allocation capacity.");
        Reject<std::logic_error>([&] { audio.MixAmbient(1, 0, 100); });
        Reject<std::logic_error>([&] { audio.EndAmbientLoopCreation(1024); });
        audio.StartAmbientPlayback();
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        XAUDIO2_VOICE_STATE state{};
        audio.m_ambientVoice->GetState(&state);
        Check(state.BuffersQueued == 1 && state.SamplesPlayed > 1024,
            "Ambient must keep looping beyond its first logical-length buffer.");
        auto* ambientVoice = audio.m_ambientVoice.get();
        audio.SetAmbientPaused(true);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ambientVoice->GetState(&state);
        const auto pausedSamples = state.SamplesPlayed;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        ambientVoice->GetState(&state);
        Check(state.SamplesPlayed == pausedSamples && state.BuffersQueued == 1 &&
            audio.m_ambientVoice.get() == ambientVoice,
            "Pausing must retain the loop buffer and voice without advancing its playback position.");
        audio.SetAmbientPaused(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ambientVoice->GetState(&state);
        Check(state.SamplesPlayed > pausedSamples && audio.m_ambientVoice.get() == ambientVoice,
            "Resuming must continue the same ambient voice instead of restarting it.");
        const auto played = state.SamplesPlayed;
        audio.PlaySample(0, 4, 64);
        audio.SetAmbientIndoor(true);
        // Filters become observable after XAudio2's next processing pass.
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        float indoorVolume = 0.f, effectVolume = 0.f;
        XAUDIO2_FILTER_PARAMETERS indoorFilter{};
        ambientVoice->GetVolume(&indoorVolume);
        ambientVoice->GetFilterParameters(&indoorFilter);
        audio.m_channels[0]->GetVolume(&effectVolume);
        std::cout << "Indoor ambient gain " << indoorVolume << ", filter " << indoorFilter.Type
            << "/" << indoorFilter.Frequency << ", effect gain " << effectVolume << ".\n";
        Check(std::fabs(indoorVolume - 0.1f) < 0.0001f && indoorFilter.Type == LowPassFilter &&
            std::fabs(indoorFilter.Frequency -
                XAudio2CutoffFrequencyToRadians(400.f, SoundSample::SampleRate)) < 0.0001f &&
            std::fabs(effectVolume - 64.f / 255.f) < 0.0001f,
            "Indoor ambience must use 10-percent gain and a 400-Hz low-pass without changing effect voices.");
        audio.SetAmbientIndoor(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ambientVoice->GetVolume(&indoorVolume);
        ambientVoice->GetFilterParameters(&indoorFilter);
        ambientVoice->GetState(&state);
        Check(audio.m_ambientVoice.get() == ambientVoice && state.SamplesPlayed >= played &&
            state.BuffersQueued == 1 && indoorVolume == 1.f &&
            indoorFilter.Frequency == XAUDIO2_MAX_FILTER_FREQUENCY,
            "Going outside must bypass the low-pass and restore gain without replacing or restarting ambience.");
        audio.SetAmbientGain(0.5f);
        audio.SetAmbientIndoor(true);
        ambientVoice->GetVolume(&indoorVolume);
        Check(std::fabs(indoorVolume - 0.05f) < 0.0001f,
            "The screen fade must multiply indoor attenuation, not replace it.");
        audio.SetAmbientIndoor(false);
        ambientVoice->GetVolume(&indoorVolume);
        Check(indoorVolume == 0.5f && audio.m_ambientVoice.get() == ambientVoice,
            "Crossing the indoor boundary must preserve fade gain without restarting the voice.");
        audio.SetAmbientGain(0);
        ambientVoice->GetVolume(&indoorVolume);
        audio.m_channels[0]->GetVolume(&effectVolume);
        Check(indoorVolume == 0 && std::fabs(effectVolume - 64.f / 255.f) < 0.0001f,
            "The black midpoint must silence only ambient/music, leaving effects untouched.");
        Reject<std::invalid_argument>([&] { audio.SetAmbientGain(-0.1f); });
        Reject<std::invalid_argument>([&] { audio.SetAmbientGain(1.1f); });
        Reject<std::invalid_argument>([&] { audio.SetAmbientGain(std::numeric_limits<float>::quiet_NaN()); });
        audio.SetAmbientGain(1);
        audio.StopSample(0);
        Reject<std::out_of_range>([&] { audio.StartUnderwaterPlayback(0, 255); });
        Reject<std::out_of_range>([&] { audio.StartUnderwaterPlayback(5, 255); });
        audio.StartUnderwaterPlayback(1, 64);
        float underwaterVolume = 0.f;
        audio.m_underwaterVoice->GetVolume(&underwaterVolume);
        Check(std::fabs(underwaterVolume - 64.f / 255.f) < 0.0001f,
            "Underwater playback must apply the requested voice volume.");
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        audio.m_underwaterVoice->GetState(&state);
        Check(state.BuffersQueued == 1 && state.SamplesPlayed > 4,
            "Underwater must loop beyond its original sample length without per-frame restarts.");
        audio.StopAmbientPlayback();
        Check(audio.m_underwaterVoice != nullptr, "Ambient stop must preserve the independent underwater voice.");
        audio.StartAmbientPlayback();
        audio.StopUnderwaterPlayback();
        audio.StopUnderwaterPlayback();
        Check(!audio.m_underwaterVoice && audio.m_ambientVoice,
            "Underwater stop must immediately release its loop without touching the level ambient voice.");
        audio.StopAllSamples();
        Check(audio.m_ambientVoice != nullptr, "Effect cleanup must not consume the dedicated ambient voice.");
        audio.PlaySample(0, 4, 0);
        audio.StopAmbientPlayback();
        audio.StopAmbientPlayback();
        Check(audio.IsChannelPlaying(0), "Ambient stop must not stop live effects.");
        audio.StartAmbientPlayback();
        audio.BeginAmbientLoopCreation(4096);
        Check(!audio.m_ambientVoice && !audio.m_ambientIndoors &&
            audio.IsChannelPlaying(0) && audio.m_ambientLoopLength == 0,
            "Rebuilding must synchronously release old ambient playback without touching effects.");
        audio.CopyAmbient(1, 0);
        audio.EndAmbientLoopCreation(2048);
        audio.StartAmbientPlayback();
        Reject<std::invalid_argument>([&] { audio.CreateMusicPlayback({}, false); });
        std::vector<byte> music(1024, 128);
        Reject<std::invalid_argument>([&] { audio.CreateMusicPlayback(music, false, music.size()); });
        Reject<std::invalid_argument>([&] { audio.CreateMusicPlayback(music, true, 0, music.size()); });
        Reject<std::invalid_argument>([&] { audio.CreateMusicPlayback(music, true, 512, 256); });
        audio.SetAmbientIndoor(true);
        audio.CreateMusicPlayback(music, false, 512);
        music.clear();
        Check(audio.m_ambientPcm.size() == 1024 && !audio.m_loopAmbient && !audio.m_buildingAmbient &&
            !audio.m_ambientIndoors,
            "Music must own its PCM independently of the input and preserve non-looping playback.");
        audio.StartAmbientPlayback();
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
        audio.m_ambientVoice->GetState(&state);
        Check(state.BuffersQueued == 0,
            "Non-looping music must finish without restarting.");
        const auto completedSamples = state.SamplesPlayed;
        audio.SetAmbientPaused(true);
        audio.SetAmbientPaused(false);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        audio.m_ambientVoice->GetState(&state);
        Check(state.BuffersQueued == 0 && state.SamplesPlayed == completedSamples,
            "Resuming a completed music track must not replay it.");
        std::vector<byte> finiteMusic(11025, 128);
        Reject<std::invalid_argument>([&] { audio.CreateMusicPlayback(finiteMusic, true, 0, 5512, 0); });
        Reject<std::invalid_argument>([&] { audio.CreateMusicPlayback(finiteMusic, true, 0, 5512, 256); });
        audio.CreateMusicPlayback(finiteMusic, true, 0, 5512, 1);
        audio.StartAmbientPlayback();
        std::this_thread::sleep_for(std::chrono::milliseconds(1200));
        audio.m_ambientVoice->GetState(&state);
        Check(state.BuffersQueued == 1, "Music with one repeat must still be playing its second pass.");
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
        audio.m_ambientVoice->GetState(&state);
        Check(state.BuffersQueued == 0, "Music with one repeat must stop after its repeating section ends once.");
        audio.BeginAmbientLoopCreation(2048);
        audio.CopyAmbient(1, 0);
        audio.EndAmbientLoopCreation(1024);
        Check(audio.m_loopAmbient && audio.m_ambientPlayBegin == 0 && audio.m_ambientLoopBegin == 0 &&
            audio.m_ambientRepeatCount == XAUDIO2_LOOP_INFINITE,
            "Regular ambience must restore full-buffer looping after offset music.");
        audio.StartAmbientPlayback();
    }

    static void RunRecipes(AudioPlayer& audio)
    {
        Check(SUCCEEDED(audio.m_masteringVoice->SetVolume(0.f)), "Cannot mute ambient recipe test output.");
        Desperabis::GameContext core;
        core.audioHandler = &audio;
        for (std::uint8_t environment = 0; environment < 5; ++environment)
        {
            core.CreateAmbientLoop(environment);
            Check(audio.m_ambientPcm.size() == 1800000 && audio.m_ambientLoopLength > 1400000 &&
                !audio.m_buildingAmbient, "Original recipe must produce a finalized ambient buffer.");
            core.audioHandler->StartAmbientPlayback();
            XAUDIO2_VOICE_STATE state{};
            audio.m_ambientVoice->GetState(&state);
            Check(state.BuffersQueued == 1, "Original recipe must reach the dedicated looping voice.");
        }
        audio.StopAmbientPlayback();
        Check(SUCCEEDED(audio.m_masteringVoice->SetVolume(1.f)), "Cannot restore audio output volume.");
    }
};

int main(int argc, char** argv)
{
    try
    {
        Check(argc == 2, "Expected original SAMP directory.");
        TestRenderer renderer;
        FileManagerBuiltIn files;
        files.Initialize();
        for (const int track : {1, 6, 10, 11, 14, 20})
        {
            const auto name = L"MUSIC" + std::to_wstring(track) + L".WAV";
            Check(FORCE_GET(files.ReadDataFuture(files.FilenameToNative(L"SAMP\\" + name))) ==
                ReadFile(std::filesystem::path(argv[1]) / name),
                "Each embedded cutscene/menu/castle soundtrack must retain every original RIFF byte.");
        }
        FORCE_WAIT(TestAwaitMacros());
        Check(FORCE_GET(AwaitValue()) == 42, "FORCE_GET lost its return value.");
        Reject<std::runtime_error>([] { FORCE_WAIT(AwaitFailure()); });
        TestSampleFades();
        AudioPlayerAmbientTest::Run();

        auto& assets = AssetManager::Instance();
        std::vector<std::shared_ptr<const SoundSample>> samples;
        for (int id = 1; id <= 129; ++id)
        {
            const auto filename = L"SAMP\\SOUND" + std::to_wstring(id) + L".SMP";
            auto sample = FORCE_GET(assets.LoadAsset<SoundSample>(filename));
            Check(sample->IsLoaded() && sample->GetPcm() == ReadFile(
                std::filesystem::path(argv[1]) / ("SOUND" + std::to_string(id) + ".SMP")),
                "A raw sample must retain every original byte, with no inferred header.");
            Check(sample == FORCE_GET(assets.LoadAsset<SoundSample>(filename)),
                "Repeated sample requests must reuse the asset-manager resource.");
            const auto& raw = sample->GetPcm();
            const auto& playback = sample->GetPlaybackPcm();
            const auto fadeInSamples = static_cast<std::size_t>(std::min<double>(static_cast<double>(raw.size()),
                std::ceil(AssetSettings::Instance().soundFadeInMilliseconds * SoundSample::SampleRate / 1000.0)));
            const auto fadeOutSamples = static_cast<std::size_t>(std::min<double>(static_cast<double>(raw.size()),
                std::ceil(AssetSettings::Instance().soundFadeOutMilliseconds * SoundSample::SampleRate / 1000.0)));
            Check(playback.size() == raw.size() && playback.front() == 128 && playback.back() == 128,
                "Prepared samples must retain their length and start/end at silence.");
            if (fadeInSamples + fadeOutSamples <= raw.size())
            {
                Check(std::equal(raw.begin() + fadeInSamples, raw.end() - fadeOutSamples,
                    playback.begin() + fadeInSamples), "Samples must remain byte-exact outside both fades.");
            }
            if (id == 5 || id == 38)
            {
                for (std::size_t i = 0; i < 6; ++i)
                {
                    Check(std::abs(static_cast<int>(playback[i]) - 128) <= 12,
                        "Water-drop leading transients must be reduced to at most 12 PCM units.");
                }
            }
            samples.push_back(std::move(sample));
        }
        Check(SoundSample::SampleRate == 11025 && SoundSample::Channels == 1 && SoundSample::BitsPerSample == 8,
            "Samples must use fixed 11025 Hz unsigned 8-bit mono PCM.");
        const auto soundTable = FORCE_GET(files.ReadDataFuture(files.FilenameToNative(L"SAMP\\S_TAB.PRB")));
        Check(soundTable == ReadFile(std::filesystem::path(argv[1]) / "S_TAB.PRB"),
            "The built-in sound effect table differs from the original.");
        SoundSample empty;
        const std::vector<byte> noBytes;
        AssetStream emptyStream(noBytes);
        Reject<std::runtime_error>([&] { empty.Read(emptyStream); });
        Reject<std::runtime_error>([&] { FORCE_GET(assets.LoadAsset<SoundSample>(L"SAMP\\MISSING.SMP")); });
        Reject<std::invalid_argument>([] { AudioPlayer invalid({}); });
        Reject<std::invalid_argument>([] { AudioPlayer invalid({nullptr}); });
        AudioPlayerVolumeTest::Run();

        {
            AudioPlayer audio(samples);
            Check(audio.GetSampleCount() == 129, "The backend must expose the complete one-based sample bank.");
            Reject<std::out_of_range>([&] { audio.IsChannelPlaying(4); });
            Reject<std::out_of_range>([&] { audio.PlaySample(0, 0, 0); });
            Reject<std::out_of_range>([&] { audio.PlaySample(0, 130, 0); });
            Reject<std::out_of_range>([&] { audio.PlaySample(4, 1, 0); });
            for (std::size_t channel = 0; channel < Desperabis::SoundChannelCount; ++channel)
            {
                Check(!audio.IsChannelPlaying(channel), "A new channel must be idle.");
                audio.PlaySample(channel, static_cast<std::uint8_t>(channel + 1), 0);
                Check(audio.IsChannelPlaying(channel), "Submitted samples must occupy their assigned channels.");
                Reject<std::logic_error>([&] { audio.PlaySample(channel, 1, 0); });
            }
            Reject<std::out_of_range>([&] { audio.StopSample(4); });
            audio.StopSample(1);
            Check(!audio.IsChannelPlaying(1) && audio.IsChannelPlaying(0) &&
                audio.IsChannelPlaying(2) && audio.IsChannelPlaying(3),
                "Individual sample cancellation must leave other channels playing.");
            audio.PlaySample(1, 2, 0);
            audio.StopAllSamples();
            audio.StopAllSamples();
            for (std::size_t channel = 0; channel < Desperabis::SoundChannelCount; ++channel)
            {
                Check(!audio.IsChannelPlaying(channel), "StopAllSamples must stop and flush all channels.");
            }
            audio.PlaySample(0, 1, 0);
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
            while (audio.IsChannelPlaying(0) && std::chrono::steady_clock::now() < deadline)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            Check(!audio.IsChannelPlaying(0), "Natural completion must release the channel.");
            audio.PlaySample(0, 129, 0);
            audio.StopAllSamples();

            Desperabis::GameContext core;
            core.LoadSoundEffects(soundTable.data(), soundTable.size());
            core.audioHandler = &audio;
            core.soundEffects[0] = {2, {1, 2, 0, 0}};
            core.randomSeed = 123;
            const auto expectedSeed = core.randomSeed * 134775813u + 1u;
            Check(core.PlaySoundEffect(static_cast<Desperabis::SoundEffect>(1), 1, 17, 1) ==
                Desperabis::SoundPlaybackStatus::Started && core.randomSeed == expectedSeed &&
                audio.IsChannelPlaying(3) && core.soundChannelSources[3] == 17,
                "Core selection must consume exactly one RNG draw and pass the chosen sample to the backend.");
            core.StopAllSoundEffects();
            Check(!audio.IsChannelPlaying(3) && core.soundChannelSources[3] == 0,
                "Core stop must flush playback and clear channel-source ownership.");
            AudioPlayerAmbientTest::RunRecipes(audio);

            // A queued sample must outlive removal from the asset-manager cache.
            audio.PlaySample(0, 1, 0);
            samples.clear();
            assets.Deinitialize();
            Check(audio.IsChannelPlaying(0), "The backend must retain its sample resources until voice destruction.");
        }
        files.Deinitialize();
        std::cout << "Audio tests passed: 129 byte-exact built-in samples, asset caching, four XAudio2 channels, "
            "load-time fade-in/out and water-drop transient reduction, sustained mixed-output volume, "
            "ambient PCM blending/looping/rebuild and original recipes, "
            "natural completion, stop/reuse, ownership, core RNG and await/error propagation.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
