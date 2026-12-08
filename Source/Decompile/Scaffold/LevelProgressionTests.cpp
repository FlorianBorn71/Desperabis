#include "BehaviorDispatch.h"
#include "StoryBook.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <vector>

using namespace Desperabis;

namespace
{
    std::filesystem::path originalAssets;
    void Check(bool condition, const char* message)
    {
        if (!condition) { throw std::runtime_error(message); }
    }

    template<typename Exception, typename Action>
    void ExpectError(Action action)
    {
        bool caught = false;
        try { action(); }
        catch (const Exception&) { caught = true; }
        Check(caught, "Expected an explicit level-flow error.");
    }

    class Input final : public InputHandler
    {
    public:
        std::array<bool, static_cast<std::size_t>(InputKey::Count)> keys{};
        bool anyKeyPressed = false;
        bool IsKeyPressed(InputKey key) override { return keys.at(static_cast<std::size_t>(key)); }
        bool WasAnyKeyPressed() override { return anyKeyPressed; }
        void Set(InputKey key, bool down) { keys.at(static_cast<std::size_t>(key)) = down; }
    };

    class EffectsOnlyAudio final : public AudioHandler
    {
    public:
        int stops = 0;
        int plays = 0;
        std::uint8_t lastSample = 0, lastVolume = 0;
        int musicCreations = 0, ambientCreations = 0, ambientStarts = 0, ambientStops = 0;
        std::vector<std::uint8_t> music;
        std::uint16_t GetSampleCount() const override { return 129; }
        bool IsChannelPlaying(std::size_t) const override { return false; }
        void PlaySample(std::size_t, std::uint8_t sample, std::uint8_t volume) override
        {
            ++plays;
            lastSample = sample;
            lastVolume = volume;
        }
        void StopAllSamples() override { ++stops; }
        std::size_t GetSampleLength(std::uint8_t) const override { return 64; }
        void BeginAmbientLoopCreation(std::size_t) override { ++ambientCreations; }
        void CopyAmbient(std::uint8_t, std::size_t) override {}
        void MixAmbient(std::uint8_t, std::size_t, std::uint8_t) override {}
        void EndAmbientLoopCreation(std::size_t) override {}
        void StartAmbientPlayback() override { ++ambientStarts; }
        void StopAmbientPlayback() override { ++ambientStops; }
        void SetAmbientPaused(bool) override {}
        void SetAmbientGain(float) override {}
        void CreateMusicPlayback(const std::vector<std::uint8_t>& pcm, bool, std::size_t, std::size_t,
            std::uint32_t) override
        { ++musicCreations; music = pcm; }
    };

    class Host final : public GameContext
    {
    public:
        std::vector<LevelLoadRequest> requests;
        bool synchronous = true;
        bool fail = false;
        int creations = 0, destructions = 0;
        std::filesystem::path original;
        std::string message;
        std::string lastMusic;

        static LevelLoadData MakeLevel()
        {
            LevelLoadData data;
            data.level = std::make_unique<Level>(CreateDummyLevel());
            data.objects[1].health = 1000;
            data.objects[1].collisionMask = 1;
            data.objects[1].collisionRadiusXZ = data.objects[1].collisionRadiusY = 10;
            data.objects[2].health = 1000;
            data.objects[2].behavior = BehaviorType::IdleAnimation;
            data.objects[2].animFrame = 5;
            return data;
        }

        void OnObjectCreated(int) override { ++creations; }
        void OnObjectDestroyed(int) override { ++destructions; }
        void PromptUserMessage(std::string_view text, std::int16_t) override { message = text; }
        bool IsUserMessageActive() const override { return !message.empty(); }

    protected:
        void LoadLevel(const LevelLoadRequest& request) override
        {
            Check(GetRuntimeState() == GameRuntimeState::Loading &&
                GetPendingLevelLoad()->id == request.id, "Host must only load a core-authorized request.");
            requests.push_back(request);
            if (fail) { throw std::runtime_error("Fixture asset load failed."); }
            if (!synchronous) { return; }
            if (original.empty()) { CompleteLevelLoad(request.id, MakeLevel()); }
            else
            {
                LevelLoadData data;
                LoadLevelGeometry(request.levelNumber, data);
                LoadLevelObjects(request.levelNumber, data);
                InitializeLevelPlayerSpawn(data, { 0, 0, 100 });
                CompleteLevelLoad(request.id, std::move(data));
            }
        }

        std::vector<std::uint8_t> LoadFile(std::string_view filename) override
        {
            if (filename.substr(0, 10) == "SAMP\\MUSIC") { lastMusic = filename; }
            std::ifstream stream((original.empty() ? originalAssets : original) / std::string(filename), std::ios::binary);
            if (!stream) { throw std::runtime_error("Missing original fixture: " + std::string(filename)); }
            return { std::istreambuf_iterator<char>(stream), {} };
        }
    };

    RawGameObject Exit(std::int16_t lock = 0)
    {
        RawGameObject exit;
        exit.health = 1000;
        exit.collisionType = CollisionType::LevelEnd;
        exit.collisionMask = 1;
        exit.collisionRadiusXZ = exit.collisionRadiusY = 10;
        exit.doorLockOrGroupBitmask = lock;
        return exit;
    }

    void Ready(Host& host, Input& input, std::int16_t level = 10)
    {
        host.basicPlayerMovementEnabled = false;
        host.StartLevel(level);
        host.UpdateApplication(0, input);
    }

    void TestDestinationsAndCompletion()
    {
        constexpr std::array<std::int16_t, 29> sequence{
            50, 29, 30, 31, 32, 33, 36, 34, 35,
            9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 90, 19, 20, 21, 22, 23, 24, 97, 25, 26 };
        for (std::size_t i = 0; i < sequence.size(); ++i)
        {
            Host host;
            Input input;
            EffectsOnlyAudio audio;
            host.audioHandler = &audio;
            Ready(host, input, sequence[i]);
            const int destroyed = host.destructions;
            if (sequence[i] == 26 || sequence[i] == 35) { host.synchronous = false; }
            host.EndLevel();
            if (sequence[i] == 26 || sequence[i] == 35)
            {
                Check(host.requests.size() == 2 &&
                    host.requests.back().levelNumber == (sequence[i] == 35 ? 91 : 96) &&
                    host.GetRuntimeState() == GameRuntimeState::Loading &&
                    host.GetMenuPage() == MenuPage::Gameplay,
                    "Completing the final playable level must request the recorded ending.");
            }
            else if (sequence[i] == 50)
            {
                Check(host.requests.size() == 1 && host.GetMenuPage() == MenuPage::MainMenu &&
                    host.GetRuntimeState() == GameRuntimeState::NoLevel && !host.CanResumeGame() &&
                    !host.GetLoadedLevelNumber() && !host.GetPendingLevelLoad() && !host.GetLevel() &&
                    !host.collisionMap && host.destructions == destroyed + 2,
                    "Completing a game part must unload through lifecycle hooks and return to a non-resumable menu.");
                for (const auto& object : host.worldObjects)
                {
                    Check(object.health == 0, "Completed parts must leave no live world objects.");
                }
                input.Set(InputKey::UiCancelKey, true);
                host.UpdateApplication(0, input);
                Check(host.GetMenuPage() == MenuPage::MainMenu, "Escape cannot resume a completed part.");
                ExpectError<std::logic_error>([&] { host.EndLevel(); });
            }
            else
            {
                Check(host.requests.size() == 2 && host.requests.back().levelNumber == sequence[i + 1] &&
                    host.requests.back().id > host.requests.front().id &&
                    host.GetLoadedLevelNumber() == sequence[i + 1] &&
                    host.GetRuntimeState() == GameRuntimeState::Ready,
                    "Core must choose the next resource level, including nonnumeric transitions.");
            }
            Check(audio.stops >= 2, "Level transitions must stop the old effect channels.");
        }
        Host unknown;
        Input input;
        Ready(unknown, input, 99);
        ExpectError<std::logic_error>([&] { unknown.EndLevel(); });
        Check(unknown.GetLoadedLevelNumber() == 99 && unknown.requests.size() == 1,
            "Unknown progression must fail without inventing a destination.");
    }

    void TestContactAndTickBoundary()
    {
        Host host;
        Input input;
        Ready(host, input);
        host.ReplaceWorldObject(3, Exit());
        host.randomSeed = 123;
        input.Set(InputKey::AttackKey, true);
        const auto update = host.UpdateApplication(1, input);
        Check(update.tick && update.tick->status == GameTickStatus::LevelEnded &&
            update.tick->interaction->status == InteractionStatus::Applied &&
            !update.tick->objects && !update.tick->weapon && update.worldDeltaSeconds == 0 &&
            update.timing.frameTicks == 0 && host.GetLoadedLevelNumber() == 11 &&
            host.worldObjects[2].animFrame == 5 && host.randomSeed == 123,
            "Exit contact must load once and never simulate or attack in the new world using old-frame ticks.");
        Check(!host.UpdateApplication(1, input).tick, "Load completion must discard catch-up and block held input.");

        Host forced;
        Input noInput;
        Ready(forced, noInput);
        auto finalExit = Exit(42);
        finalExit.groupIndexOrLock = 1000;
        forced.ReplaceWorldObject(3, finalExit);
        Check(forced.Tick({ 0, 0 }, noInput).status == GameTickStatus::LevelEnded &&
            forced.GetMenuPage() == MenuPage::MainMenu && forced.requests.size() == 1,
            "Native field-44 terminal exits must finish the part regardless of lock or tick count.");

        Host locked;
        Input unlockInput;
        Ready(locked, unlockInput);
        locked.ReplaceWorldObject(3, Exit(7));
        Check(locked.Tick({ 0, 0 }, unlockInput).interaction->status == InteractionStatus::NoEffect &&
            locked.GetLoadedLevelNumber() == 10, "A locked exit must not auto-advance.");
        unlockInput.Set(InputKey::InteractionKey, true);
        Check(locked.Tick({ 0, 0 }, unlockInput).interaction->status == InteractionStatus::NoEffect &&
            locked.requests.size() == 1, "Locked exits require a matching key.");
        locked.inventory[0].health = 1000;
        locked.inventory[0].collisionType = CollisionType::Key;
        locked.inventory[0].itemValue = 6;
        Check(locked.Tick({ 0, 0 }, unlockInput).interaction->status == InteractionStatus::NoEffect &&
            locked.inventory[0].health == 1000, "Wrong keys must not unlock or advance.");
        locked.inventory[0].itemValue = 7;
        Check(locked.Tick({ 0, 0 }, unlockInput).interaction->status == InteractionStatus::Applied &&
            locked.worldObjects[3].doorLockOrGroupBitmask == 0 && locked.inventory[0].health == 0 &&
            locked.requests.size() == 1, "Manual exit interaction must unlock before automatic progression.");
        Check(locked.Tick({ 0, 0 }, unlockInput).status == GameTickStatus::LevelEnded &&
            locked.GetLoadedLevelNumber() == 11, "Unlocked exits advance on subsequent contact.");
        auto blocked = Exit(-1);
        Check(locked.HandleLevelEndContact(blocked, false).status == InteractionStatus::NoEffect &&
            locked.HandleLevelEndContact(blocked, true).status == InteractionStatus::NoEffect,
            "Negative exit gates are not ordinary automatic exits.");
        blocked.health = 0;
        Check(locked.HandleLevelEndContact(blocked, false).status == InteractionStatus::InactiveObject,
            "Inactive exits must not advance.");
    }

    void TestInventoryAndAsyncLoading()
    {
        Host host;
        Input input;
        Ready(host, input);
        for (int i = 0; i < 3; ++i)
        {
            host.inventory[i].health = 1000;
            host.inventory[i].collisionType = CollisionType::Weapon;
            host.inventory[i].itemValue = static_cast<std::int16_t>(i + 1);
            host.inventory[i].doorLockOrGroupBitmask = static_cast<std::int16_t>(i == 0 ? 11 : i == 1 ? 10 : -1);
        }
        host.inventory[3].health = 1000;
        host.inventory[3].collisionType = CollisionType::Key;
        host.inventory[3].itemValue = 99;
        host.inventory[4].health = 1000;
        host.inventory[4].collisionType = CollisionType::PickableMap;
        host.inventory[5] = host.inventory[0];
        host.inventory[5].health = 0;
        const auto removed = host.inventory[0];
        const auto kept = host.inventory[1];
        const auto key = host.inventory[3];
        host.hasMap = true;
        host.gold = 123;
        host.playerLife = 200 * 65536;
        host.weaponAmounts[3] = 17;
        host.selectedWeapon = host.requestedWeapon = WeaponType::Crossbow;
        host.weaponAnimationSpeed = 35;
        host.synchronous = false;
        host.EndLevel();
        Check(host.GetRuntimeState() == GameRuntimeState::Loading && host.GetPendingLevelLoad()->levelNumber == 11 &&
            host.GetLoadedLevelNumber() == 10, "Asynchronous loading must keep the old world frozen until completion.");
        auto expected = removed;
        expected.health = 0;
        Check(std::memcmp(&host.inventory[0], &expected, sizeof(expected)) == 0 &&
            std::memcmp(&host.inventory[1], &kept, sizeof(kept)) == 0 &&
            std::memcmp(&host.inventory[3], &key, sizeof(key)) == 0 &&
            host.inventory[2].health == 1000 && host.inventory[4].health == 0 && !host.hasMap &&
            host.selectedWeapon == WeaponType::None && host.requestedWeapon == WeaponType::None &&
            host.weaponAnimationSpeed == 0 && host.weaponInventorySlots[1] == 0 &&
            host.gold == 123 && host.playerLife == 200 * 65536 && host.weaponAmounts[3] == 17,
            "Progression must preserve keys/life/ammo, apply signed weapon/map cleanup, and cancel old attacks.");
        const auto request = *host.GetPendingLevelLoad();
        Check(!host.UpdateApplication(20, input).tick, "A pending next-level load must not advance simulation.");
        ExpectError<std::logic_error>([&] { host.EndLevel(); });
        host.FailLevelLoad(request.id, "Missing next-level asset.");
        Check(host.GetRuntimeState() == GameRuntimeState::LoadFailed && !host.GetPendingLevelLoad() &&
            host.GetLevelLoadError() == "Missing next-level asset." &&
            !host.UpdateApplication(20, input).tick, "Load failure must remain explicit and frozen.");
        ExpectError<std::logic_error>([&] { host.CompleteLevelLoad(request.id, Host::MakeLevel()); });
        host.synchronous = true;
        host.StartLevel(11);
        Check(host.GetLoadedLevelNumber() == 11 && host.GetLevelLoadError().empty(), "Failed transitions can be retried.");

        Host throwing;
        Input otherInput;
        Ready(throwing, otherInput);
        throwing.fail = true;
        ExpectError<std::runtime_error>([&] { throwing.EndLevel(); });
        Check(throwing.GetRuntimeState() == GameRuntimeState::LoadFailed &&
            throwing.GetLoadedLevelNumber() == 10 && throwing.requests.back().levelNumber == 11,
            "Synchronous provider errors must not look like successful level loads.");
        Host inactive;
        Input inactiveInput;
        Ready(inactive, inactiveInput);
        inactive.inventory[0] = removed;
        inactive.inventory[0].health = 0;
        inactive.selectedWeapon = inactive.requestedWeapon = WeaponType::Crossbow;
        inactive.EndLevel();
        Check(inactive.selectedWeapon == WeaponType::None && inactive.requestedWeapon == WeaponType::None,
            "Native transition weapon cleanup must not acquire an invented health gate.");
    }

    void TestCoreNavigationInput()
    {
        Host host;
        Input input;
        Ready(host, input);
        input.Set(InputKey::DebugNextLevelKey, true);
        Check(!host.UpdateApplication(0, input).tick && host.GetLoadedLevelNumber() == 11,
            "Debug level navigation is a core input decision even on zero-tick frames.");
        host.UpdateApplication(0, input);
        Check(host.GetLoadedLevelNumber() == 11, "Held navigation must not skip multiple levels.");
        input.Set(InputKey::DebugNextLevelKey, false);
        input.Set(InputKey::DebugNextGamePartKey, true);
        host.UpdateApplication(0, input);
        Check(host.GetLoadedLevelNumber() == 11, "Changing Shift while Tab is held must not create another press.");
        input.keys.fill(false);
        host.UpdateApplication(0, input);
        ExpectError<std::logic_error>([&] { host.StartNextGamePart(); });
        host.StartLevel(30);
        host.UpdateApplication(0, input);
        input.Set(InputKey::DebugNextGamePartKey, true);
        host.UpdateApplication(0, input);
        Check(host.GetLoadedLevelNumber() == 10, "Core must choose the next playable HERZ game-part entry.");
    }

    void TestOriginalNewGame(const std::filesystem::path& original)
    {
        constexpr std::array<std::int16_t, 3> starts{ 50, 30, 10 };
        for (std::size_t part = 0; part < starts.size(); ++part)
        {
            Host host;
            host.original = original;
            host.StartNewGame(static_cast<std::int16_t>(part + 1));
            const auto* previous = host.GetLevel();
            Check(host.GetLoadedLevelNumber() == starts[part] && host.GetRuntimeState() == GameRuntimeState::Ready &&
                host.GetMenuPage() == MenuPage::StoryBook && host.GetLevel()->geometryWidth > 0 &&
                host.worldObjects[1].health > 0, "New Game must install each part's original assets and player.");
            host.inventory[2].health = 1000;
            host.StartNewGame(static_cast<std::int16_t>(part + 1));
            Check(host.requests.size() == 2 && host.requests[0].id != host.requests[1].id &&
                host.GetLevel() != previous && host.inventory[2].health == 0,
                "Restarting the same part must actually reload its assets and discard carried inventory.");
        }
    }

    void TestStoryBook()
    {
        std::array<int, 256> advances{};
        const auto read = [](const std::filesystem::path& filename)
        {
            std::ifstream file(filename, std::ios::binary);
            if (!file) { throw std::runtime_error("Missing native story fixture."); }
            return std::vector<std::uint8_t>(std::istreambuf_iterator<char>(file), {});
        };
        for (std::size_t bank = 0; bank < NativeFontCharacters.size(); ++bank)
        {
            ReadStoryFontAdvances(read(originalAssets / ("ANIMS\\SCHRIFT" + std::to_string(bank) + ".AN2")),
                NativeFontCharacters[bank], advances);
        }
        const auto bytes = read(originalAssets / "LEVEL\\TEXTE.TXT");
        const std::string text(bytes.begin(), bytes.end());
        const auto info = read(originalAssets / "LEVEL\\LEVELS.INF");
        std::set<std::uint8_t> sections;
        for (std::size_t offset = 103; offset < info.size(); offset += 124)
        {
            if (info[offset] != 0) { sections.insert(info[offset]); }
        }
        for (const auto section : sections)
        {
            Check(!LayoutStorySection(text, section, advances).empty(),
                "Every authored level/intro story must produce readable pages.");
        }
        const auto introduction = LayoutStorySection(text, 80, advances);
        const auto ending = LayoutStorySection(text, 95, advances);
        Check(ending.size() >= 2 && ending.back().size() == 1 &&
            std::get<UiBitmap>(ending.back().front()).source == UiBitmapSource::BookCover,
            "The native closing marker must produce a separate cover, not another parchment page.");
        Check(introduction.size() > 2, "The original Part-1 introduction must paginate, not truncate.");
        bool illustrated = false;
        for (const auto& page : introduction)
        {
            for (const auto& command : page)
            {
                if (const auto* picture = std::get_if<UiBitmap>(&command)) { illustrated |= picture->frame == 0; }
                if (const auto* line = std::get_if<UiText>(&command))
                {
                    int width = 0;
                    auto visible = std::string_view(line->text);
                    while (!visible.empty() && visible.back() == ' ') { visible.remove_suffix(1); }
                    for (const unsigned char c : visible) { width += advances[c]; }
                    if (width > 300 || line->x != 20 || line->y > 226 || line->text.find('=') != std::string::npos)
                    {
                        throw std::runtime_error("Native layout bounds: width=" + std::to_string(width) +
                            ", y=" + std::to_string(line->y) + ", line=" + line->text);
                    }
                }
            }
        }
        Check(illustrated, "The Part-1 introduction must retain its ornate initial.");
        const auto commented = LayoutStorySection("@1\r\n// invisible note\r\nab=cd#++x#_y#", 1, advances);
        Check(commented.size() == 2 && std::get<UiText>(commented[0][0]).text == "abcd" &&
            std::get<UiText>(commented[0][1]).y == 49 && std::get<UiText>(commented[1][0]).y == 21,
            "Comments and untaken hyphens must be invisible; explicit page breaks reset native baselines.");
        auto uniform = advances;
        uniform.fill(10);
        const auto wrapped = LayoutStorySection("@10\nWrong#\n@1\n" + std::string(29, 'a') + "=bbbbbb#++x#", 1, uniform);
        Check(std::get<UiText>(wrapped[0][0]).text == std::string(29, 'a') + "-" &&
            std::get<UiText>(wrapped[0][1]).text == "bbbbbb" &&
            std::get<UiText>(wrapped[0][2]).y == 65,
            "Exact section markers, taken hyphenation, forced lines and six-pixel spacing must compose correctly.");
        ExpectError<std::runtime_error>([&] { LayoutStorySection("@1\n" + std::string(40, 'a'), 1, uniform); });
        Host host;
        host.original = originalAssets;
        EffectsOnlyAudio audio;
        const auto effects = read(originalAssets / "SAMP\\S_TAB.PRB");
        host.LoadSoundEffects(effects.data(), effects.size());
        host.audioHandler = &audio;
        host.StartNewGame(2);
        Check(host.GetApplicationPresentation().story.has_value() && audio.musicCreations == 1 &&
            host.lastMusic == "SAMP\\MUSIC20.WAV" && audio.ambientCreations == 0,
            "The Part-1 introduction must play MUSIC20, not the already loaded park's environmental ambience.");
        Input input;
        host.UpdateApplication(0, input);
        std::size_t visited = 0;
        bool castleSeen = false;
        for (int page = 0; page < 100; ++page)
        {
            if (host.GetMenuPage() == MenuPage::CastleIntroduction)
            {
                Check(!castleSeen && visited == introduction.size() &&
                    std::get<UiBitmap>(host.GetApplicationPresentation().commands.back()).source ==
                        UiBitmapSource::CastleIntroduction,
                    "The metadata-selected castle must appear after section 80 and before the park story.");
                castleSeen = true;
                Check(audio.musicCreations == 1 && audio.ambientCreations == 0 && audio.ambientStops == 0,
                    "The castle must retain its introductory music without restarting it or starting park ambience.");
                input.anyKeyPressed = true;
                host.UpdateApplication(0, input);
                input.anyKeyPressed = false;
                host.UpdateApplication(0, input);
                continue;
            }
            const auto view = host.GetApplicationPresentation().story;
            if (!view) { break; }
            ++visited;
            if (page == 0) { input.anyKeyPressed = true; }
            else { input.Set(InputKey::UiConfirmKey, true); }
            Check(!host.UpdateApplication(0, input).tick, "Book input must not simulate the loaded level.");
            input.anyKeyPressed = false;
            if (host.GetMenuPage() == MenuPage::CastleIntroduction)
            {
                input.Set(InputKey::UiConfirmKey, false);
                host.UpdateApplication(0, input);
                continue;
            }
            if (host.GetMenuPage() != MenuPage::StoryBook) { break; }
            const auto seed = host.randomSeed;
            input.anyKeyPressed = true;
            host.UpdateApplication(0.6, input);
            input.anyKeyPressed = false;
            Check(host.GetApplicationPresentation().story->pageIndex == view->pageIndex,
                "The old page must remain current during the turn.");
            host.UpdateApplication(0.3, input);
            Check(host.GetApplicationPresentation().story->pageIndex == view->pageIndex,
                "The slower turn must still be in progress after 0.9 seconds.");
            host.UpdateApplication(0.3, input);
            Check(host.GetApplicationPresentation().story->pageIndex == view->pageIndex + 1,
                "Landing must advance exactly one page.");
            host.UpdateApplication(0.5, input);
            Check(host.GetApplicationPresentation().story->turn == -1 && host.randomSeed == seed,
                "Holding a key or animating a turn cannot consume gameplay RNG or start another turn.");
            input.Set(InputKey::UiConfirmKey, false);
            host.UpdateApplication(0, input);
        }
        Check(castleSeen && host.GetMenuPage() == MenuPage::Gameplay && host.levelElapsedTicks == 0 &&
            visited == introduction.size() + LayoutStorySection(text, 30, advances).size(),
            "The complete introduction and level story must finish without advancing gameplay.");
        Check(audio.ambientCreations == 1 && audio.ambientStarts == 2 && audio.ambientStops == 1,
            "The park's environmental loop must start only after its silent story pages finish.");
        const auto paperSamples = effects.begin() + 4 + 50 * 5 + 1;
        Check(audio.plays == visited - 2 && audio.lastVolume == 255 &&
            std::find(paperSamples, paperSamples + effects[4 + 50 * 5], audio.lastSample) !=
                paperSamples + effects[4 + 50 * 5],
            "Paper turns must play effect 51; castle-image transitions must not rustle paper.");
        host.audioHandler = nullptr;
        host.StartLevel(31);
        Check(host.GetMenuPage() == MenuPage::Gameplay, "Development loads must bypass the story.");
        const auto saved = host.CaptureSaveGame("Story restore");
        host.LoadGame(saved);
        Check(host.GetMenuPage() == MenuPage::Gameplay, "Restoring a save must bypass the story.");
        host.EndLevel();
        Check(host.GetLoadedLevelNumber() == 32 && host.GetMenuPage() == MenuPage::StoryBook,
            "Normal progression must show the destination level's story.");
        for (const bool deferred : {false, true})
        {
            Host preview;
            preview.synchronous = !deferred;
            preview.StartEndingBookPreview();
            if (deferred)
            {
                Check(preview.GetRuntimeState() == GameRuntimeState::Loading,
                    "The ending preview must wait for deferred scene loading.");
                preview.CompleteLevelLoad(preview.GetPendingLevelLoad()->id, Host::MakeLevel());
            }
            Input keys;
            preview.UpdateApplication(0, keys);
            const auto view = preview.GetApplicationPresentation().story;
            Check(view && view->pageIndex == ending.size() - 2 && view->rigidTurn &&
                !preview.IsCutscenePlaying(),
                "Startup preview must show the last paper page and select a rigid next cover.");
            const auto seed = preview.randomSeed;
            keys.anyKeyPressed = true;
            preview.UpdateApplication(0, keys);
            keys.anyKeyPressed = false;
            preview.UpdateApplication(0.6, keys);
            Check(preview.GetApplicationPresentation().story->turn > 0 &&
                preview.GetApplicationPresentation().story->pageIndex == view->pageIndex,
                "The rigid cover must animate without prematurely replacing the underlying paper.");
            preview.UpdateApplication(0.6, keys);
            const auto closed = preview.GetApplicationPresentation().story;
            Check(closed && closed->current.size() == 1 && !closed->rigidTurn &&
                std::get<UiBitmap>(closed->current.front()).source == UiBitmapSource::BookCover &&
                preview.randomSeed == seed,
                "Landing must retain the closed cover without simulating the cutscene.");
            if (deferred)
            {
                keys.anyKeyPressed = true;
                preview.UpdateApplication(0, keys);
            }
            else
            {
                for (int second = 0; second < 4; ++second) { preview.UpdateApplication(1, keys); }
                preview.UpdateApplication(0.999, keys);
                Check(preview.GetMenuPage() == MenuPage::StoryBook,
                    "The closed cover must remain visible for approximately five seconds.");
                preview.UpdateApplication(0.002, keys);
            }
            Check(preview.GetMenuPage() == MenuPage::MainMenu &&
                preview.GetRuntimeState() == GameRuntimeState::NoLevel && !preview.hasActiveGame,
                "Dismissing the closed ending book must clean up rather than resume the epilogue.");
        }
    }

    void TestOriginalExit(const std::filesystem::path& original)
    {
        Host host;
        Input input;
        host.original = original;
        Ready(host, input);
        Check(host.worldObjects[17].collisionType == CollisionType::LevelEnd &&
            host.worldObjects[17].doorLockOrGroupBitmask == 0, "Expected original level-10 exit at slot 17.");
        const auto exit = host.worldObjects[17];
        for (int slot = 2; slot <= 164; ++slot)
        {
            if (slot != 17) { host.SetObjectHealth(host.worldObjects[slot], 0); }
        }
        auto player = host.worldObjects[1];
        player.posX = exit.posX;
        player.posY = exit.posY;
        player.posZ = exit.posZ;
        host.ReplaceWorldObject(1, player);
        const auto result = host.Tick({ 1, 1 }, input);
        Check(result.status == GameTickStatus::LevelEnded && host.requests.size() == 2 &&
            host.requests.back().levelNumber == 11 && host.GetLoadedLevelNumber() == 11 &&
            host.GetLevel()->geometryWidth > 0 && host.GetPlayerCamera().position !=
                std::array<std::int16_t, 3>{ exit.posX, exit.posY, exit.posZ },
            "Original exit contact must authorize and install actual level-11 geometry, objects and player spawn.");
    }
}

int main(int argc, char** argv)
{
    try
    {
        if (argc != 2) { throw std::invalid_argument("Expected the original assets directory."); }
        originalAssets = argv[1];
        TestDestinationsAndCompletion();
        TestContactAndTickBoundary();
        TestInventoryAndAsyncLoading();
        TestCoreNavigationInput();
        TestOriginalNewGame(argv[1]);
        TestStoryBook();
        TestOriginalExit(argv[1]);
        std::cout << "Level progression tests passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
