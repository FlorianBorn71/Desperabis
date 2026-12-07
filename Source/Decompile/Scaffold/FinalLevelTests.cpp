#include "BehaviorDispatch.h"
#include "GameMath.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace Desperabis;

namespace
{
    void Check(bool value, const char* message)
    {
        if (!value) { throw std::runtime_error(message); }
    }

    template<typename Exception, typename Action>
    void Reject(Action action)
    {
        try { action(); }
        catch (const Exception&) { return; }
        throw std::runtime_error("Expected rejection of malformed ending input.");
    }

    struct Input final : InputHandler
    {
        bool anyKeyPressed = false;
        bool cancelPressed = false;
        bool IsKeyPressed(InputKey key) override { return key == InputKey::UiCancelKey && cancelPressed; }
        bool WasAnyKeyPressed() override { return anyKeyPressed; }
    };

    struct Audio final : AudioHandler
    {
        int creations = 0, starts = 0, stops = 0;
        bool looping = true;
        std::size_t startFrame = 0, loopStartFrame = 0;
        float gain = 1.f;
        std::vector<std::uint8_t> music;
        std::vector<std::pair<std::uint8_t, std::uint8_t>> samples;
        int sampleStops = 0;
        std::uint16_t GetSampleCount() const override { return 129; }
        bool IsChannelPlaying(std::size_t) const override { return false; }
        void PlaySample(std::size_t, std::uint8_t sample, std::uint8_t volume) override
        { samples.emplace_back(sample, volume); }
        void StopAllSamples() override { ++sampleStops; }
        void CreateMusicPlayback(const std::vector<std::uint8_t>& pcm, bool loop,
            std::size_t start, std::size_t loopStart, std::uint32_t) override
        {
            music = pcm;
            looping = loop;
            startFrame = start;
            loopStartFrame = loopStart;
            ++creations;
        }
        void StartAmbientPlayback() override { ++starts; }
        void StopAmbientPlayback() override { ++stops; }
        void SetAmbientPaused(bool) override {}
        void SetAmbientGain(float value) override { gain = value; }
        std::size_t GetSampleLength(std::uint8_t) const override { return 64; }
        void BeginAmbientLoopCreation(std::size_t) override {}
        void CopyAmbient(std::uint8_t, std::size_t) override {}
        void MixAmbient(std::uint8_t, std::size_t, std::uint8_t) override {}
        void EndAmbientLoopCreation(std::size_t) override {}
    };

    struct Host final : GameContext
    {
        std::filesystem::path assets;
        std::optional<std::vector<std::uint8_t>> musicOverride, recordingOverride;
        std::string lastMusic;
        int flashes = 0, destroyed = 0, paths = 0;
        explicit Host(const std::filesystem::path& path) : assets(path) {}
        void OnObjectDestroyed(int) override { ++destroyed; }
        void OnLightFlash(const LightFlash&) override { ++flashes; }
        std::vector<std::uint8_t> Read(std::string_view name)
        {
            std::ifstream file(assets / name, std::ios::binary);
            if (!file) { throw std::runtime_error("Missing final-level fixture: " + std::string(name)); }
            return {std::istreambuf_iterator<char>(file), {}};
        }
    protected:
        std::vector<std::uint8_t> LoadFile(std::string_view name) override
        {
            if (name.substr(0, 10) == "SAMP\\MUSIC") { lastMusic = name; }
            if (std::filesystem::path(name).extension() == ".KOO") { ++paths; }
            if (name == "SAMP\\MUSIC1.WAV" && musicOverride) { return *musicOverride; }
            if (name == "LEVEL\\DEMO6.KOO" && recordingOverride) { return *recordingOverride; }
            return Read(name);
        }
        void LoadLevel(const LevelLoadRequest& request) override
        {
            LevelLoadData data;
            LoadLevelGeometry(request.levelNumber, data);
            LoadLevelObjects(request.levelNumber, data);
            InitializeLevelPlayerSpawn(data, {0,0,100});
            CompleteLevelLoad(request.id, std::move(data));
        }
    };

    void CheckSupported(const std::array<DispatchResult, 163>& results)
    {
        for (const auto& result : results)
        {
            if (result.status == DispatchStatus::UnimplementedHandler)
            {
                const auto* behavior = FindBehavior(result.behavior);
                throw std::runtime_error(std::string("Unsupported authored behavior: ") +
                    (behavior ? behavior->name : "unknown"));
            }

        }
    }

    void CompleteBossFall(Host& core)
    {
        Check(core.IsBossFallPlaying() && core.IsCutscenePlaying(),
            "Pit contact must enter a blocking, isolated staged-boss presentation.");
        const auto player = core.worldObjects[1];
        const auto boss = core.worldObjects[23];
        Check(core.GetBossFallView().size() == 18 && boss.health > 0 &&
            core.worldObjects[59].generalPurpose2 == 0,
            "The native background, five strips and eleven boss parts must precede route activation.");
        Input input;
        core.SetPaused(true);
        core.Tick({10,10}, input);
        Check(core.GetBossFallView()[7].posZ == -100, "Pausing must freeze the staged fall.");
        core.SetPaused(false);
        core.Tick({0,0}, input);
        Check(core.GetBossFallView()[7].posZ == -100, "Zero ticks must not advance the staged fall.");
        core.Tick({139,139}, input);
        Check(core.IsBossFallPlaying() && core.worldObjects[23].health == boss.health &&
            std::memcmp(&core.worldObjects[1], &player, sizeof(player)) == 0,
            "The fall must freeze ordinary simulation and never move or pitch the actual player.");
        core.Tick({1,1}, input);
        Check(!core.IsBossFallPlaying() && !core.IsCutscenePlaying() && core.GetBossFallView().empty(),
            "The native post-draw depth limit must finish the fall on tick 140.");
    }

    void TestBossAndFloor(const std::filesystem::path& assets)
    {
        Host core(assets);
        core.StartLevel(26);
        Check(core.GetRuntimeState() == GameRuntimeState::Ready, "Original final level must load.");
        auto& boss = core.worldObjects[23];
        const auto dormant = boss;
        core.tickCount = 1;
        DispatchObjectCase(boss, core);
        Check(boss.health == 1020 && boss.posY == dormant.posY,
            "Boss must remain dormant until native activation group 20.");
        CheckSupported(UpdateObjects(core));
        core.HandleActivationTriggerContact(core.worldObjects[60]);
        Check(boss.health == 1000, "The original entrance trigger must activate the boss.");
        boss.posX = 2550;
        boss.posZ = 2550;
        boss.posY = -50;
        boss.winY = 0;
        boss.generalPurpose1 = 0;
        boss.velocityY = 0;
        boss.velocityX = 150;
        core.soundListenerX = 2550;
        core.soundListenerZ = 2550;
        auto& plank = core.worldObjects[40];
        Check(plank.groupIndexOrLock == 20, "The central original slab must have strength 20.");
        for (int tick = 0; tick < 10; ++tick) { DispatchObjectCase(boss, core); }
        Check(plank.groupIndexOrLock == 0, "Ten boss weight ticks must exhaust the weak slab.");
        DispatchObjectCase(plank, core);
        Check(plank.behavior == BehaviorType::FallingGroundFragment && plank.health == 30 &&
            plank.collisionMask == 0, "Broken ground must lose support and enter a thirty-tick fall.");
        Check(std::any_of(core.worldObjects.begin() + 34, core.worldObjects.begin() + 46,
            [](const RawGameObject& object) { return object.behaviorParameter == 1; }),
            "The floor collapse must propagate to adjacent slabs.");
        const auto y = plank.posY;
        core.tickCount = 4;
        DispatchObjectCase(plank, core);
        Check(plank.velocityY == 4 && plank.posY == y - 4,
            "Falling ground must preserve per-tick signed-half gravity.");
        core.tickCount = 1;
        boss.velocityX = 179;
        DispatchObjectCase(core.worldObjects[28], core);
        Check(std::any_of(core.worldObjects.begin(), core.worldObjects.end(),
            [](const RawGameObject& object)
            {
                return object.behavior == BehaviorType::FlyingArrow && object.itemValue == 7 &&
                    object.spriteScale == 21 && object.collisionRadiusXZ == 40 &&
                    object.collisionRadiusY == 32 && object.behaviorParameter == 30;
            }), "The boss must emit the native large subtype-nine fireball.");
        for (int tick = 0; tick < 1000 && boss.health > 0 && !core.IsBossFallPlaying(); ++tick)
        {
            CheckSupported(UpdateObjects(core));
        }
        CompleteBossFall(core);
        Check(boss.health == 0 && core.flashes == 0 && core.worldObjects[28].health == 0,
            "The staged fall must remove the boss and its emitters only after playback finishes.");
        Check(core.worldObjects[58].health == 1000 && core.worldObjects[59].generalPurpose2 == 3,
            "Boss defeat must activate the original group-two rescue route.");
        core.worldObjects[1].posX = core.worldObjects[46].posX;
        core.worldObjects[1].posY = core.worldObjects[46].posY;
        core.worldObjects[1].posZ = core.worldObjects[46].posZ;
        DispatchObjectCase(core.worldObjects[46], core);
        Check(core.playerLife <= 0, "Falling into the boss pit must kill the player, not complete the game.");
    }

    void TestAuthoredBossChase(const std::filesystem::path& assets)
    {
        Host core(assets);
        Audio audio;
        core.StartLevel(26);
        const auto sounds = core.Read("SAMP\\S_TAB.PRB");
        core.LoadSoundEffects(sounds.data(), sounds.size());
        core.audioHandler = &audio;
        core.HandleActivationTriggerContact(core.worldObjects[60]);
        core.tickCount = 1;
        core.soundListenerX = 2550;
        core.soundListenerZ = 2550;
        for (int tick = 0; tick < 3000 && core.worldObjects[23].health > 0 && !core.IsBossFallPlaying(); ++tick)
        {
            CheckSupported(UpdateObjects(core));
        }
        const auto& boss = core.worldObjects[23];
        Check(audio.sampleStops == 1 && !audio.samples.empty() &&
            audio.samples.back() == std::make_pair(std::uint8_t{42}, std::uint8_t{255}),
            "The native boss fall must stop existing effects and start sample 42 at full volume.");
        const auto sampleCount = audio.samples.size();
        CompleteBossFall(core);
        Check(audio.samples.size() == sampleCount,
            "Pausing, zero ticks and advancing the staged fall must not restart its roar.");
        if (boss.health != 0)
        {
            throw std::runtime_error("Authored boss did not reach the weak floor: " +
                std::to_string(boss.posX) + "," + std::to_string(boss.posY) + "," + std::to_string(boss.posZ));
        }
        Check(core.flashes == 0 && core.worldObjects[59].generalPurpose2 == 3,
            "Luring the original boss into the trap room must defeat it and open the magician's route.");
    }

    void TestDamAndDebris(const std::filesystem::path& assets)
    {
        Host core(assets);
        core.StartLevel(26);
        core.tickCount = 1;
        auto& dam = core.worldObjects[9];
        auto& water = core.worldObjects[6];
        core.DamageObject(dam, 60);
        Check(dam.generalPurpose2 == 10 && water.health == 1000,
            "Hitting the original dam must start its hinge and activate water group one.");
        for (int tick = 0; tick < 11; ++tick) { DispatchObjectCase(dam, core); }
        Check(dam.blendWeightOrSpriteOpacity == 100 && dam.behavior == BehaviorType::None &&
            core.GetCollisionMapPixelAtWorldXZ(dam.posX, dam.posZ) == 0,
            "The dam must finish opening and release its collision-map gate.");
        std::memset(core.collisionMap->data, 0, sizeof(core.collisionMap->data));
        core.level->surfaceFlags[3][21] = 0;
        RawGameObject debris;
        debris.health = 1000;
        debris.posX = static_cast<std::int16_t>(water.posX + water.velocityX);
        debris.posY = water.posY;
        debris.posZ = water.posZ;
        debris.collisionMask = 0x80;
        debris.collisionRadiusXZ = debris.collisionRadiusY = 5;
        core.ReplaceWorldObject(100, debris);
        const auto x = water.posX;
        const auto revision = core.level->geometryRevision;
        DispatchObjectCase(water, core);
        Check(water.posX == x - 6 && water.generalPurpose2 == 6 &&
            core.GetCollisionMapPixelAtWorldXZ(water.posX, water.posZ) == 1 &&
            core.level->surfaceFlags[3][21] == 225 && core.level->geometryRevision > revision &&
            core.collisionmapUploadDirty, "Water must advance and update collision and rendered surface maps.");
        Check(core.worldObjects[100].behavior == BehaviorType::FloatingDebris &&
            core.worldObjects[100].collisionType == CollisionType::SwimmingParticles,
            "The flood must convert contacted fragments into floating debris.");
        Check(std::any_of(core.worldObjects.begin(), core.worldObjects.end(), [](const RawGameObject& object)
            {
                return object.health == 40 && object.behavior == BehaviorType::DriftingParticle &&
                    object.modelId == 32 && object.modelAnim == 5 && object.animFrame == 5 &&
                    object.modelFrame2 == 4 && object.displayType == DisplayType::VectorNormal;
            }), "The original flood front must emit a renderable native water-ripple morph every tick.");
        core.PatchCollisionMapFootprint(static_cast<std::int16_t>(water.posX + water.velocityX),
            water.posZ, 0, 0, 0, 0, 0, 0, 0x38);
        DispatchObjectCase(water, core);
        Check(water.behavior != BehaviorType::FloodingWater,
            "The advancing flood must stop at the next wall, allowing its slot to become the final ripple.");
        debris.behavior = BehaviorType::FlyingArrow;
        debris.itemValue = 8;
        debris.collisionMask = 1;
        debris.posX = 2550;
        debris.posZ = 2550;
        debris.posY = 100;
        debris.velocityY = 0;
        core.soundListenerX = debris.posX;
        core.soundListenerZ = debris.posZ;
        core.randomSeed = 0;
        Function_FlyingArrow(debris, core);
        Check(debris.itemValue == 9 && debris.velocityY == 0,
            "Nearby authored debris must leave its standby phase before beginning to fall.");
        const auto floor = core.GetFloorHeight(debris.posX, debris.posY, debris.posZ);
        const auto support = floor < -300 ? -1000 : floor;
        debris.posY = static_cast<std::int16_t>(support - 1);
        debris.velocityY = -12;
        Function_FlyingArrow(debris, core);
        Check(debris.posY == support && debris.velocityY == 3 && debris.behavior == BehaviorType::None &&
            debris.collisionType == CollisionType::None && debris.behaviorParameter == 12,
            "Falling debris must bounce at quarter speed and settle when its rebound is below four.");
    }

    void TestRecordedBatching(const std::filesystem::path& assets)
    {
        Host single(assets), batched(assets);
        Input input;
        single.StartLevel(96);
        batched.StartLevel(96);
        const auto initial = batched.worldObjects;
        batched.Tick({0,0}, input);
        Check(std::memcmp(initial.data(), batched.worldObjects.data(), sizeof(initial)) == 0,
            "A zero-tick ending update must not consume a frame or mutate actors.");
        for (int tick = 0; tick < 24; ++tick) { single.Tick({1,1}, input); }
        const auto result = batched.Tick({24,24}, input);
        Check(std::memcmp(single.worldObjects.data(), batched.worldObjects.data(),
            sizeof(single.worldObjects)) == 0 && single.randomSeed == batched.randomSeed &&
            result.playerMovement && result.playerMovement->simulatedTicks == 24,
            "Batched recorded playback must preserve actor, camera, RNG and movement-result equivalence.");
    }

    void TestEndingInputs(const std::filesystem::path& assets)
    {
        Host core(assets);
        Audio audio;
        core.audioHandler = &audio;
        Reject<std::logic_error>([&] { core.CreateAmbientLoop(102); });
        std::vector<std::uint8_t> wave{
            'R','I','F','F',40,0,0,0,'W','A','V','E',
            'f','m','t',' ',16,0,0,0,1,0,1,0,
            0x11,0x2b,0,0,0x11,0x2b,0,0,1,0,8,0,
            'd','a','t','a',4,0,0,0,0,64,128,255
        };
        wave.resize(44 + 215004, 128);
        const auto setSize = [&wave](std::size_t offset, std::size_t size)
        {
            for (int byte = 0; byte < 4; ++byte)
            {
                wave[offset + byte] = static_cast<std::uint8_t>(size >> (8 * byte));
            }
        };
        setSize(4, wave.size() - 8);
        setSize(40, wave.size() - 44);
        core.musicOverride = wave;
        core.CreateAmbientLoop(101);
        Check(audio.music == std::vector<std::uint8_t>(wave.begin() + 44, wave.end()) &&
            !audio.looping && audio.startFrame == 215000,
            "Ending music must retain exact PCM without RIFF headers and start after the native opening.");
        core.CreateAmbientLoop(102);
        Check(audio.creations == 1, "Music reuse must not allocate a second track.");
        core.CreateAmbientLoop(100);
        Check(audio.looping && audio.creations == 2 && audio.startFrame == 0 && audio.loopStartFrame == 215000,
            "Music selector100 must play the opening once, then loop from its native offset.");
        core.musicOverride->pop_back();
        Reject<std::invalid_argument>([&] { core.CreateAmbientLoop(101); });
        core.musicOverride = wave;
        (*core.musicOverride)[22] = 2;
        Reject<std::invalid_argument>([&] { core.CreateAmbientLoop(101); });
        wave.resize(48);
        setSize(4, wave.size() - 8);
        setSize(40, wave.size() - 44);
        core.musicOverride = wave;
        Reject<std::invalid_argument>([&] { core.CreateAmbientLoop(101); });
        Check(audio.creations == 2, "Invalid music must not reach the audio backend.");
        for (const int level : {91, 96})
        {
            Host ending(assets);
            Audio endingAudio;
            ending.audioHandler = &endingAudio;
            ending.StartLevel(static_cast<std::int16_t>(level));
            Check(endingAudio.starts == 1 && !endingAudio.looping && endingAudio.startFrame == 215000,
                "Both gamepart ending cutscenes must start MUSIC1 after its steps/door opening, without looping.");
        }
        Host recording(assets);
        recording.recordingOverride = recording.Read("LEVEL\\DEMO6.KOO");
        (*recording.recordingOverride)[8] = 1;
        Reject<std::invalid_argument>([&] { recording.StartLevel(96); });
        Check(recording.GetRuntimeState() == GameRuntimeState::LoadFailed,
            "Unrecovered recorded action bits must surface as a failed level load.");
        recording.recordingOverride = recording.Read("LEVEL\\DEMO6.KOO");
        recording.recordingOverride->pop_back();
        Reject<std::invalid_argument>([&] { recording.StartLevel(96); });
        Check(recording.GetRuntimeState() == GameRuntimeState::LoadFailed,
            "A partial recorded camera frame must surface as a failed level load.");
    }

    void TestVillageReveal(const std::filesystem::path& assets)
    {
        Host core(assets), batched(assets);
        Input input;
        core.StartLevel(95);
        batched.StartLevel(95);
        const auto initialCamera = core.GetPlayerCamera();
        const auto marker = core.worldObjects[16];
        const auto leftTemplate = core.worldObjects[3];
        Check(initialCamera.position == std::array<std::int16_t, 3>{1450, -151, 3750} &&
            marker.behavior == BehaviorType::EndingSequenceTrigger && marker.groupIndexOrLock == 230,
            "The original epilogue must begin at its village spawn with a 230-tick camera trigger.");
        for (int tick = 0; tick < 229; ++tick) { core.Tick({1,1}, input); }
        Check(core.skyEnabled && core.GetPlayerCamera().position ==
            std::array<std::int16_t, 3>{1515, -152, 3767} &&
            core.GetPlayerCamera().direction == std::array<std::int16_t, 3>{-98,0,-21} &&
            core.worldObjects[2].displayType == DisplayType::Hidden,
            "The first native marker must frame the village storm until the reveal trigger fires.");
        core.SetPaused(true);
        core.Tick({20,20}, input);
        core.SetPaused(false);
        core.Tick({0,0}, input);
        Check(core.worldObjects[16].groupIndexOrLock == 1,
            "Pause and zero ticks must not advance the reveal trigger.");
        core.Tick({1,1}, input);
        batched.Tick({230,230}, input);
        const std::array<std::int16_t, 3> revealPosition{950, -142, 3150};
        const auto reveal = core.GetPlayerCamera();
        Check(reveal.position == revealPosition && reveal.direction == std::array<std::int16_t, 3>{0,0,100} &&
            !core.skyEnabled && core.soundListenerX == 950 && core.soundListenerZ == 3150,
            "The trigger must immediately relocate the view/listener to the native marker and face the clouds.");
        Check(batched.GetPlayerCamera().position == reveal.position &&
            batched.GetPlayerCamera().direction == reveal.direction && !batched.skyEnabled,
            "Batched epilogue playback must select the same reveal camera at the same tick.");
        Check(core.worldObjects[25].modelId == 35 && core.worldObjects[26].modelId == 35 &&
            core.worldObjects[25].collisionType == CollisionType::None &&
            core.worldObjects[26].collisionType == CollisionType::None,
            "Activation must copy the two suppressed cloud templates into drawable live actors.");
        const auto closedSeparation = core.worldObjects[25].posX - core.worldObjects[26].posX;
        const auto life = core.playerLife;
        for (int tick = 230; tick < 629; ++tick)
        {
            const auto result = core.Tick({1,1}, input);
            Check(result.status == GameTickStatus::Advanced && core.GetPlayerCamera().position == revealPosition &&
                core.playerLife == life,
                "The reveal view must remain anchored despite ordinary gravity, contacts and later animation.");
        }
        Check(core.worldObjects[2].displayType == DisplayType::VectorNormal &&
            core.worldObjects[25].posX - core.worldObjects[26].posX > closedSeparation + 900 &&
            core.cinematicDepthShade == 0,
            "The sun must become drawable, the two cloud actors must open apart, and storm attenuation must clear.");
        std::array<std::uint8_t, 54> original{}, current{};
        EncodeGameObject(leftTemplate, original.data(), original.size());
        EncodeGameObject(core.worldObjects[3], current.data(), current.size());
        Check(original == current, "The reveal must retain its hidden source cloud templates.");
        core.Tick({1,1}, input);
        Check(core.GetMenuPage() == MenuPage::StoryBook && !core.IsCutscenePlaying(),
            "The camera anchor must not delay the final book after the native 630-tick epilogue.");
        core.StartLevel(96);
        Check(core.GetPlayerCamera().position != revealPosition,
            "A later cutscene must not inherit the previous ending camera anchor.");
    }

    void TestEndingBookPreview(const std::filesystem::path& assets)
    {
        Host core(assets);
        Audio audio;
        core.audioHandler = &audio;
        core.screenTransitionsEnabled = true;
        const auto table = core.Read("SAMP\\S_TAB.PRB");
        core.LoadSoundEffects(table.data(), table.size());
        core.StartEndingBookPreview();
        const auto story = core.GetApplicationPresentation().story;
        Check(story && story->rigidTurn && !core.IsCutscenePlaying() && core.paths == 0,
            "The standalone ending book must open without playing the preceding recorded cutscene.");
        Check(audio.creations == 1 && audio.starts == 1 && !audio.looping && audio.music.size() > 800000,
            "A cold-start ending preview must load and start the original non-looping ending music.");
        core.CreateAmbientLoop(102);
        Check(audio.creations == 1 && audio.starts == 1,
            "Preview initialization must leave a valid track available for ordinary music reuse.");
        Input input;
        core.UpdateApplication(0.6, input);
        Check(core.GetApplicationPresentation().screenTint.r == 255,
            "The real-asset ending preview must fade in to neutral white.");
        input.anyKeyPressed = true;
        core.UpdateApplication(0, input);
        input.anyKeyPressed = false;
        core.UpdateApplication(0.6, input);
        core.UpdateApplication(0.6, input);
        for (int second = 0; second < 4; ++second) { core.UpdateApplication(1, input); }
        core.UpdateApplication(0.999, input);
        Check(core.GetMenuPage() == MenuPage::StoryBook && audio.stops == 0,
            "The closed cover and its music must remain for five seconds before automatic fade-out.");
        core.UpdateApplication(0.002, input);
        for (int second = 0; second < 2; ++second) { core.UpdateApplication(1, input); }
        Check(core.GetMenuPage() == MenuPage::StoryBook && audio.stops == 0 &&
            core.GetApplicationPresentation().screenTint.r >= 127 && audio.gain > 0.49f && audio.gain < 0.51f,
            "The final cover must take four seconds to fade out, including its non-looping music.");
        for (int second = 0; second < 2; ++second) { core.UpdateApplication(1, input); }
        Check(core.GetMenuPage() == MenuPage::MainMenu && audio.stops == 1 &&
            core.GetApplicationPresentation().screenTint.r == 0 && audio.gain == 0 &&
            core.lastMusic == "SAMP\\MUSIC14.WAV" && !audio.looping,
            "At black the final cover must clean up and switch to the original one-shot menu music.");
        core.UpdateApplication(0.075, input);
        Check(core.GetApplicationPresentation().screenTint.r == 128 && audio.gain > 0.49f && audio.gain < 0.51f,
            "The menu and its music must fade in at normal speed after the slow final-cover fade-out.");
        core.UpdateApplication(0.075, input);
        Check(core.GetApplicationPresentation().screenTint.r == 255 && audio.gain == 1,
            "The main menu and its music must be fully restored after 0.15 seconds.");
    }

    void TestScreenAudio(const std::filesystem::path& assets)
    {
        Host museum(assets);
        Audio audio;
        Input input;
        museum.audioHandler = &audio;
        museum.screenTransitionsEnabled = true;
        museum.StartLevel(98);
        Check(audio.creations == 0 && audio.starts == 0,
            "The museum must keep MUSIC1 delayed under the initial black fade.");
        museum.UpdateApplication(0.6, input);
        museum.UpdateApplication(0.6, input);
        for (int second = 0; second < 5; ++second) { museum.UpdateApplication(1, input); }
        Check(museum.lastMusic == "SAMP\\MUSIC1.WAV" && audio.looping && audio.gain == 1.f &&
            audio.starts == 1 && audio.startFrame == 0 && audio.loopStartFrame == 215000,
            "The museum must finish its delayed fade-in and repeat MUSIC1 without its opening.");
        input.cancelPressed = true;
        museum.UpdateApplication(1.0 / 33, input);
        input.cancelPressed = false;
        museum.UpdateApplication(0.3, input);
        Check(museum.GetMenuPage() == MenuPage::Gameplay && audio.gain > 0.49f && audio.gain < 0.51f &&
            audio.creations == 1,
            "Skipping a cutscene must fade its existing music with the outgoing picture, not switch early.");
        museum.UpdateApplication(0.3, input);
        Check(museum.GetMenuPage() == MenuPage::MainMenu && audio.gain == 0 &&
            museum.lastMusic == "SAMP\\MUSIC14.WAV" && !audio.looping && audio.creations == 2,
            "The museum-to-menu black midpoint must select one-shot MUSIC14.");
        museum.UpdateApplication(0.6, input);
        museum.UpdateApplication(1, input);
        Check(audio.gain == 1 && audio.creations == 2 && audio.starts == 2,
            "The main-menu cue must fade in once without being restarted on subsequent updates.");

        Host crystalBall(assets);
        Audio crystalAudio;
        crystalBall.audioHandler = &crystalAudio;
        crystalBall.StartLevel(91);
        Check(crystalBall.lastMusic == "SAMP\\MUSIC1.WAV" && !crystalAudio.looping,
            "The crystal-ball recording must use scene 91's selector 101, not a nonexistent MUSIC2.");

        Host ending(assets);
        Audio endingAudio;
        const auto effects = ending.Read("SAMP\\S_TAB.PRB");
        ending.LoadSoundEffects(effects.data(), effects.size());
        ending.audioHandler = &endingAudio;
        ending.screenTransitionsEnabled = true;
        ending.StartLevel(96);
        ending.UpdateApplication(0.6, input);
        ending.UpdateApplication(0.6, input);
        for (int tick = 0; tick < 498; ++tick)
        {
            if (ending.Tick({1,1}, input).status == GameTickStatus::LevelEnded) { break; }
        }
        ending.UpdateApplication(0.3, input);
        Check(ending.GetLoadedLevelNumber() == 96 && endingAudio.gain > 0.49f && endingAudio.gain < 0.51f,
            "Natural recorded-cutscene completion must fade music before loading the epilogue.");
        ending.UpdateApplication(0.3, input);
        Check(ending.GetLoadedLevelNumber() == 95 && endingAudio.gain == 0 &&
            endingAudio.creations == 1 && endingAudio.starts == 1 && endingAudio.stops == 0,
            "Selector 102 must retain the existing ending voice at black rather than restart its track.");
        ending.UpdateApplication(0.6, input);
        ending.UpdateApplication(0.6, input);
        Check(endingAudio.gain == 1 && endingAudio.creations == 1,
            "The epilogue must restore gain on the same ending track.");

        Host death(assets);
        Audio deathAudio;
        death.audioHandler = &deathAudio;
        death.screenTransitionsEnabled = true;
        death.StartLevel(50);
        death.UpdateApplication(0.6, input);
        death.UpdateApplication(0.6, input);
        death.ApplyPlayerLifeDelta(-death.playerLife);
        death.UpdateApplication(1, input);
        const auto firstGain = deathAudio.gain;
        death.UpdateApplication(1, input);
        death.UpdateApplication(0.5, input);
        const auto redGain = deathAudio.gain;
        Check(firstGain < 1 && firstGain > redGain && redGain > 0 && deathAudio.creations == 0,
            "Death must continuously reduce environmental audio throughout the slow red phase.");
        death.UpdateApplication(0.5, input);
        Check(deathAudio.gain > 0 && deathAudio.gain < redGain,
            "Death audio must continue fading without a gain jump when dark red becomes black.");
        death.UpdateApplication(0.5, input);
        Check(death.GetMenuPage() == MenuPage::MainMenu && deathAudio.gain == 0 &&
            death.lastMusic == "SAMP\\MUSIC14.WAV",
            "Death must switch from silent environmental audio to the menu cue only at black.");
    }

    void TestEnding(const std::filesystem::path& assets)
    {
        Host core(assets);
        Audio audio;
        Input input;
        core.StartLevel(26);
        const auto table = core.Read("SAMP\\S_TAB.PRB");
        core.LoadSoundEffects(table.data(), table.size());
        core.audioHandler = &audio;
        core.HandleLevelEndContact(core.worldObjects[19], false);
        Check(core.GetLoadedLevelNumber() == 96 && core.IsCutscenePlaying() && core.paths == 1,
            "Magician rescue must load DEMO6 in asset96, not meteor97 or the main menu.");
        Check(audio.creations == 1 && audio.starts == 1 && !audio.looping && audio.music.size() > 800000,
            "Ending music101 must decode MUSIC1's RIFF chunks as non-looping PCM.");
        const auto path = core.Read("LEVEL\\DEMO6.KOO");
        for (int frame = 0; frame < 498; ++frame)
        {
            if (frame == 100)
            {
                core.SetPaused(true);
                core.Tick({10,10}, input);
                core.SetPaused(false);
            }

            const auto result = core.Tick({1,1}, input);
            if (result.objects) { CheckSupported(*result.objects); }
            if (frame == 497)
            {
                Check(result.status == GameTickStatus::LevelEnded && core.GetLoadedLevelNumber() == 95,
                    "Exactly 498 recorded frames must transition into the native village epilogue.");
                break;
            }
            const auto offset = 3 + frame * 6;
            const auto x = WrapSignedWord(path[offset] | (path[offset + 1] << 8));
            const auto z = WrapSignedWord(path[offset + 2] | (path[offset + 3] << 8));
            Check(core.worldObjects[1].posX == x && core.worldObjects[1].posZ == z,
                "Recorded coordinates must match six-byte frames exactly, including after pause.");
        }
        Check(audio.creations == 1 && audio.starts == 1 && audio.stops == 0 &&
            core.worldObjects[1].itemValue == 630,
            "The 630-tick epilogue must reuse, not restart or interrupt, MUSIC1.");
        for (int tick = 0; tick < 630; ++tick)
        {
            const auto result = core.Tick({1,1}, input);
            if (result.objects) { CheckSupported(*result.objects); }
        }
        Check(core.GetMenuPage() == MenuPage::StoryBook && audio.stops == 0,
            "The complete epilogue must show the final chapter without interrupting its music.");
        core.UpdateApplication(0, input);
        bool coverTurn = false;
        for (int page = 0; page < 20 && core.GetMenuPage() == MenuPage::StoryBook; ++page)
        {
            coverTurn |= core.GetApplicationPresentation().story->rigidTurn;
            input.anyKeyPressed = true;
            core.UpdateApplication(0, input);
            input.anyKeyPressed = false;
            for (int frame = 0; frame < 4; ++frame) { core.UpdateApplication(0.3, input); }
        }
        Check(coverTurn && core.GetRuntimeState() == GameRuntimeState::NoLevel && audio.stops == 1 &&
            core.GetMenuPage() == MenuPage::MainMenu, "The complete ending must return cleanly to the main menu.");
    }
}

int main(int argc, char** argv)
{
    try
    {
        if (argc != 2) { throw std::invalid_argument("Pass the original asset directory."); }
        TestBossAndFloor(argv[1]);
        TestAuthoredBossChase(argv[1]);
        TestDamAndDebris(argv[1]);
        TestRecordedBatching(argv[1]);
        TestEndingInputs(argv[1]);
        TestVillageReveal(argv[1]);
        TestEndingBookPreview(argv[1]);
        TestEnding(argv[1]);
        TestScreenAudio(argv[1]);
        std::cout << "Final boss, breakable floor, rescue, recorded ending and music passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
