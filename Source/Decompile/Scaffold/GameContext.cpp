#include "GameContext.h"
#include "StringResources.h"
#include "BehaviorDispatch.h"
#include "GameMath.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <iterator>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace Desperabis
{
    namespace
    {
        std::int16_t AbsoluteWord(std::int16_t value)
        {
            return value < 0 ? WrapSignedWord(-static_cast<std::int32_t>(value)) : value;
        }

        struct HeightPosition
        {
            int column;
            int row;
            std::uint16_t fractionX;
            std::uint16_t fractionZ;
        };

        HeightPosition GetHeightPosition(std::int16_t x, std::int16_t z)
        {
            const int column = x / 100;
            const int zTile = z / 100;
            if (column < -128 || column > 127 || zTile < -128 || zTile > 127)
            {
                throw std::overflow_error("Height lookup would overflow the DOS signed-byte division.");
            }
            return { column - 1, 40 - zTile,
                static_cast<std::uint16_t>((x % 100) * 661),
                static_cast<std::uint16_t>((z % 100) * 661) };
        }

        HeightPosition GetHeightCell(std::int16_t x, std::int16_t z)
        {
            auto position = GetHeightPosition(x, z);
            const int index = position.row * static_cast<int>(Level::Width) + position.column;
            if (index < 0 || index >= static_cast<int>(Level::Width * Level::Height))
            {
                throw std::out_of_range("Height lookup is outside the 50x40 level.");
            }
            position.column = index % static_cast<int>(Level::Width);
            position.row = index / static_cast<int>(Level::Width);
            return position;
        }

        enum class GeometryPlane
        {
            WallTextures, FloorObjects, CeilingObjects, FloorHeights, RoomHeights, SurfaceFlags, CollisionMaterials
        };

        std::uint8_t ReadGeometrySample(const Level& terrain, GeometryPlane plane,
            const HeightPosition& position, int offset = 0)
        {
            // DOS planes are contiguous in this order; boundary samples can belong to a neighboring plane.
            const std::array<const std::uint8_t (*)[Level::Width], 7> planes = {
                terrain.wallTextures, terrain.floorObjects, terrain.ceilingObjects, terrain.floorHeights,
                terrain.roomHeights, terrain.surfaceFlags, terrain.collisionMaterials
            };
            constexpr int planeSize = static_cast<int>(Level::Width * Level::Height);
            const int index = static_cast<int>(plane) * planeSize +
                position.row * static_cast<int>(Level::Width) + position.column + offset;
            if (index < 0 || index >= static_cast<int>(planes.size()) * planeSize)
            {
                throw std::out_of_range("Height sample is outside the native geometry planes.");
            }
            const auto localIndex = static_cast<std::size_t>(index % planeSize);
            return planes[index / planeSize][localIndex / Level::Width][localIndex % Level::Width];
        }

        std::uint16_t Interpolate(std::uint16_t first, std::uint16_t second, std::uint16_t fraction)
        {
            const auto sum = static_cast<std::uint32_t>(first) * (65535u - fraction) +
                static_cast<std::uint32_t>(second) * fraction;
            return static_cast<std::uint16_t>(sum >> 16);
        }

        std::uint16_t InterpolateHeight(const std::array<std::int16_t, 4>& corners,
            const HeightPosition& position)
        {
            const auto upper = Interpolate(static_cast<std::uint16_t>(corners[0]),
                static_cast<std::uint16_t>(corners[1]), position.fractionX);
            const auto lower = Interpolate(static_cast<std::uint16_t>(corners[2]),
                static_cast<std::uint16_t>(corners[3]), position.fractionX);
            return Interpolate(lower, upper, position.fractionZ);
        }

        std::array<std::int16_t, 4> GetCorners(
            const Level& terrain, GeometryPlane plane, const HeightPosition& position)
        {
            return { ReadGeometrySample(terrain, plane, position),
                ReadGeometrySample(terrain, plane, position, 1),
                ReadGeometrySample(terrain, plane, position, static_cast<int>(Level::Width)),
                ReadGeometrySample(terrain, plane, position, static_cast<int>(Level::Width + 1)) };
        }

        std::int16_t RepeatFloor(std::int16_t corner, std::int16_t queryHeight, std::int16_t step)
        {
            corner = WrapSignedWord(corner % step - step);
            const auto threshold = WrapSignedWord(queryHeight - 28);
            for (unsigned int iterations = 0; threshold > corner; ++iterations)
            {
                if (iterations == 65536u)
                {
                    throw std::runtime_error("Repeated-floor lookup would loop forever in the DOS game.");
                }
                corner = WrapSignedWord(corner + step);
            }
            return std::clamp<std::int16_t>(corner, 0, 255);
        }

        std::int16_t GetTerrainHeight(const Level& terrain, std::int16_t repeatHeight,
            std::int16_t x, std::int16_t y, std::int16_t z)
        {
            const auto position = GetHeightPosition(x, z);
            const auto surface = ReadGeometrySample(terrain, GeometryPlane::SurfaceFlags, position) & 31;
            auto corners = GetCorners(terrain, GeometryPlane::FloorHeights, position);
            const auto halfY = y >= 0 ? y / 2 : (static_cast<int>(y) - 1) / 2;
            const auto queryHeight = WrapSignedWord(-halfY);
            constexpr int stackedFloorSurface = 28;
            if (surface == stackedFloorSurface)
            {
                const auto room = GetCorners(terrain, GeometryPlane::RoomHeights, position);
                for (std::size_t i = 0; i < corners.size(); ++i)
                {
                    corners[i] = WrapSignedWord(corners[i] - room[i]);
                }
                if (WrapSignedWord(*std::max_element(corners.begin(), corners.end()) - 5) < queryHeight)
                {
                    for (std::size_t i = 0; i < corners.size(); ++i)
                    {
                        corners[i] = WrapSignedWord(corners[i] + room[i]);
                    }
                }
            }
            if (repeatHeight > 0 && surface != 0)
            {
                for (auto& corner : corners) { corner = RepeatFloor(corner, queryHeight, repeatHeight); }
            }
            return WrapSignedWord(-2 * static_cast<std::int32_t>(InterpolateHeight(corners, position)));
        }

        bool AxisOverlaps(std::int16_t first, std::int16_t second,
            std::int16_t firstRadius, std::int16_t secondRadius)
        {
            const auto difference = WrapSignedWord(first - second);
            const auto distance = difference < 0 ? WrapSignedWord(-difference) : difference;
            return distance < WrapSignedWord(firstRadius + secondRadius);
        }

        bool ObjectsOverlap(const RawGameObject& source, const RawGameObject& candidate)
        {
            return (source.collisionMask & candidate.collisionMask) != 0 &&
                AxisOverlaps(source.posX, candidate.posX, source.collisionRadiusXZ, candidate.collisionRadiusXZ) &&
                AxisOverlaps(source.posY, candidate.posY, source.collisionRadiusY, candidate.collisionRadiusY) &&
                AxisOverlaps(source.posZ, candidate.posZ, source.collisionRadiusXZ, candidate.collisionRadiusXZ);
        }

        struct SubmarineRoutePoint
        {
            std::int16_t x, z;
            std::int16_t reach = 500;
        };

        constexpr SubmarineRoutePoint SubmarineRoute[]{
            {1950,2250}, {1850,2125}, {1800,2000}, {1750,1875},
            {1700,1750}, {1650,1625}, {1600,1500}, {1550,1400},
            {1450,1325}, {1350,1250}, {1275,1175}, {1225,1100},
            {1175,1000}, {1150,900}, {1150,800}, {1200,700},
            {1300,650}, {1450,625}, {1600,625}, {1750,625},
            {1900,625}, {2050,625}, {2200,600}, {2350,625},
            {2500,675}, {2650,725}, {2800,750}, {2950,750},
            {3100,750}, {3250,775}, {3400,775}, {3550,800},
            {3700,850}, {3800,925}, {3850,1050}, {3900,1200},
            {3900,1350}, {3950,1500}, {4000,1650}, {4050,1800},
            {4100,1950}, {4125,2100}, {4175,2250}, {4150,2250}, {4150,2375},
            {4125,2525}, {4100,2625}, {3975,2750}, {3900,2850},
            {3825,3000}, {3775,3125}, {3700,3250}, {3550,3250},
            {3400,3250}, {3250,3250}, {3100,3250}, {3050,3250},
            {2900,3250}, {2750,3250}, {2625,3250}, {2550,3300},
            {2500,3400}, {2500,3500}, {2550,3600}, {2675,3625},
            {2800,3600}, {2925,3550}, {3025,3550}, {3050,3600},
            {3050,3725}, {3050,3830,120}
        };

        RawGameObject MakeSubmarineNavigationHint(std::size_t waypoint, const Level& terrain,
            std::int16_t repeatHeight)
        {
            const auto& point = SubmarineRoute[waypoint];
            RawGameObject hint{};
            hint.behavior = BehaviorType::SubmarineNavigationHint;
            hint.behaviorParameter = 2;
            hint.health = 1000;
            hint.displayType = DisplayType::Hidden;
            hint.posX = point.x;
            hint.posZ = point.z;
            hint.posY = WrapSignedWord(GetTerrainHeight(terrain, repeatHeight, point.x, 0, point.z) + 45);
            hint.itemValue = static_cast<std::int16_t>(waypoint);
            return hint;
        }
    }

    GameContext::GameContext() { menuCursorY = GetMenuCursorTargetY(); }
    GameContext::~GameContext() = default;
    GameContext::GameContext(GameContext&&) noexcept = default;
    GameContext& GameContext::operator=(GameContext&&) noexcept = default;

    void GameContext::OnObjectCreated(int) {}
    void GameContext::OnLightFlash(const LightFlash&) {}
    void GameContext::OnFireEmitted(int, const std::array<std::int16_t, 3>&) {}

    void GameContext::FlashLight(const std::array<std::int16_t, 3>& position,
        const std::array<std::uint8_t, 3>& color, float fadeInSeconds, float fadeOutSeconds, float radius)
    {
        if (!std::isfinite(fadeInSeconds) || !std::isfinite(fadeOutSeconds) ||
            fadeInSeconds < 0.f || fadeOutSeconds < 0.f || fadeInSeconds + fadeOutSeconds <= 0.f ||
            !std::isfinite(fadeInSeconds + fadeOutSeconds) || !std::isfinite(radius) || radius <= 0.f)
        {
            GAME_ERROR_AND_RETURN(std::invalid_argument("Light flashes require finite nonnegative fade times, a positive duration and radius."));
        }
        OnLightFlash({position, color, fadeInSeconds, fadeOutSeconds, radius});
    }
    void GameContext::OnLightningShown(const LightningFlash&) {}
    void GameContext::OnLightningHidden() {}
    void GameContext::OnObjectDestroyed(int) {}
    void GameContext::OnObjectUpdateFailed(int slot, BehaviorType behavior, std::string_view message)
    {
        const auto context = "Object update failed [level " +
            (loadedLevelNumber ? std::to_string(*loadedLevelNumber) : "none") + ", slot " + std::to_string(slot) +
            ", behavior " + std::to_string(static_cast<unsigned int>(behavior)) + "]";
        Diagnostics::ReportOnce(context, message);
    }
    void GameContext::OnPlayerHealthChanged(std::int32_t, std::int32_t) {}
    void GameContext::OnUnderwaterChanged(bool) {}
    void GameContext::OnPlayerOxygenChanged(std::int32_t, std::int32_t) {}

    int GameContext::FindWorldObjectSlot(const RawGameObject& object) const
    {
        for (std::size_t slot = 1; slot < worldObjects.size(); ++slot)
        {
            if (&worldObjects[slot] == &object) { return static_cast<int>(slot); }
        }
        return -1;
    }

    void GameContext::NotifyObjectCreated(const RawGameObject& object)
    {
        const auto slot = FindWorldObjectSlot(object);
        if (slot != -1 && object.health > 0) { OnObjectCreated(slot); }
    }

    void GameContext::SetObjectHealth(RawGameObject& object, std::int16_t health)
    {
        const bool active = object.health > 0;
        if (active == (health > 0))
        {
            object.health = health;
            return;
        }
        const auto slot = FindWorldObjectSlot(object);
        if (slot != -1 && active && health <= 0) { OnObjectDestroyed(slot); }
        object.health = health;
        if (slot != -1 && !active && health > 0) { OnObjectCreated(slot); }
    }

    void GameContext::ReplaceWorldObject(int slot, RawGameObject object)
    {
        if (slot < 1 || slot >= static_cast<int>(worldObjects.size()))
        {
            throw std::out_of_range("World-object lifecycle slots must be in 1..165.");
        }
        auto& current = worldObjects[static_cast<std::size_t>(slot)];
        if (current.health > 0) { OnObjectDestroyed(slot); }
        current = object;
        NotifyObjectCreated(current);
    }

    RawGameObject DecodeGameObject(const std::uint8_t* bytes, std::size_t size)
    {
        if (bytes == nullptr || size != sizeof(RawGameObject))
        {
            throw std::invalid_argument("An object payload must contain exactly 54 bytes.");
        }
        RawGameObject object;
        std::memcpy(&object, bytes, sizeof(object));
        return object;
    }

    void EncodeGameObject(const RawGameObject& object, std::uint8_t* bytes, std::size_t size)
    {
        if (bytes == nullptr || size != sizeof(RawGameObject))
        {
            throw std::invalid_argument("An object payload must contain exactly 54 bytes.");
        }
        std::memcpy(bytes, &object, sizeof(object));
    }

    LevelLoadRequest GameContext::StartLevel(std::int16_t levelNumber, bool showStory)
    {
        if (levelNumber <= 0) { throw std::invalid_argument("Level numbers must be positive."); }
        if (pendingLevelLoad) { throw std::logic_error("A level load is already in progress."); }
        if (nextLoadRequestId == std::numeric_limits<std::uint64_t>::max())
        {
            throw std::overflow_error("Level load request IDs are exhausted.");
        }
        const LevelLoadRequest request{ ++nextLoadRequestId, levelNumber };
        pendingLevelStory = showStory;
        storyEndsGame = false;
        if (!showStory) { pendingEndingBookPreview = false; }
        if (!showStory) { pendingStorySections.clear(); }
        storyPages.clear();
        storyPageAudio.clear();
        storyPageIndex = 0;
        storySeconds = 0;
        storyTurn = -1;
        pendingLevelLoad = request;
        levelLoadError.clear();
        runtimeState = GameRuntimeState::Loading;
        try
        {
            cutscenePlaying = false;
            introCredit.reset();
            applicationTickAccumulator = 0;
            ResetUnderwater();
            StopAllSoundEffects();
            const bool reuseEndingMusic = loadedLevelNumber == 96 && request.levelNumber == 95 && musicAmbientLoaded;
            if (!reuseEndingMusic)
            {
                if (audioHandler && ambientPlaybackActive) { audioHandler->StopAmbientPlayback(); }
                ambientPlaybackActive = false;
                musicAmbientLoaded = false;
                activeAmbientSelector.reset();
            }
            ClearLightningFlashes();
            LoadLevel(request);
        }
        catch (const std::exception& error)
        {
            if (pendingLevelLoad && pendingLevelLoad->id == request.id)
            {
                FailLevelLoad(request.id, error.what());
            }
            throw;
        }
        return request;
    }

    RawGameObject GameContext::InitializeLevelPlayer(const PlayerCamera& spawn)
    {
        RawGameObject player;
        player.health = 1000;
        // Save-derived normal shape, not yet a traced EXE initialization routine; see BehaviorRecovery.md.
        player.collisionMask = 3;
        player.collisionRadiusXZ = 15;
        player.collisionRadiusY = 23;
        player.posX = spawn.position[0];
        player.posY = WrapSignedWord(spawn.position[1] - player.collisionRadiusY - 2);
        player.posZ = spawn.position[2];
        player.velocityX = spawn.direction[0];
        player.velocityY = spawn.direction[1];
        player.velocityZ = spawn.direction[2];
        return player;
    }

    void GameContext::CompleteLevelLoad(std::uint64_t requestId, LevelLoadData data)
    {
        const bool restoringSave = pendingSaveGame.has_value();
        if (!pendingLevelLoad || pendingLevelLoad->id != requestId)
        {
            throw std::logic_error("Level completion does not match the pending request.");
        }
        if (!data.level || !data.level->collisionMap)
        {
            throw std::invalid_argument("A loaded level requires owned geometry and a collision map.");
        }
        if (data.playerSpawn) { data.objects[1] = InitializeLevelPlayer(*data.playerSpawn); }
        LightingCache newLighting;
        newLighting.Reset(data.objects[1].posX, data.objects[1].posZ);

        // The standalone preview skips scene 96, which normally supplies selector 102's music.
        levelAmbientSound = pendingEndingBookPreview && data.ambientSound == 102 ?
            std::optional<std::uint8_t>{std::uint8_t{101}} : data.ambientSound;

        for (std::size_t slot = 1; slot < worldObjects.size(); ++slot)
        {
            SetObjectHealth(worldObjects[slot], 0);
        }
        ownedLevel = std::move(data.level);
        level = ownedLevel.get();
        collisionMap = ownedLevel->collisionMap.get();
        collisionmapUploadDirty = true;
        worldObjects = data.objects;
        levelElapsedTicks = 0;
        playerForwardSpeed = 0;
        playerSidewaysSpeed = 0;
        playerTurnSpeed = 0;
        playerVerticalSpeed = 0;
        playerWalkPhase = 0;
        playerSurfaceSpeedLimit = 5;
        playerMapCollisionsEnabled = true;
        playerLadderMovement = false;
        playerRenderTable = 0;
        windX = windZ = 0;
        skyEnabled = level->hasSky;
        ClearLightningFlashes();
        playerIndoors = false;
        rainAmbientActive = data.ambientSound == 1;
        if (audioHandler && ambientPlaybackActive && rainAmbientActive)
        {
            audioHandler->SetAmbientIndoor(false);
        }
        playerLookHeight = 110;
        playerTargetLookHeight = 110;
        playerBodyHeight = 45;
        playerPostureDelta = 0;
        playerDeathDirection.reset();
        playerGrounded = false;
        playerUnderwater = false;
        // Host policy: seed normal heading from its supplied view vector; zero means face +Z.
        // TODO: Load native DS:D4D0/DC4C and the working camera position from recovered level/save initialization.
        playerHeading = worldObjects[1].velocityX == 0 && worldObjects[1].velocityZ == 0 ? 0 :
            GetVectorAngle(worldObjects[1].velocityX, WrapSignedWord(-static_cast<int>(worldObjects[1].velocityZ)));
        playerTargetHeading = playerHeading;
        floorRepeatHeight = data.floorRepeatHeight;
        floorSurfaceValue = -1;
        playerCollisionSlot = 0;
        std::fill(std::begin(switchGroupMasks), std::end(switchGroupMasks), std::uint8_t{ 0xff });
        PromptUserMessage({}, 0);
        soundListenerX = worldObjects[1].posX;
        soundListenerZ = worldObjects[1].posZ;
        lightingCache = newLighting;
        field_DC34 = 0;
        if (pendingSaveGame) { RestoreSaveGame(); }
        controlledVehicleSlot = 0;
        for (std::size_t slot = 2; slot <= 164; ++slot)
        {
            const auto& object = worldObjects[slot];
            if (object.health > 0 && (object.behavior == BehaviorType::Lorry ||
                object.behavior == BehaviorType::Submarine) && object.doorLockOrGroupBitmask > 0)
            {
                controlledVehicleSlot = static_cast<std::uint16_t>(slot);
            }
        }
        if (DEBUG_noPlayerCollision) { ApplyPlayerLifeDelta(0); }
        loadedLevelNumber = pendingLevelLoad->levelNumber;
        if (!restoringSave)
        {
            OnFreshLevelLoaded();
            UpdateModelAttachments();
        }
        BeginCutscene(restoringSave);
        if (pendingLevelStory && !restoringSave) { BeginLevelStory(); }
        pendingLevelStory = false;
        hasActiveGame = loadedLevelNumber != 98;
        runtimeState = GameRuntimeState::Ready;
        if (screenTransitionsEnabled && screenFade == ScreenFade::None)
        {
            fadeScreenAudio = true;
            SetScreenAudioGain(0);
        }
        CommitMenuPage(storyPages.empty() ? MenuPage::Gameplay : MenuPage::StoryBook);
        RefreshScreenAudio();
        pendingLevelLoad.reset();
        levelLoadError.clear();
        if (screenTransitionsEnabled && screenFade == ScreenFade::None)
        {
            fadeMenuContentOnly = false;
            BeginScreenFadeIn(0.6);
        }
        applicationPageChanged = true;
        applicationTickAccumulator = 0;
        for (std::size_t slot = 1; slot < worldObjects.size(); ++slot)
        {
            NotifyObjectCreated(worldObjects[slot]);
        }
    }

    void GameContext::FailLevelLoad(std::uint64_t requestId, std::string_view error)
    {
        if (!pendingLevelLoad || pendingLevelLoad->id != requestId)
        {
            throw std::logic_error("Level failure does not match the pending request.");
        }
        if (error.empty()) { throw std::invalid_argument("Level loading failures require an error message."); }
        levelLoadError = error;
        pendingEndingBookPreview = false;
        cutscenePlaying = false;
        pendingSaveGame.reset();
        pendingLevelLoad.reset();
        runtimeState = GameRuntimeState::LoadFailed;
    }

    GameRuntimeState GameContext::GetRuntimeState() const { return runtimeState; }
    std::optional<LevelLoadRequest> GameContext::GetPendingLevelLoad() const { return pendingLevelLoad; }
    std::optional<std::int16_t> GameContext::GetLoadedLevelNumber() const { return loadedLevelNumber; }
    const std::string& GameContext::GetLevelLoadError() const { return levelLoadError; }
    void GameContext::SetPaused(bool value)
    {
        paused = value;
        if (value) { applicationTickAccumulator = 0; }
        RefreshUnderwaterPresentation();
    }
    bool GameContext::IsPaused() const { return paused; }
    const std::array<RawGameObject, 166>& GameContext::GetWorldObjects() const { return worldObjects; }
    const Level* GameContext::GetLevel() const { return level; }
    const LightingCache& GameContext::GetLightingCache() const { return lightingCache; }

    PlayerCamera GameContext::GetPlayerCamera() const
    {
        const auto& player = worldObjects[1];
        // E1F4..E210: object-center Y = working/view Y - vertical radius - 2.
        const auto eyeY = loadedLevelNumber ?
            WrapSignedWord(player.posY + player.collisionRadiusY + 2) : player.posY;
        const std::array<std::int16_t, 3> direction{player.velocityX, player.velocityY, player.velocityZ};
        PlayerCamera camera{ { player.posX, eyeY, player.posZ },
            playerLife <= 0 && playerDeathDirection ? *playerDeathDirection : direction, playerLookHeight };
        if (IsCutscenePlaying())
        {
            for (const auto& object : worldObjects)
            {
                if (object.health <= 0 || (object.behavior != BehaviorType::Meteor &&
                    object.behavior != BehaviorType::MeteorImpact)) { continue; }
                const float dx = static_cast<float>(object.posX - player.posX);
                const float dz = static_cast<float>(object.posZ - player.posZ);
                const float distance = std::sqrt(dx * dx + dz * dz);
                if (distance > 0.f) { camera.elevationSlope = (object.posY - eyeY) / distance; }
                break;
            }
        }
        return camera;
    }

    void GameContext::UpdatePlayerDeathCamera()
    {
        if (!playerDeathDirection) { return; }
        auto& player = worldObjects[1];
        // E3BF..E424, stepped at the controller clock; saturate the acceleration to avoid long-death word wrap.
        playerPostureDelta = static_cast<std::int16_t>(
            std::max(-32768, std::min(-1, static_cast<int>(playerPostureDelta)) - 1));
        playerBodyHeight = static_cast<std::int16_t>(
            std::max(15, static_cast<int>(playerBodyHeight) + playerPostureDelta));
        std::int16_t slopeX = 0, slopeZ = 0;
        const auto floor = QueryTerrainSupport(player.posX, GetPlayerCamera().position[1],
            player.posZ, slopeX, slopeZ);
        player.posY = WrapSignedWord(floor + playerBodyHeight - player.collisionRadiusY - 2);
        playerLookHeight = WrapSignedWord(playerLookHeight + GetStepToward(playerLookHeight, 10, 5));
        playerHitEffectTicks = 100;
    }

    void GameContext::RequestPlayerJump()
    {
        if (worldObjects[1].generalPurpose3 != 0) { return; }
        if (playerBodyHeight == 45 && playerGrounded) { playerVerticalSpeed = 7; }
        else { playerPostureDelta = 6; }
    }

    void GameContext::RequestPlayerCrouch()
    {
        playerPostureDelta = -6;
        if (playerVerticalSpeed > 0) { playerVerticalSpeed = 0; }
    }

    void GameContext::UpdateSubmarineNavigationHint(RawGameObject& object)
    {
        if (!level) { throw std::logic_error("Submarine guide requires loaded terrain."); }
        if (object.behaviorParameter != 2 || object.itemValue < 0 ||
            static_cast<std::size_t>(object.itemValue) >= std::size(SubmarineRoute) ||
            (object.itemValue == 0 && object.generalPurpose1 != 0))
        {
            throw std::invalid_argument("Submarine guide has invalid route progress.");
        }
        object.blendWeightOrSpriteOpacity = WrapSignedWord(
            (object.blendWeightOrSpriteOpacity + 4 * tickCount) & 511);
        if (tickCount == 0 || controlledVehicleSlot < 2 || controlledVehicleSlot >= worldObjects.size()) { return; }
        const auto& submarine = worldObjects[controlledVehicleSlot];
        if (submarine.health <= 0 || submarine.behavior != BehaviorType::Submarine) { return; }
        if (object.generalPurpose1 == 0)
        {
            const auto& point = SubmarineRoute[object.itemValue];
            const auto dx = static_cast<double>(submarine.posX) - object.posX;
            const auto dz = static_cast<double>(submarine.posZ) - object.posZ;
            if (dx * dx + dz * dz > point.reach * point.reach ||
                std::abs(static_cast<int>(submarine.posY) + 45 - object.posY) > 90) { return; }
            if (static_cast<std::size_t>(object.itemValue + 1) == std::size(SubmarineRoute))
            {
                SetObjectHealth(object, 0);
                return;
            }
            ++object.itemValue;
            object.generalPurpose1 = 1;
        }
        const auto start = MakeSubmarineNavigationHint(object.itemValue - 1, *level, floorRepeatHeight);
        const auto target = MakeSubmarineNavigationHint(object.itemValue, *level, floorRepeatHeight);
        const auto dx = static_cast<double>(target.posX) - start.posX;
        const auto dy = static_cast<double>(target.posY) - start.posY;
        const auto dz = static_cast<double>(target.posZ) - start.posZ;
        const auto duration = static_cast<int>(std::ceil(std::sqrt(dx * dx + dy * dy + dz * dz) / 18.0));
        if (duration <= 0 || object.generalPurpose1 > duration)
        {
            throw std::invalid_argument("Submarine guide has invalid leg progress.");
        }
        const auto elapsed = (std::min)(duration, object.generalPurpose1 - 1 + tickCount);
        const auto fraction = static_cast<double>(elapsed) / duration;
        object.posX = static_cast<std::int16_t>(std::lround(start.posX + dx * fraction));
        object.posY = static_cast<std::int16_t>(std::lround(start.posY + dy * fraction));
        object.posZ = static_cast<std::int16_t>(std::lround(start.posZ + dz * fraction));
        object.generalPurpose1 = elapsed == duration ? 0 : static_cast<std::uint16_t>(elapsed + 1);
    }

    void GameContext::UpdateUnderwaterMistParticle(RawGameObject& object)
    {
        if (object.generalPurpose1 > 90) { throw std::invalid_argument("Underwater mist has invalid age."); }
        const auto elapsed = (std::min)(static_cast<int>(tickCount), 90 - object.generalPurpose1);
        const auto age = object.generalPurpose1 + elapsed;
        object.posX = WrapSignedWord(object.posX + object.velocityX * elapsed);
        object.posY = WrapSignedWord(object.posY + object.velocityY * elapsed);
        object.posZ = WrapSignedWord(object.posZ + object.velocityZ * elapsed);
        object.generalPurpose1 = static_cast<std::uint16_t>(age);
        object.blendWeightOrSpriteOpacity = static_cast<std::int16_t>(
            (std::min)({20, age * 20 / 36, (90 - age) * 20 / 24}));
        if (age == 90) { SetObjectHealth(object, 0); }
    }

    void GameContext::UpdateControlledSubmarine(RawGameObject& submarine)
    {
        submarine.collisionRadiusXZ = 62;
        submarine.collisionRadiusY = 50;
        submarine.doorLockOrGroupBitmask = 1;
        PlaySoundEffect(static_cast<SoundEffect>(60), GetSoundVolume(0), -10, 1);
        PlaySoundEffect(static_cast<SoundEffect>(58), GetSoundVolume(0), -11, 1);
        auto heading = WrapSignedWord(512 - playerHeading);
        NormalizeAnglePair(heading, submarine.winY);
        const auto jitter = RandomSigned(static_cast<std::uint16_t>(submarine.velocityY) >> 1);
        const auto floor = GetTerrainFloorHeight(submarine.posX, submarine.posY, submarine.posZ);
        submarine.posY = WrapSignedWord(submarine.posY + SignWord(WrapSignedWord(floor - submarine.posY + jitter)));
        if (submarine.velocityY > 0)
        {
            --submarine.velocityY;
            StopSoundSample(60);
            PlaySoundEffect(static_cast<SoundEffect>(85),
                GetSoundVolume(static_cast<std::int16_t>(Random(100))), -13, 2);
        }
        std::int16_t x = 0, z = 0;
        std::uint16_t obstacle = 0;
        QueryCollisionMapNeighborhood(worldObjects[1].posX, worldObjects[1].posZ, 2, x, z, obstacle, 0x18);
        submarine.posX = WrapSignedWord(submarine.posX + x);
        submarine.posZ = WrapSignedWord(submarine.posZ + z);
        if (x == 0 && z == 0)
        {
            std::int16_t dx, dz, unused;
            GetClampedDirectionDisplacement(dx, unused, submarine.winY, WrapSignedWord(-WrapSignedWord(submarine.generalPurpose1)));
            GetClampedDirectionDisplacement(unused, dz, submarine.winY, WrapSignedWord(submarine.generalPurpose1));
            dz = WrapSignedWord(-dz);
            AddFixedPoint8(submarine.posX, submarine.velocityX, dx);
            AddFixedPoint8(submarine.posZ, submarine.velocityZ, dz);
        }
        else if (submarine.velocityY <= 0)
        {
            submarine.velocityY = 30;
            windX = WrapSignedWord(windX + 3);
        }
        submarine.collisionMask = 3;
        const auto hit = FindCollidingObject(submarine);
        if (hit > 1)
        {
            auto& target = worldObjects.at(hit);
            DamageObject(target, 0);
            if (target.collisionType == CollisionType::LevelEnd)
            {
                submarine.behavior = BehaviorType::None;
                controlledVehicleSlot = 0;
                submarine.collisionMask = 0;
                target.collisionRadiusXZ = 200;
                return;
            }
            if (target.collisionType == CollisionType::PushPlayer)
            {
                windX = WrapSignedWord(windX + target.behaviorParameter);
                target.behaviorParameter = 0;
            }
        }
        submarine.collisionMask = 1;
        if (submarine.modelFrame2 > 3)
        {
            submarine.doorLockOrGroupBitmask = 2;
            submarine.blendWeightOrSpriteOpacity = WrapSignedWord(submarine.blendWeightOrSpriteOpacity + 3);
            if (submarine.blendWeightOrSpriteOpacity > 200)
            {
                submarine.blendWeightOrSpriteOpacity = 0;
                submarine.animFrame = 1;
                submarine.modelFrame2 = 2;
            }
            return;
        }
        const auto turn = GetStepToward(submarine.winY, heading, 1);
        if (turn > 0) { submarine.modelFrame2 = 2; }
        if (turn < 0) { submarine.modelFrame2 = 3; }
        if (submarine.blendWeightOrSpriteOpacity > 0)
        {
            submarine.winY = WrapSignedWord(submarine.winY + turn);
            playerTargetHeading = static_cast<std::int16_t>((playerTargetHeading - turn) & 511);
        }
        submarine.blendWeightOrSpriteOpacity = WrapSignedWord(submarine.blendWeightOrSpriteOpacity +
            GetStepToward(submarine.blendWeightOrSpriteOpacity, 0, 5));
        const auto bubbleX = WrapSignedWord(worldObjects[1].posX + RandomSigned(400));
        const auto bubbleZ = WrapSignedWord(worldObjects[1].posZ + RandomSigned(400));
        const auto bubbles = Random(5);
        const auto canSpawnParticle = [&]
        {
            // Cosmetic particles must not overwrite the fallback slot, which has no regular behavior update.
            return std::any_of(worldObjects.begin() + 2, worldObjects.begin() + 165,
                [](const auto& object) { return object.health == 0; });
        };
        if (Random(40) == 0)
        {
            for (int bubble = 0; bubble <= bubbles; ++bubble)
            {
                if (!canSpawnParticle()) { break; }
                SpawnBubble(bubbleX, WrapSignedWord(GetTerrainFloorHeight(bubbleX, 0, bubbleZ) + 5 * bubble), bubbleZ);
            }
        }
        if (Random(10) == 0 && canSpawnParticle())
        {
            const auto angle = WrapSignedWord(heading + RandomSigned(40));
            const auto distance = static_cast<std::int16_t>(90 + Random(71));
            std::int16_t dx, dz;
            GetClampedDirectionDisplacement(dx, dz, angle, WrapSignedWord(-distance));
            RawGameObject particle{};
            particle.posX = WrapSignedWord(submarine.posX + dx);
            particle.posZ = WrapSignedWord(submarine.posZ + dz);
            std::int16_t correctionX = 0, correctionZ = 0;
            std::uint16_t blocked = 0;
            QueryCollisionMapNeighborhood(particle.posX, particle.posZ, 2, correctionX, correctionZ, blocked, 0x18);
            if (correctionX == 0 && correctionZ == 0 && blocked == 0)
            {
                const auto frame = static_cast<std::uint8_t>(Random(2) + 2);
                particle.behavior = BehaviorType::UnderwaterMistParticle;
                particle.health = 1000;
                particle.modelId = 39;
                particle.modelAnim = 3;
                particle.animFrame = particle.modelFrame2 = frame;
                particle.displayType = DisplayType::VectorBrightness0;
                particle.posY = (std::max)(WrapSignedWord(GetTerrainFloorHeight(particle.posX, 0, particle.posZ) + 20),
                    WrapSignedWord(submarine.posY + playerBodyHeight + Random(81) - 40));
                particle.winX = static_cast<std::int16_t>(Random(512));
                particle.winY = static_cast<std::int16_t>(Random(512));
                ReplaceWorldObject(FindFreeObjectIndex(), particle);
            }
        }
        playerUnderwater = true;
    }

    bool GameContext::UpdateControlledVehicle()
    {
        if (controlledVehicleSlot == 0) { return false; }
        if (controlledVehicleSlot >= worldObjects.size())
        {
            throw std::out_of_range("Controlled vehicle is outside native world-object slots.");
        }
        auto& cart = worldObjects[controlledVehicleSlot];
        if (cart.health <= 0 || (cart.behavior != BehaviorType::Lorry && cart.behavior != BehaviorType::Submarine) ||
            cart.doorLockOrGroupBitmask <= 0)
        {
            controlledVehicleSlot = 0;
            return false;
        }
        if (cart.behavior == BehaviorType::Submarine) { UpdateControlledSubmarine(cart); }
        else if (cart.health == 1000)
        {
            const auto state = cart.doorLockOrGroupBitmask;
            if (state >= 1 && state <= 3)
            {
                const auto oldPosition = WrapSignedWord(cart.posX + cart.posZ);
                if (state == 1)
                {
                    cart.itemValue = cart.blendWeightOrSpriteOpacity == 0 ? 4000 : 1500;
                    cart.collisionType = CollisionType::Lorry;
                    cart.collisionMask = 4;
                }
                cart.generalPurpose1 = static_cast<std::uint16_t>(WrapSignedWord(cart.generalPurpose1) +
                    GetStepToward(WrapSignedWord(cart.generalPurpose1), cart.itemValue, 60));
                std::int16_t dx, dz, unused;
                GetClampedDirectionDisplacement(dx, unused, cart.winY,
                    WrapSignedWord(-WrapSignedWord(cart.generalPurpose1)));
                GetClampedDirectionDisplacement(unused, dz, cart.winY, WrapSignedWord(cart.generalPurpose1));
                // 37E4 adds both fixed-point fractions before consuming their signed high bytes.
                AddFixedPoint8(cart.posX, cart.velocityX, dx);
                AddFixedPoint8(cart.posZ, cart.velocityZ, dz);
                auto floor = GetTerrainFloorHeight(cart.posX, cart.posY, cart.posZ);
                if (cart.winZ != 0) { floor = WrapSignedWord(floor + 30); }
                cart.collisionMask = 32;
                const auto hit = FindCollidingObject(cart);
                cart.collisionMask = 3;
                if (hit > 2)
                {
                    auto& target = worldObjects[hit];
                    if (target.collisionType == CollisionType::PushPlayer)
                    {
                        cart.doorLockOrGroupBitmask = 2;
                        SetObjectHealth(target, 0);
                    }
                    else if (target.collisionType == CollisionType::DamageObj) { DamageObject(target, -1); }
                }
                if (state == 1)
                {
                    if (cart.posY <= floor) { cart.velocityY = 0; cart.posY = floor; }
                    else
                    {
                        cart.velocityY = WrapSignedWord(cart.velocityY - 1);
                        cart.posY = WrapSignedWord(cart.posY + ArithmeticShiftRight(cart.velocityY, 1));
                    }
                    cart.blendWeightOrSpriteOpacity = WrapSignedWord(cart.blendWeightOrSpriteOpacity +
                        GetStepToward(cart.blendWeightOrSpriteOpacity, 0, 10));
                    if (ArithmeticShiftRight(oldPosition, 7) != ArithmeticShiftRight(WrapSignedWord(cart.posX + cart.posZ), 7))
                    {
                        PlaySoundEffect(static_cast<SoundEffect>(68), GetSoundVolumeAt(cart.posX, cart.posZ), cart, 2);
                    }
                }
                else
                {
                    cart.velocityY = WrapSignedWord(cart.velocityY - 1);
                    cart.posY = WrapSignedWord(cart.posY + ArithmeticShiftRight(cart.velocityY, 1));
                    if (cart.posY < floor)
                    {
                        cart.generalPurpose1 = static_cast<std::uint16_t>(cart.itemValue);
                        cart.itemValue = ArithmeticShiftRight(cart.itemValue, 1);
                        cart.posY = floor;
                        cart.velocityY = 0;
                        cart.animFrame = 3;
                        if (cart.doorLockOrGroupBitmask == 2)
                        {
                            PlaySoundEffect(static_cast<SoundEffect>(37), GetSoundVolume(0), cart, 1);
                        }
                        cart.doorLockOrGroupBitmask = 3;
                        if (cart.generalPurpose1 == 0 && cart.winZ == 256)
                        {
                            cart.behavior = BehaviorType::None;
                            cart.collisionType = CollisionType::None;
                            cart.collisionMask = 0;
                        }
                    }
                    cart.winZ = WrapSignedWord(cart.winZ + GetStepToward(cart.winZ, 256, 9));
                }
            }
        }
        auto& player = worldObjects[1];
        player.posX = cart.posX;
        player.posZ = cart.posZ;
        player.posY = WrapSignedWord(cart.posY + playerBodyHeight - player.collisionRadiusY - 2);
        playerLookHeight = WrapSignedWord(playerLookHeight + GetStepToward(playerLookHeight, playerTargetLookHeight, 5));
        return true;
    }

    BasicPlayerMovementResult GameContext::UpdateBasicPlayerMovement(InputHandler& input)
    {
        BasicPlayerMovementResult result;
        auto& player = worldObjects[1];
        if (frameTickCount == 0 || player.health <= 0) { return result; }
        if (playerLife <= 0)
        {
            for (int tick = 0; tick < frameTickCount; ++tick) { UpdatePlayerDeathCamera(); }
            return result;
        }

        // Normal keyboard mode, C603..C679 and C74E..C774; sample once per host tick, not per substep.
        if (input.IsKeyPressed(InputKey::TurnLeftKey)) { playerTurnSpeed = WrapSignedWord(playerTurnSpeed - 7); }
        if (input.IsKeyPressed(InputKey::TurnRightKey)) { playerTurnSpeed = WrapSignedWord(playerTurnSpeed + 7); }
        if (input.IsKeyPressed(InputKey::ForwardKey)) { playerForwardSpeed = WrapSignedWord(playerForwardSpeed + 4); }
        if (input.IsKeyPressed(InputKey::BackwardKey)) { playerForwardSpeed = WrapSignedWord(playerForwardSpeed - 4); }
        if (input.IsKeyPressed(InputKey::StrafeRightKey)) { playerSidewaysSpeed = WrapSignedWord(playerSidewaysSpeed + 4); }
        if (input.IsKeyPressed(InputKey::StrafeLeftKey)) { playerSidewaysSpeed = WrapSignedWord(playerSidewaysSpeed - 4); }
        if (input.IsKeyPressed(InputKey::JumpKey)) { RequestPlayerJump(); }
        if (input.IsKeyPressed(InputKey::CrouchKey)) { RequestPlayerCrouch(); }
        if (input.IsKeyPressed(InputKey::LookDownKey) && playerTargetLookHeight > 50)
        {
            playerTargetLookHeight = WrapSignedWord(playerTargetLookHeight - 10);
        }
        if (input.IsKeyPressed(InputKey::LookUpKey) && playerTargetLookHeight < 170)
        {
            playerTargetLookHeight = WrapSignedWord(playerTargetLookHeight + 10);
        }
        if (input.IsKeyPressed(InputKey::CenterLookKey)) { playerTargetLookHeight = 110; }
        playerForwardSpeed = WrapSignedWord(playerForwardSpeed - SignWord(playerForwardSpeed));
        playerSidewaysSpeed = WrapSignedWord(playerSidewaysSpeed - SignWord(playerSidewaysSpeed));
        playerTurnSpeed = WrapSignedWord(playerTurnSpeed - SignWord(playerTurnSpeed));

        // TODO: Recover mouse controls and other attached-object movement.
        for (int tick = 0; tick < frameTickCount; ++tick)
        {
            if (playerLife <= 0)
            {
                UpdatePlayerDeathCamera();
                continue;
            }
            int limit = playerBodyHeight < 45 && behaviorDispatchEnabled ? 2 : playerSurfaceSpeedLimit;
            if (playerUnderwater) { limit = 3; }
            if (playerForwardSpeed != 0 && playerSidewaysSpeed != 0) { limit = 2 * limit / 3; }
            playerForwardSpeed = static_cast<std::int16_t>(std::clamp<int>(playerForwardSpeed, -limit, limit));
            playerSidewaysSpeed = static_cast<std::int16_t>(std::clamp<int>(playerSidewaysSpeed, -limit, limit));
            playerTurnSpeed = static_cast<std::int16_t>(std::clamp<int>(playerTurnSpeed, -6, 6));
            playerTargetHeading = static_cast<std::int16_t>((playerTargetHeading + playerTurnSpeed) & 511);
            auto target = playerTargetHeading;
            NormalizeAnglePair(target, playerHeading);
            playerHeading = static_cast<std::int16_t>(
                (playerHeading + GetStepToward(playerHeading, target, 6)) & 511);

            std::int16_t directionX;
            std::int16_t negativeDirectionZ;
            GetDirectionDisplacement(directionX, negativeDirectionZ, playerHeading, 100);
            const auto directionZ = WrapSignedWord(-static_cast<int>(negativeDirectionZ));
            if (UpdateCutsceneCamera())
            {
                UpdatePlayerUnderwater();
                ++result.simulatedTicks;
                continue;
            }
            if (UpdateControlledVehicle())
            {
                player.velocityX = directionX;
                player.velocityZ = directionZ;
                RefreshUnderwaterPresentation();
                ++result.simulatedTicks;
                continue;
            }
            const auto signedBob = WrapSignedWord(static_cast<std::int32_t>(
                static_cast<std::uint32_t>(6 * Sine(playerWalkPhase)) >> 16));
            const auto bob = std::abs(static_cast<int>(signedBob));
            auto eyeY = WrapSignedWord(player.posY + player.collisionRadiusY + 2);
            bool bridgeSupported = false;
            bool terrainSlopeEnabled = !DEBUG_noPlayerCollision;
            std::uint8_t footstepEffect = 0;
            if (field_D500)
            {
                const auto previousX = player.posX;
                const auto previousZ = player.posZ;
                int contacts = 0;
                for (std::size_t slot = 2; slot <= 164 && contacts < 50; ++slot)
                {
                    auto& candidate = worldObjects[slot];
                    if (candidate.health <= 999 || (player.collisionMask & candidate.collisionMask) == 0) { continue; }
                    const auto radiusXZ = ArithmeticShiftRight(WrapSignedWord(
                        3 * WrapSignedWord(player.collisionRadiusXZ + candidate.collisionRadiusXZ)), 1);
                    if (!AxisOverlaps(player.posX, candidate.posX, radiusXZ, 0) ||
                        !AxisOverlaps(player.posZ, candidate.posZ, radiusXZ, 0) ||
                        !AxisOverlaps(player.posY, candidate.posY,
                            player.collisionRadiusY, candidate.collisionRadiusY)) { continue; }
                    ++contacts;
                    if (candidate.collisionType == CollisionType::ClimbableLadder && candidate.health == 1000)
                    {
                        terrainSlopeEnabled = false;
                    }
                    if (candidate.collisionType == CollisionType::RechargeElectricity)
                    {
                        HandleDamageObjectContact(candidate);
                        continue;
                    }
                    if (candidate.collisionType == CollisionType::FountainWater &&
                        selectedWeapon == WeaponType::Bucket)
                    {
                        candidate.collisionMask = 0;
                        weaponAmounts[9] = WrapSignedWord(weaponAmounts[9] + 1);
                        continue;
                    }
                    if (candidate.collisionType == CollisionType::PushingEnemy && !DEBUG_noPlayerCollision)
                    {
                        candidate.velocityX = 0;
                        candidate.velocityZ = 0;
                        player.posX = WrapSignedWord(previousX +
                            SignWord(WrapSignedWord(player.posX - candidate.posX)));
                        player.posZ = WrapSignedWord(previousZ +
                            SignWord(WrapSignedWord(player.posZ - candidate.posZ)));
                        continue;
                    }
                    if (!DEBUG_noPlayerCollision &&
                        (candidate.collisionType == CollisionType::PushPlayer ||
                            candidate.collisionType == CollisionType::TriggerDebris))
                    {
                        const auto damageFactor = GetPushContactDamageFactor(candidate);
                        if (damageFactor > 1)
                        {
                            ApplyPlayerLifeDelta(-29491 * static_cast<std::int32_t>(damageFactor));
                        }
                        const auto dx = WrapSignedWord(player.posX - candidate.posX);
                        const auto dz = WrapSignedWord(player.posZ - candidate.posZ);
                        const auto distance = std::max(1.0, std::hypot(dx, dz));
                        const auto separation = WrapSignedWord(radiusXZ + 5);
                        if (distance < separation)
                        {
                            auto pushedX = WrapSignedWord(candidate.posX + static_cast<std::int32_t>(
                                std::nearbyint(dx * separation / distance)));
                            auto pushedZ = WrapSignedWord(candidate.posZ + static_cast<std::int32_t>(
                                std::nearbyint(dz * separation / distance)));
                            bool clear = false;
                            // Bound the native wall-correction loop, as for ordinary movement.
                            for (int attempt = 0; attempt < 16; ++attempt)
                            {
                                std::int16_t correctionX = 0, correctionZ = 0;
                                std::uint16_t center = 0;
                                QueryCollisionMapNeighborhood(pushedX, pushedZ, 2,
                                    correctionX, correctionZ, center, 0x18);
                                if (correctionX == 0 && correctionZ == 0)
                                {
                                    clear = center == 0;
                                    break;
                                }
                                pushedX = WrapSignedWord(pushedX + correctionX);
                                pushedZ = WrapSignedWord(pushedZ + correctionZ);
                            }
                            if (clear) { player.posX = pushedX; player.posZ = pushedZ; }
                            else { ++result.blockedTicks; }
                        }
                    }
                    if (candidate.collisionType != CollisionType::WalkablePlanks ||
                        candidate.blendWeightOrSpriteOpacity != 0 || eyeY <= candidate.posY) { continue; }
                    eyeY = WrapSignedWord(eyeY + GetStepToward(eyeY,
                        WrapSignedWord(candidate.posY + playerBodyHeight + bob), 4));
                    playerVerticalSpeed = 1;
                    candidate.itemValue = 7;
                    footstepEffect = candidate.soundEffectId;
                    bridgeSupported = true;
                    terrainSlopeEnabled = false;
                }
            }
            playerBodyHeight = WrapSignedWord(playerBodyHeight + GetStepToward(playerBodyHeight,
                WrapSignedWord(playerBodyHeight + playerPostureDelta), 3));
            if (player.itemValue == 0 && field_D500)
            {
                if (playerBodyHeight < 28) { playerBodyHeight = 28; playerPostureDelta = 0; }
                if (playerBodyHeight > 45) { playerBodyHeight = 45; playerPostureDelta = 0; }
            }
            // D6FA..D745 samples ahead using arithmetic shifts, including negative directions.
            const auto shift3 = [](std::int16_t value)
            {
                return value < 0 ? -((-static_cast<int>(value) + 7) / 8) : value / 8;
            };
            const auto room = GetRoomHeight(WrapSignedWord(player.posX + shift3(directionX)),
                WrapSignedWord(player.posZ + shift3(directionZ)));
            // Keep physical speed separate from the host's view-vector Y.
            playerVerticalSpeed = playerLadderMovement ?
                SignWord(WrapSignedWord(playerVerticalSpeed + playerPostureDelta)) :
                WrapSignedWord(playerVerticalSpeed - 1);
            if (room < 96 && playerVerticalSpeed > 0) { playerVerticalSpeed = 0; }
            if (room < 65)
            {
                playerBodyHeight = WrapSignedWord(
                    playerBodyHeight + GetStepToward(playerBodyHeight, 28, 8));
            }
            if (player.blendWeightOrSpriteOpacity > 10) { playerForwardSpeed = SignWord(playerForwardSpeed); }
            if (player.blendWeightOrSpriteOpacity > 0) { --player.blendWeightOrSpriteOpacity; }
            const auto deltaX = WrapSignedWord(directionX * playerForwardSpeed +
                directionZ * playerSidewaysSpeed) / 100;
            const auto deltaZ = WrapSignedWord(directionZ * playerForwardSpeed -
                directionX * playerSidewaysSpeed) / 100;
            auto x = WrapSignedWord(player.posX + deltaX);
            auto z = WrapSignedWord(player.posZ + deltaZ);
            eyeY = WrapSignedWord(eyeY + playerVerticalSpeed);
            const auto contactSlot = FindPlayerCollision();
            if (contactSlot != 0 && worldObjects[contactSlot].collisionType == CollisionType::LiftUp)
            {
                const auto& lift = worldObjects[contactSlot];
                x = WrapSignedWord(player.posX + SignWord(WrapSignedWord(lift.posX - player.posX)));
                z = WrapSignedWord(player.posZ + SignWord(WrapSignedWord(lift.posZ - player.posZ)));
                eyeY = WrapSignedWord(lift.posY + playerBodyHeight + bob);
                playerVerticalSpeed = 1;
                bridgeSupported = true;
                terrainSlopeEnabled = false;
            }
            const auto walkingSpeed = std::abs(static_cast<int>(playerForwardSpeed)) +
                std::abs(static_cast<int>(playerSidewaysSpeed));
            if (!playerUnderwater && walkingSpeed > 1)
            {
                playerWalkPhase = WrapSignedWord(playerWalkPhase + 3 * walkingSpeed);
            }
            bool footstep = playerWalkPhase > 256;
            if (footstep) { playerWalkPhase = WrapSignedWord(playerWalkPhase - 256); }
            const auto aheadFloor = GetTerrainFloorHeight(
                WrapSignedWord(x + directionX), eyeY, WrapSignedWord(z + directionZ));
            std::int16_t slopeX = 0;
            std::int16_t slopeZ = 0;
            const auto currentFloor = QueryTerrainSupport(x, eyeY, z, slopeX, slopeZ);
            const auto slopeDifference = terrainSlopeEnabled ? WrapSignedWord(currentFloor - aheadFloor) : 0;
            if (field_D500 && terrainSlopeEnabled)
            {
                x = WrapSignedWord(x + slopeX);
                z = WrapSignedWord(z + slopeZ);
            }
            playerLookHeight = WrapSignedWord(playerLookHeight + GetStepToward(playerLookHeight,
                WrapSignedWord(playerTargetLookHeight - slopeDifference), 5));
            playerLookHeight = WrapSignedWord(static_cast<std::uint16_t>(playerLookHeight) & 0xfffeu);

            const bool collideWithMap = !DEBUG_noPlayerCollision &&
                objectCollisionsEnabled && field_D500 && playerMapCollisionsEnabled;
            bool resolved = !collideWithMap;
            if (collideWithMap)
            {
                // DD97..DE08 uses step 5, mask 18h and repeated correction. Bound retries for the host.
                // The native loop is unbounded; reject unresolved/symmetric blocking instead of hanging the host.
                for (int attempt = 0; attempt < 16; ++attempt)
                {
                    std::int16_t correctionX = 0;
                    std::int16_t correctionZ = 0;
                    std::uint16_t center = 0;
                    QueryCollisionMapNeighborhood(x, z, 5, correctionX, correctionZ, center, 0x18);
                    if (correctionX == 0 && correctionZ == 0)
                    {
                        resolved = center == 0;
                        break;
                    }
                    x = WrapSignedWord(x + correctionX);
                    z = WrapSignedWord(z + correctionZ);
                    playerForwardSpeed = WrapSignedWord(playerForwardSpeed - SignWord(playerForwardSpeed));
                }
            }
            if (resolved)
            {
                player.posX = x;
                player.posZ = z;
            }
            else
            {
                ++result.blockedTicks;
            }
            const auto supportY = WrapSignedWord(
                GetTerrainFloorHeight(player.posX, eyeY, player.posZ) + playerBodyHeight + bob);
            playerGrounded = bridgeSupported || playerLadderMovement;
            if (supportY > eyeY)
            {
                if (playerVerticalSpeed < -4)
                {
                    footstep = true;
                    playerWalkPhase = 0;
                }
                eyeY = supportY;
                playerVerticalSpeed = 0;
                playerGrounded = true;
            }
            // DE45..DED4: the map byte controls contact; FELD surfaceFlags supplies depth.
            const auto surface = field_D500 ? GetCollisionMapPixelAtWorldXZ(player.posX, player.posZ) : 0;
            static constexpr std::array<std::uint8_t, 8> terrainFootsteps = { 1,10,26,10,26,97,10,105 };
            if (footstepEffect == 0) { footstepEffect = terrainFootsteps[surface & 7]; }
            playerSurfaceSpeedLimit = 5;
            if ((surface & 7) == 4)
            {
                playerSurfaceSpeedLimit = 2;
                if (Random(5) == 0) { footstepEffect = 52; }
            }
            else if ((surface & 7) == 6) { playerSurfaceSpeedLimit = 3; }
            if (surface != 1 && player.generalPurpose3 == 1)
            {
                player.generalPurpose3 = 0;
                RequestPlayerJump();
            }
            playerUnderwater = false;
            if (((surface & 7) == 1 || (surface & 7) == 3) && WrapSignedWord(eyeY - supportY) < 5)
            {
                RequestPlayerCrouch();
                player.generalPurpose3 = 1;
                const auto position = GetHeightPosition(player.posX, player.posZ);
                const auto depth = GetHeightSurfaceDepth(ReadGeometrySample(*level, GeometryPlane::SurfaceFlags, position));
                playerUnderwater = WrapSignedWord(eyeY + depth) < 0;
            }
            if (playerUnderwater)
            {
                footstep = false;
                playerWalkPhase = WrapSignedWord(playerWalkPhase + Random(6) + 2);
            }
            // DEFE..DF68: upper collision-map bits encode ground-contact damage, not terrain type.
            if (behaviorDispatchEnabled && WrapSignedWord(eyeY - supportY) < 5)
            {
                switch (surface >> 6)
                {
                case 1: ApplyPlayerLifeDelta(-2 * 29491); break;
                case 2: ApplyPlayerLifeDelta(-4 * 29491); break;
                case 3: ApplyPlayerLifeDelta(-playerLife); break;
                }
            }
            if (footstep)
            {
                const auto volume = GetSoundVolume(WrapSignedWord(430 + Random(150)));
                PlaySoundEffect(static_cast<SoundEffect>(footstepEffect), volume, -6, 2);
            }
            const auto halfHeight = playerBodyHeight < 0 ?
                -((-static_cast<int>(playerBodyHeight) + 1) / 2) : playerBodyHeight / 2;
            player.collisionRadiusY = WrapSignedWord(halfHeight + 1);
            player.posY = WrapSignedWord(eyeY - player.collisionRadiusY - 2);
            if (playerLife > 0)
            {
                player.velocityX = directionX;
                player.velocityZ = directionZ;
            }
            UpdatePlayerUnderwater();
            ++result.simulatedTicks;
        }
        return result;
    }

    GameTickResult GameContext::TickGameplay(GameTickTiming timing, InputHandler& input)
    {
        if (timing.behaviorTicks < 0 || timing.frameTicks < 0)
        {
            throw std::invalid_argument("Game ticks require nonnegative behavior and frame counts.");
        }
        if (DEBUG_noPlayerCollision) { ApplyPlayerLifeDelta(0); }
        switch (runtimeState)
        {
        case GameRuntimeState::NoLevel: return { GameTickStatus::NoLevel, {}, {} };
        case GameRuntimeState::Loading: return { GameTickStatus::Loading, {}, {} };
        case GameRuntimeState::LoadFailed: return { GameTickStatus::LoadFailed, {}, {} };
        case GameRuntimeState::Ready: break;
        }
        if (paused || menuPage != MenuPage::Gameplay)
        {
            return { GameTickStatus::Paused, {}, {} };
        }
        if (!ownedLevel || level != ownedLevel.get() || collisionMap != ownedLevel->collisionMap.get())
        {
            throw std::logic_error("Host-driven gameplay requires the installed owned level.");
        }
        tickCount = timing.behaviorTicks;
        frameTickCount = timing.frameTicks;
        std::optional<BasicPlayerMovementResult> movement;
        if (basicPlayerMovementEnabled || IsCutscenePlaying()) { movement = UpdateBasicPlayerMovement(input); }
        else
        {
            for (int step = 0; step < frameTickCount && playerLife > 0; ++step) { UpdatePlayerUnderwater(); }
        }
        RefreshUnderwaterPresentation();
        soundListenerX = worldObjects[1].posX;
        soundListenerZ = worldObjects[1].posZ;
        lightingCache.Reset(soundListenerX, soundListenerZ, lightingCache.activeRadius);
        if (controlledVehicleSlot != 0)
        {
            const auto& vehicle = worldObjects.at(controlledVehicleSlot);
            if (vehicle.behavior == BehaviorType::Submarine && vehicle.modelFrame2 <= 3 && vehicle.groupIndexOrLock > 0)
            {
                for (int x = -3; x <= 3; ++x)
                {
                    for (int z = -3; z <= 3; ++z)
                    {
                        lightingCache.contributions[x + 10][z + 10] = WrapSignedWord(
                            (7 - std::abs(x) - std::abs(z)) * vehicle.groupIndexOrLock);
                    }
                }
            }
        }
        field_DC34 = 0;
        const auto loadIdBeforeInteraction = nextLoadRequestId;
        UpdateModelAttachments();
        const auto interaction = UpdatePlayerInteraction(*this, input);
        if (runtimeState != GameRuntimeState::Ready || menuPage != MenuPage::Gameplay ||
            nextLoadRequestId != loadIdBeforeInteraction)
        {
            return { GameTickStatus::LevelEnded, interaction, {}, movement };
        }
        soundListenerX = worldObjects[1].posX;
        soundListenerZ = worldObjects[1].posZ;
        UpdateWeaponSelection();
        const auto results = UpdateObjects(*this);
        if (IsBossFallPlaying()) { return {GameTickStatus::Advanced, interaction, results, movement}; }
        PlayerWeaponResult weapon;
        weapon.animation = UpdateWeaponAnimation(frameTickCount);
        if (input.IsKeyPressed(InputKey::SelectDaggerKey)) { SelectWeapon(WeaponType::Dagger); }
        if (input.IsKeyPressed(InputKey::SelectSwordKey)) { SelectWeapon(WeaponType::Sword); }
        if (input.IsKeyPressed(InputKey::SelectCrossbowKey)) { SelectWeapon(WeaponType::Crossbow); }
        if (input.IsKeyPressed(InputKey::SelectFireballKey)) { SelectWeapon(WeaponType::Fireball); }
        if (input.IsKeyPressed(InputKey::SelectStoneKey)) { SelectWeapon(WeaponType::Stone); }
        if (input.IsKeyPressed(InputKey::SelectPlaceableKey)) { SelectWeapon(WeaponType::TrapOrPole); }
        if (input.IsKeyPressed(InputKey::SelectElectricityKey)) { SelectWeapon(WeaponType::Electricity); }
        if (input.IsKeyPressed(InputKey::SelectShovelKey)) { SelectWeapon(WeaponType::Showel); }
        if (input.IsKeyPressed(InputKey::SelectScytheKey)) { SelectWeapon(WeaponType::Scythe); }
        if (input.IsKeyPressed(InputKey::SelectLentilsKey)) { SelectWeapon(WeaponType::Lentils); }
        if (input.IsKeyPressed(InputKey::SelectBucketKey)) { SelectWeapon(WeaponType::Bucket); }
        if (input.IsKeyPressed(InputKey::AttackKey)) { weapon.attack = AttackWithSelectedWeapon(); }
        levelElapsedTicks = static_cast<std::int32_t>(
            static_cast<std::uint32_t>(levelElapsedTicks) + static_cast<std::uint32_t>(frameTickCount));
        if (DEBUG_noPlayerCollision) { playerHitEffectTicks = 0; }
        return { GameTickStatus::Advanced, interaction, results, movement, weapon };
    }

    std::vector<std::uint8_t> GameContext::LoadFile(std::string_view filename)
    {
        throw std::logic_error("The host must implement LoadFile to read " + std::string(filename));
    }

    void GameContext::LoadLevelGeometry(std::int16_t levelNumber, LevelLoadData& data)
    {
        if (levelNumber <= 0) { throw std::invalid_argument("Geometry loading requires a positive level number."); }
        const auto filename = "LEVEL\\FELD" + std::to_string(levelNumber) + ".256";
        std::vector<std::uint8_t> payload;
        if (pendingSaveGame)
        {
            payload.resize(Level::GeometryStreamSize);
            payload[0] = 49;
            payload[2] = 39;
            std::copy_n(pendingSaveGame->bytes.data() + NativeSaveGame::Geometry, 14000, payload.data() + 4);
        }
        else { payload = LoadFile(filename); }
        auto loadedLevel = std::make_unique<Level>();
        loadedLevel->LoadGeometry(payload.data(), payload.size());
        if (pendingSaveGame)
        {
            loadedLevel->collisionMap = std::make_unique<CollisionMap>();
            auto& map = *loadedLevel->collisionMap;
            map.widthMinusOne = pendingSaveGame->Word(NativeSaveGame::Map);
            map.heightMinusOne = pendingSaveGame->Word(NativeSaveGame::Map + 2);
            const auto count = (static_cast<std::size_t>(map.widthMinusOne) + 1) *
                (static_cast<std::size_t>(map.heightMinusOne) + 1);
            std::copy_n(pendingSaveGame->bytes.data() + NativeSaveGame::Map + 4, count, map.data);
        }
        else { loadedLevel->BuildCollisionMap(); }
        const auto info = pendingSaveGame ? std::vector<std::uint8_t>(
            pendingSaveGame->bytes.begin() + NativeSaveGame::Info,
            pendingSaveGame->bytes.begin() + NativeSaveGame::Info + 124) : LoadFile("LEVEL\\LEVELS.INF");
        constexpr std::size_t recordSize = 124;
        const auto recordOffset = pendingSaveGame ? 0 : static_cast<std::size_t>(levelNumber) * recordSize;
        if (info.size() % recordSize != 0 || info.size() < recordOffset + recordSize)
        {
            throw std::invalid_argument("LEVEL\\LEVELS.INF: expected complete 124-byte records including the requested level.");
        }
        // 0840..086B initializes all four depth words; 1E48:1AF9 reads the paired value bytes.
        for (std::size_t slot = 0; slot < loadedLevel->heightSurfaces.size(); ++slot)
        {
            const auto offset = recordOffset + 108 + 2 * slot;
            loadedLevel->heightSurfaces[slot] = Level::HeightSurface{
                static_cast<std::int16_t>(info[offset + 1] * 10), info[offset] };
        }
        const auto repeatHeight = static_cast<std::int16_t>(
            info[recordOffset + 116] > 0 ? info[recordOffset + 117] * 5 : 0);
        loadedLevel->hasSky = info[recordOffset + 96] != 0;
        std::copy_n(info.data() + recordOffset, recordSize, loadedLevel->nativeInfo.data());
        data.level = std::move(loadedLevel);
        data.floorRepeatHeight = repeatHeight;
        data.ambientSound = info[recordOffset + 100];
        if (info[recordOffset] > 15)
        {
            throw std::invalid_argument("LEVELS.INF has too many texture slots.");
        }
        for (std::size_t i = 0; i < info[recordOffset]; ++i)
        {
            const auto file = info[recordOffset + 4 + 2 * i];
            const auto slot = info[recordOffset + 5 + 2 * i];
            if (slot >= data.level->textureFileIndices.size())
            {
                throw std::invalid_argument("LEVELS.INF has an invalid texture slot.");
            }
            data.level->textureFileIndices[slot] = file;
        }
        if (info[recordOffset + 2] > 15) { throw std::invalid_argument("LEVELS.INF has too many model slots."); }
        for (std::size_t i = 0; i < info[recordOffset + 2]; ++i)
        {
            const auto file = info[recordOffset + 64 + 2 * i];
            const auto slot = info[recordOffset + 65 + 2 * i];
            if (slot >= data.level->modelFileIndices.size())
            {
                throw std::invalid_argument("LEVELS.INF has an invalid model slot.");
            }
            data.level->modelFileIndices[slot] = file;
        }
    }

    void GameContext::LoadLevelObjects(std::int16_t levelNumber, LevelLoadData& data)
    {
        if (levelNumber <= 0) { throw std::invalid_argument("Object loading requires a positive level number."); }
        const auto filename = "LEVEL\\OBJPOS" + std::to_string(levelNumber) + ".DAT";
        const auto payload = pendingSaveGame ? std::vector<std::uint8_t>(
            pendingSaveGame->bytes.begin() + NativeSaveGame::Player + 54,
            pendingSaveGame->bytes.begin() + NativeSaveGame::Player + 164 * 54) : LoadFile(filename);
        constexpr std::size_t firstSlot = 2;
        constexpr std::size_t lastSlot = 164;
        constexpr auto recordSize = sizeof(RawGameObject);
        if (payload.size() % recordSize != 0 ||
            payload.size() / recordSize > lastSlot - firstSlot + 1)
        {
            throw std::invalid_argument(filename + ": expected at most 163 complete 54-byte object records.");
        }
        // Retain the current OBJPOS record-i -> native-slot-i+2 mapping; native initialization is not fully traced.
        for (std::size_t slot = firstSlot; slot <= lastSlot; ++slot)
        {
            const auto offset = (slot - firstSlot) * recordSize;
            data.objects[slot] = offset < payload.size() ?
                DecodeGameObject(payload.data() + offset, recordSize) : RawGameObject{};
        }
        if (levelNumber == 91 && !pendingSaveGame)
        {
            // The authored crystal-mask tracker retains its parameters but has its behavior disabled.
            auto& mask = data.objects[6];
            if (mask.behavior != BehaviorType::None || mask.itemValue != 6 ||
                mask.groupIndexOrLock != 2 || mask.behaviorParameter != 2)
            {
                throw std::invalid_argument("Crystal-ball scene requires its authored reserved-slot-14 mask tracker.");
            }
            mask.behavior = BehaviorType::TrackFireAnimation;
        }
        if (levelNumber == 32)
        {
            if (!data.level) { throw std::logic_error("Submarine guide requires loaded terrain."); }
            if (!pendingSaveGame)
            {
                auto& hint = data.objects[142];
                if (hint.health != 0) { throw std::logic_error("Submarine hint slot is already occupied."); }
                hint = MakeSubmarineNavigationHint(3, *data.level, data.floorRepeatHeight);
            }
            else
            {
                RawGameObject* legacyHint = nullptr;
                bool movingHintFound = false;
                for (auto& hint : data.objects)
                {
                    if (hint.health <= 0 || hint.behavior != BehaviorType::SubmarineNavigationHint) { continue; }
                    if (hint.behaviorParameter < 2)
                    {
                        if (!legacyHint) { legacyHint = &hint; }
                        else { hint.health = 0; }
                    }
                    else if (hint.behaviorParameter == 2 && !movingHintFound) { movingHintFound = true; }
                    else { throw std::invalid_argument("Savegame has invalid submarine guides."); }
                }
                if (legacyHint && movingHintFound) { legacyHint->health = 0; }
                else if (legacyHint)
                {
                    std::size_t nearest = 0;
                    auto bestDistance = (std::numeric_limits<double>::max)();
                    for (std::size_t index = 0; index < std::size(SubmarineRoute); ++index)
                    {
                        const auto dx = static_cast<double>(SubmarineRoute[index].x) - legacyHint->posX;
                        const auto dz = static_cast<double>(SubmarineRoute[index].z) - legacyHint->posZ;
                        const auto distance = dx * dx + dz * dz;
                        if (distance < bestDistance) { bestDistance = distance; nearest = index; }
                    }
                    *legacyHint = MakeSubmarineNavigationHint(nearest, *data.level, data.floorRepeatHeight);
                }
            }
        }
        if (pendingSaveGame)
        {
            data.objects[1] = DecodeGameObject(pendingSaveGame->bytes.data() + NativeSaveGame::Player, 54);
            data.objects[165] = DecodeGameObject(pendingSaveGame->bytes.data() + NativeSaveGame::Player + 164 * 54, 54);
        }
        if (data.level)
        {
            bool needsShopDescriptions = false;
            for (const auto& object : data.objects)
            {
                if (object.health <= 0) { continue; }
                if (object.behavior == BehaviorType::UnderwaterTextureNoise)
                {
                    for (const int slot : {object.itemValue, WrapSignedWord(object.generalPurpose1)})
                    {
                        if (slot < 1 || slot >= static_cast<int>(data.level->texturePixels.size()) ||
                            data.level->textureFileIndices[slot] == 0)
                        {
                            throw std::invalid_argument("Underwater texture noise references an unavailable level texture.");
                        }
                        if (!data.level->texturePixels[slot].pixels.empty()) { continue; }
                        const auto bytes = LoadFile("GRAFIK\\TUR" +
                            std::to_string(data.level->textureFileIndices[slot]) + ".256");
                        data.level->LoadTexturePixels(slot, bytes.data(), bytes.size());
                    }
                }
                needsShopDescriptions |= object.behavior == BehaviorType::WitchHead;
                if (object.behavior != BehaviorType::TrackFireAnimation &&
                    object.behavior != BehaviorType::WitchMouthAnimation) { continue; }
                const int animation = object.itemValue;
                if (animation < 1 || animation >= static_cast<int>(data.level->trackedTextureFrameCounts.size()) ||
                    object.behaviorParameter == 0)
                {
                    throw std::invalid_argument("Tracked texture requires animation 1..7 and a nonzero period.");
                }
                auto& frames = data.level->trackedTextureFrameCounts[animation];
                if (frames != 0) { continue; }
                const auto bytes = LoadFile("ANIMS\\FACKEL" + std::to_string(animation) + ".AN2");
                if (bytes.size() < 2 || bytes[0] == 0 || bytes[1] == 0 || bytes[0] * bytes[1] > 255)
                {
                    throw std::invalid_argument("Tracked texture requires a valid native animation frame count.");
                }
                frames = static_cast<std::uint16_t>(bytes[0] * bytes[1]);
            }
            if (needsShopDescriptions)
            {
                const auto bytes = LoadFile("LEVEL\\BEZEICH.TXT");
                data.level->LoadObjectDescriptions(bytes.data(), bytes.size());
            }
            for (const auto& object : data.objects)
            {
                if (object.health <= 0) { continue; }
                const RawGameObject* parent = &object;
                if (object.renderPlacementMode == 20 && WrapSignedWord(object.generalPurpose3) > 0 &&
                    object.doorLockOrGroupBitmask > 0)
                {
                    parent = &data.objects.at(object.doorLockOrGroupBitmask);
                    if (parent->health <= 0 || parent->modelId <= 30) { continue; }
                }
                else if (object.behavior != BehaviorType::Dragon &&
                    object.behavior != BehaviorType::DragonDying) { continue; }
                const int slot = parent->modelId - 30;
                if (slot < 0 || slot >= static_cast<int>(data.level->modelAnchors.size()) ||
                    data.level->modelFileIndices[slot] == 0)
                {
                    throw std::invalid_argument("Attached model references an unavailable model slot.");
                }
                if (data.level->modelAnchors[slot]) { continue; }
                const auto model = LoadFile("VEKT\\VEKT" +
                    std::to_string(data.level->modelFileIndices[slot]) + ".3DA");
                auto geometry = std::make_shared<ModelAnchorGeometry>();
                geometry->Load(model.data(), model.size());
                data.level->modelAnchors[slot] = std::move(geometry);
            }
            for (const auto& object : data.objects)
            {
                if (object.health <= 0 || (object.behavior != BehaviorType::TutorialTrigger &&
                    object.collisionType != CollisionType::TriggerTextPrompt)) { continue; }
                const auto slot = object.generalPurpose3;
                if (WrapSignedWord(slot) <= 0) { continue; }
                if (slot >= data.level->textureFileIndices.size() || data.level->textureFileIndices[slot] == 0)
                {
                    throw std::invalid_argument("Text prompt references an unavailable level texture slot.");
                }
                if (!data.level->textureMessages[slot].empty()) { continue; }
                const auto texture = LoadFile("GRAFIK\\TUR" +
                    std::to_string(data.level->textureFileIndices[slot]) + ".256");
                data.level->LoadTextureMessages(slot, texture.data(), texture.size());
            }
        }
    }

    void GameContext::InitializeLevelPlayerSpawn(LevelLoadData& data,
        const std::array<std::int16_t, 3>& direction)
    {
        if (!data.level) { throw std::invalid_argument("Player start selection requires loaded level geometry."); }
        if (pendingSaveGame) { return; }
        std::optional<PlayerCamera> spawn;
        // 1E48:1CC6 scans columns first, retaining the last exact E0+1 match.
        for (std::size_t column = 0; column < Level::Width; ++column)
        {
            for (std::size_t row = 0; row < Level::Height; ++row)
            {
                if (data.level->wallTextures[row][column] == 0xe1)
                {
                    const auto x = static_cast<std::int16_t>(150 + 100 * column);
                    const auto z = static_cast<std::int16_t>(4050 - 100 * row);
                    const auto y = WrapSignedWord(
                        GetTerrainHeight(*data.level, data.floorRepeatHeight, x, 0, z) + 45);
                    spawn = PlayerCamera{ { x, y, z }, direction };
                }
            }
        }
        if (!spawn) { throw std::runtime_error("Level geometry has no normal player start marker (0xE1)."); }
        data.playerSpawn = *spawn;
    }

    void GameContext::LoadLevel(const LevelLoadRequest&)
    {
        throw std::logic_error("The host must implement level loading.");
    }

    MenuPage GameContext::GetMenuPage() const
    {
        return menuPage;
    }

    void GameContext::SetMenuPage(MenuPage page)
    {
        if (page == menuPage) { return; }
        const bool book = page == MenuPage::StoryBook || menuPage == MenuPage::StoryBook ||
            page == MenuPage::CastleIntroduction || menuPage == MenuPage::CastleIntroduction;
        if (QueueScreenChange([this, page] { SetMenuPage(page); }, book ? 0.6 : 0.15,
            UsesMenuBackground(menuPage) && UsesMenuBackground(page)))
        {
            return;
        }
        CommitMenuPage(page);
    }

    void GameContext::CommitMenuPage(MenuPage page)
    {
        if (page == menuPage) { return; }
        const bool alreadyInSettings = menuPage == MenuPage::Settings || menuPage == MenuPage::KeyboardLayout ||
            menuPage == MenuPage::KeyboardSetup || menuPage == MenuPage::DisplayConfirmation;
        if (page == MenuPage::Settings && !alreadyInSettings)
        {
            settingsDraft = settings;
            settingsFocus = 0;
            settingsError.clear();
        }
        if (page == MenuPage::KeyboardSetup)
        {
            pendingKeyboard.fill(0);
            keyboardSetupIndex = 0;
            settingsError.clear();
        }
        menuPage = page;
        RefreshScreenAudio();
        RefreshUnderwaterPresentation();
        applicationPageChanged = true;
        applicationTickAccumulator = 0;
        menuAnimationSeconds = saveCaretSeconds = 0;
        navigationRepeatKey.reset();
        navigationRepeatSeconds = 0;
        if (page == MenuPage::Inventory)
        {
            inventoryFocus = 0;
            inventorySource.reset();
            inventoryPulsePhase = 0;
            inventoryPulseAccumulator = 0;
        }
        else { inventorySource.reset(); }
        if (page == MenuPage::MainMenu || page == MenuPage::AlternateMainMenu)
        {
            mainMenuFocus = CanResumeGame() ? 0 : 1;
            RefreshSaveSlots();
        }
        if (page == MenuPage::ChapterSelection) { chapterFocus = 0; }
        if (page == MenuPage::LoadGame || page == MenuPage::SaveGame)
        {
            saveFocus = 0;
            editingSaveName = false;
            saveName.clear();
            saveError.clear();
            queuedText.clear();
        }
        menuCursorY = GetMenuCursorTargetY();
    }

    bool GameContext::CanResumeGame() const
    {
        return hasActiveGame && !positionalSoundsSuppressed;
    }

    bool GameContext::SelectMainMenuAction(MainMenuAction action)
    {
        if (menuPage != MenuPage::MainMenu && menuPage != MenuPage::AlternateMainMenu)
        {
            throw std::logic_error("Main-menu choices require an active main menu.");
        }
        switch (action)
        {
        case MainMenuAction::Cancel:
            if (positionalSoundsSuppressed) { return false; }
            SetMenuPage(MenuPage::Gameplay);
            break;
        case MainMenuAction::ResumeGame:
            if (!CanResumeGame()) { return false; }
            SetMenuPage(MenuPage::Gameplay);
            break;
        case MainMenuAction::NewGame:
            if (pendingLevelLoad) { return false; }
            SetMenuPage(MenuPage::ChapterSelection);
            break;
        case MainMenuAction::LoadGame: SetMenuPage(MenuPage::LoadGame); break;
        case MainMenuAction::SaveGame:
            if (!CanResumeGame() || IsCutscenePlaying()) { return false; }
            SetMenuPage(MenuPage::SaveGame);
            break;
        case MainMenuAction::Settings: SetMenuPage(MenuPage::Settings); break;
        case MainMenuAction::Configuration: SetMenuPage(MenuPage::Configuration); break;
        case MainMenuAction::Quit: SetMenuPage(MenuPage::Quit); break;
        default: throw std::invalid_argument("Unknown main-menu action.");
        }
        return true;
    }

    bool GameContext::OpenInventory()
    {
        if (menuPage != MenuPage::Gameplay)
        {
            throw std::logic_error("Inventory can only be opened from gameplay.");
        }
        if (positionalSoundsSuppressed || IsCutscenePlaying()) { return false; }
        SetMenuPage(MenuPage::Inventory);
        return true;
    }

    void GameContext::OpenMap()
    {
        if (menuPage != MenuPage::Gameplay || !collisionMap || !level)
        {
            throw std::logic_error("Opening the map requires gameplay with loaded collision geometry.");
        }
        SetMenuPage(MenuPage::Map);
    }

    void GameContext::StartNewGame(std::int16_t chapter)
    {
        if (chapter < 1 || chapter > 3)
        {
            throw std::invalid_argument("A new game requires a part number in 1..3.");
        }
        if (pendingLevelLoad) { throw std::logic_error("A level load is already in progress."); }
        if (QueueScreenChange([this, chapter] { StartNewGame(chapter); }, 0.6)) { return; }
        InitializeNewGame(chapter);
        if (runtimeState == GameRuntimeState::LoadFailed) { throw std::runtime_error(levelLoadError); }
        if (runtimeState != GameRuntimeState::Loading) { hasActiveGame = true; }
        SetMenuPage(storyPages.empty() ? MenuPage::Gameplay : MenuPage::StoryBook);
    }

    void GameContext::RunApplication()
    {
        while (menuPage != MenuPage::Quit)
        {
            RunApplicationStep();
        }
    }

    void GameContext::RunApplicationStep()
    {
        switch (menuPage)
        {
        case MenuPage::Gameplay: menuPage = RunGameplay(); break;
        case MenuPage::MainMenu:
        case MenuPage::AlternateMainMenu:
            SelectMainMenuAction(ShowMainMenu());
            break;
        case MenuPage::Settings: menuPage = ShowSettings(); break;
        case MenuPage::Configuration: menuPage = ShowConfiguration(); break;
        case MenuPage::ChapterSelection:
        {
            const auto chapter = ShowChapterSelection();
            if (chapter) { StartNewGame(*chapter); }
            else { menuPage = MenuPage::MainMenu; }
            break;
        }
        case MenuPage::LoadGame: menuPage = ShowLoadGame(); break;
        case MenuPage::SaveGame:
            // The native dispatcher rechecks this shared gate even when a page is selected directly.
            menuPage = positionalSoundsSuppressed ? MenuPage::MainMenu : ShowSaveGame();
            break;
        case MenuPage::Inventory: menuPage = ShowInventory(); break;
        case MenuPage::ReturnToGameplay: menuPage = MenuPage::Gameplay; break;
        case MenuPage::Presentation20:
            menuPage = ShowUnrecoveredPage(menuPage);
            positionalSoundsSuppressed = true;
            break;
        case MenuPage::CastleIntroduction:
        case MenuPage::Presentation32:
            ShowUnrecoveredPage(menuPage);
            menuPage = MenuPage::Gameplay;
            break;
        case MenuPage::Presentation31:
        case MenuPage::Presentation33:
        case MenuPage::Dialog101:
            ShowUnrecoveredPage(menuPage);
            menuPage = MenuPage::MainMenu;
            break;
        case MenuPage::UnidentifiedPage5:
        case MenuPage::UnidentifiedPage8:
        case MenuPage::UnidentifiedPage9:
        case MenuPage::Map:
        case MenuPage::CodeBook:
        case MenuPage::Presentation22:
        case MenuPage::Presentation23:
        case MenuPage::Presentation25:
        case MenuPage::Dialog100:
            menuPage = ShowUnrecoveredPage(menuPage);
            break;
        case MenuPage::Quit: break;
        default:
        {
            const auto value = static_cast<std::uint16_t>(menuPage);
            if (value >= 1 && value <= 20)
            {
                // Unassigned states in this native range return to gameplay.
                menuPage = MenuPage::Gameplay;
            }
            else if (value >= 200 && value <= 299)
            {
                menuPage = ShowUnrecoveredPage(menuPage);
            }
            else
            {
                // The original dispatcher's default branch requests application shutdown.
                menuPage = MenuPage::Quit;
            }
            break;
        }
        }
    }

    MainMenuAction GameContext::ShowMainMenu()
    {
        throw std::logic_error("Main-menu input and drawing are not implemented.");
    }

    std::optional<std::int16_t> GameContext::ShowChapterSelection()
    {
        throw std::logic_error("Chapter-selection input and drawing are not implemented.");
    }

    MenuPage GameContext::RunGameplay()
    {
        throw std::logic_error("The complete gameplay frame loop is not implemented.");
    }

    MenuPage GameContext::ShowSettings()
    {
        throw std::logic_error("The settings page is not implemented.");
    }

    MenuPage GameContext::ShowConfiguration()
    {
        throw std::logic_error("The configuration page is not implemented.");
    }

    MenuPage GameContext::ShowLoadGame()
    {
        throw std::logic_error("The load-game page and loading are not implemented.");
    }

    MenuPage GameContext::ShowSaveGame()
    {
        throw std::logic_error("The save-game page and saving are not implemented.");
    }

    MenuPage GameContext::ShowInventory()
    {
        throw std::logic_error("The inventory page loop is not implemented.");
    }

    MenuPage GameContext::ShowUnrecoveredPage(MenuPage page)
    {
        throw std::logic_error("Application page " +
            std::to_string(static_cast<std::uint16_t>(page)) + " is not implemented.");
    }

    std::int16_t GameContext::RandomSigned(std::uint16_t radius)
    {
        if (radius > 32767)
        {
            throw std::invalid_argument("Signed random radius must fit a nonnegative signed word.");
        }
        const auto value = static_cast<std::int16_t>(
            static_cast<int>(Random(static_cast<std::uint16_t>(radius * 2u + 1u))) - radius);
        return value == 0 ? static_cast<std::int16_t>(radius) : value;
    }

    std::int16_t GameContext::GetPlayerHeading() const
    {
        return playerHeading;
    }

    void GameContext::TeleportPlayer(std::int16_t destinationId)
    {
        std::array<std::uint16_t, 140> destinations{};
        std::size_t count = 0;
        for (std::uint16_t slot = 2; slot <= 141; ++slot)
        {
            const auto& object = worldObjects[slot];
            if (object.health == 1000 && object.collisionType == CollisionType::Teleporter &&
                object.itemValue == destinationId)
            {
                destinations[count++] = slot;
            }
        }
        if (count == 0) { throw std::runtime_error("Teleporter destination not found: " + std::to_string(destinationId)); }
        auto& player = worldObjects[1];
        auto eyeY = WrapSignedWord(player.posY + player.collisionRadiusY + 2);
        for (std::size_t index = 0; index < count; ++index)
        {
            auto& destination = worldObjects[destinations[index]];
            eyeY = destination.velocityY == 0 ? WrapSignedWord(
                GetTerrainFloorHeight(destination.posX, eyeY, destination.posZ) + playerBodyHeight) : destination.posY;
            player.posX = destination.posX;
            player.posZ = destination.posZ;
            player.posY = WrapSignedWord(eyeY - player.collisionRadiusY - 2);
            if (destination.winY >= 0) { playerTargetHeading = destination.winY; }
            playerHeading = playerTargetHeading;
            std::int16_t negativeZ;
            GetDirectionDisplacement(player.velocityX, negativeZ, playerHeading, 100);
            player.velocityZ = WrapSignedWord(-static_cast<int>(negativeZ));
            if (destination.behaviorParameter != 0) { playerRenderTable = destination.behaviorParameter; }
            playerIndoors = destination.velocityZ > 0;
            destination.generalPurpose3 = 0;
        }
        soundListenerX = player.posX;
        soundListenerZ = player.posZ;
        levelElapsedTicks = 0;
        lightingCache.Reset(soundListenerX, soundListenerZ, lightingCache.activeRadius);
        if (audioHandler && ambientPlaybackActive && rainAmbientActive)
        {
            audioHandler->SetAmbientIndoor(playerIndoors);
        }
    }

    InteractionResult GameContext::HandleTeleporterContact(RawGameObject& object, bool interactionPressed)
    {
        if (object.collisionType != CollisionType::Teleporter)
        {
            throw std::invalid_argument("Teleporter contact requires collision type 120.");
        }
        if (object.health <= 0) { return { InteractionStatus::InactiveObject }; }
        if (!interactionPressed)
        {
            // DBC3: the automatic gate is word 46, not the manual path's word-40 cooldown.
            if (object.doorLockOrGroupBitmask <= 10 || object.groupIndexOrLock != 0)
            {
                return { InteractionStatus::NoEffect };
            }
        }
        else
        {
            if (object.doorLockOrGroupBitmask > 0) { return HandleLockedObjectInteraction(object, *this); }
            if (object.velocityX != 0)
            {
                if (object.soundEffectId != 0)
                {
                    PlaySoundEffect(static_cast<SoundEffect>(object.soundEffectId), GetSoundVolume(0), object, 1);
                }
                object.blendWeightOrSpriteOpacity = WrapSignedWord(
                    object.blendWeightOrSpriteOpacity + object.velocityX * frameTickCount);
                if (object.blendWeightOrSpriteOpacity > 100)
                {
                    object.blendWeightOrSpriteOpacity = 100;
                    object.velocityX = 0;
                }
                return { InteractionStatus::Applied };
            }
            if (WrapSignedWord(object.generalPurpose3) <= 10) { return { InteractionStatus::NoEffect }; }
        }
        TeleportPlayer(WrapSignedWord(object.generalPurpose1));
        return { InteractionStatus::Applied };
    }

    InteractionResult GameContext::HandleCockroachContact(RawGameObject& object)
    {
        if (!behaviorDispatchEnabled) { return { InteractionStatus::NoEffect }; }
        if (AbsoluteWord(playerForwardSpeed) > object.doorLockOrGroupBitmask)
        {
            DamageObject(object, 1);
            return { InteractionStatus::Applied };
        }
        if (object.behaviorParameter == 0) { return { InteractionStatus::NoEffect }; }
        object.velocityX = 0;
        object.velocityZ = 0;
        return HandleDamageObjectContact(object);
    }

    InteractionResult GameContext::HandleDamageObjectContact(const RawGameObject& object)
    {
        if (object.behaviorParameter == 0) { return { InteractionStatus::NoEffect }; }
        ApplyPlayerLifeDelta(-29491 * static_cast<std::int32_t>(object.behaviorParameter));
        playerHitEffectTicks = 8;
        return { InteractionStatus::Applied };
    }

    void GameContext::ApplyLatchedPlayerContactDamage(RawGameObject& object)
    {
        if (object.generalPurpose2 == 0)
        {
            playerHitEffectTicks = 8;
            ApplyPlayerLifeDelta(-29491 * static_cast<std::int32_t>(object.behaviorParameter));
        }
        object.generalPurpose2 = 1;
    }

    InteractionResult GameContext::HandleCrabContact(RawGameObject& object)
    {
        if (!behaviorDispatchEnabled) { return { InteractionStatus::NoEffect }; }
        if (AbsoluteWord(playerForwardSpeed) > 1)
        {
            DamageObject(object, 1);
            return { InteractionStatus::Applied };
        }
        return HandleDamageObjectContact(object);
    }

    void GameContext::ApplyPlayerLifeDelta(std::int32_t delta)
    {
        const auto previousLife = playerLife;
        if (DEBUG_noPlayerCollision)
        {
            playerLife = static_cast<std::int32_t>(playerLifeMaximum) * 65536;
            if (playerDeathDirection)
            {
                auto& player = worldObjects[1];
                player.velocityX = (*playerDeathDirection)[0];
                player.velocityY = (*playerDeathDirection)[1];
                player.velocityZ = (*playerDeathDirection)[2];
                playerDeathDirection.reset();
                positionalSoundsSuppressed = false;
                playerPostureDelta = 0;
                playerBodyHeight = 45;
                playerVerticalSpeed = 0;
            }
            playerHitEffectTicks = 0;
        }
        else if (playerLifeDeltaSuppressed == 0)
        {
            const auto bits = static_cast<std::uint32_t>(playerLife) + static_cast<std::uint32_t>(delta);
            playerLife = bits <= 0x7fffffffu ? static_cast<std::int32_t>(bits) :
                static_cast<std::int32_t>(static_cast<std::int64_t>(bits) - 0x100000000LL);
        }
        if (playerLife >= static_cast<std::int32_t>(playerLifeMaximum) * 65536)
        {
            playerLife = static_cast<std::int32_t>(playerLifeMaximum) * 65536;
        }
        if (playerLife <= 0)
        {
            playerLife = 0;
            if (!positionalSoundsSuppressed)
            {
                playerDeathDirection = std::array<std::int16_t, 3>{
                    worldObjects[1].velocityX, worldObjects[1].velocityY, worldObjects[1].velocityZ};
                playerHitEffectTicks = 1000;
                playerPostureDelta = -1;
                positionalSoundsSuppressed = true;
                worldObjects[1].velocityZ = 400;
            }
        }
        if (playerLife != previousLife) { OnPlayerHealthChanged(previousLife, playerLife); }
    }

    void GameContext::StopAllSoundEffects()
    {
        if (audioHandler) { audioHandler->StopAllSamples(); }
        soundChannelSources.fill(0);
        soundChannelSamples.fill(0);
    }

    void GameContext::StopSoundSample(std::uint8_t sample)
    {
        if (!audioHandler) { return; }
        for (std::size_t channel = 0; channel < soundChannelSamples.size(); ++channel)
        {
            if (soundChannelSamples[channel] != sample) { continue; }
            audioHandler->StopSample(channel);
            soundChannelSamples[channel] = 0;
            soundChannelSources[channel] = 0;
        }
    }

    void GameContext::RefreshUnderwaterPresentation()
    {
        const bool visible = playerUnderwater && runtimeState == GameRuntimeState::Ready &&
            menuPage == MenuPage::Gameplay;
        if (visible != underwaterViewActive)
        {
            underwaterViewActive = visible;
            OnUnderwaterChanged(visible);
        }
        const bool audible = visible && !paused && playerLife > 0 && soundEnabled && audioHandler;
        if (!audible && underwaterPlaybackActive)
        {
            audioHandler->StopUnderwaterPlayback();
            underwaterPlaybackActive = false;
        }
        else if (audible && !underwaterPlaybackActive)
        {
            if (!soundEffectsLoaded) { throw std::logic_error("Underwater audio requires S_TAB.PRB."); }
            const auto& effect = soundEffects[static_cast<std::size_t>(SoundEffect::Underwater) - 1];
            if (effect.sampleCount != 1 || effect.samples[0] == 0 ||
                effect.samples[0] > audioHandler->GetSampleCount())
            {
                throw std::runtime_error("Underwater effect requires one valid looping sample.");
            }
            audioHandler->StartUnderwaterPlayback(effect.samples[0], 255);
            underwaterPlaybackActive = true;
        }
    }

    void GameContext::ResetUnderwater()
    {
        playerUnderwater = underwaterContactActive = false;
        RefreshUnderwaterPresentation();
        const auto previous = playerOxygen;
        playerOxygen = PlayerOxygenMaximum;
        if (previous != playerOxygen) { OnPlayerOxygenChanged(previous, playerOxygen); }
    }

    void GameContext::UpdatePlayerUnderwater()
    {
        if (playerLife <= 0) { RefreshUnderwaterPresentation(); return; }
        if (playerUnderwater && !underwaterContactActive)
        {
            PlaySoundEffect(SoundEffect::WaterEntry, 255, -1, 1);
        }
        underwaterContactActive = playerUnderwater;
        RefreshUnderwaterPresentation();
        const auto previous = playerOxygen;
        if (playerUnderwater && !DEBUG_noPlayerCollision)
        {
            // DFBA: -14625 per controller step; exhausted meter tag 200 forwards delta*200 >> 6.
            playerOxygen = std::max(0, playerOxygen - 14625);
            if (playerOxygen == 0) { ApplyPlayerLifeDelta(-45704); }
            if (Random(static_cast<std::uint16_t>((playerWalkPhase & 127) + 10)) < 2)
            {
                const auto camera = GetPlayerCamera();
                const auto& player = worldObjects[1];
                const auto quarter = [](std::int16_t value)
                { return value >= 0 ? value / 4 : -((-static_cast<int>(value) + 3) / 4); };
                const auto x = WrapSignedWord(camera.position[0] + quarter(player.velocityX) + RandomSigned(10));
                const auto z = WrapSignedWord(camera.position[2] + quarter(player.velocityZ) + RandomSigned(10));
                SpawnBubble(x, WrapSignedWord(camera.position[1] - 20), z);
            }
        }
        else { playerOxygen = PlayerOxygenMaximum; }
        if (previous != playerOxygen) { OnPlayerOxygenChanged(previous, playerOxygen); }
        RefreshUnderwaterPresentation();
    }

    std::uint16_t GameContext::SpawnBubble(std::int16_t x, std::int16_t y, std::int16_t z)
    {
        const auto slot = FindFreeObjectIndex();
        auto& bubble = worldObjects[slot];
        bubble.posX = x;
        bubble.posY = y;
        bubble.posZ = z;
        if (Random(5) == 0)
        {
            PlaySoundEffect(SoundEffect::Bubble, GetSoundVolume(static_cast<std::int16_t>(Random(600))), -7, 1);
        }
        bubble.modelId = 31;
        bubble.animFrame = bubble.modelAnim = 3;
        bubble.health = 200;
        bubble.displayType = DisplayType::VectorNormal;
        bubble.winY = static_cast<std::int16_t>(Random(512));
        bubble.velocityX = RandomSigned(4);
        bubble.velocityY = static_cast<std::int16_t>(190 + Random(200));
        bubble.behavior = BehaviorType::Bubble;
        NotifyObjectCreated(bubble);
        return slot;
    }

    void GameContext::ActivateObjectGroup(std::int16_t group)
    {
        const auto health = WrapSignedWord(group + 1000);
        for (std::size_t slot = 2; slot <= 140; ++slot)
        {
            if (worldObjects[slot].health == health) { DamageObject(worldObjects[slot], 0); }
        }
    }

    InteractionResult GameContext::HandleActivationTriggerContact(RawGameObject& object)
    {
        if (!behaviorDispatchEnabled) { return { InteractionStatus::NoEffect }; }
        const auto health = WrapSignedWord(object.itemValue + 1000);
        if (object.collisionType == CollisionType::DeadBullHead)
        {
            object.collisionType = CollisionType::None;
        }
        else { SetObjectHealth(object, 0); }
        for (std::size_t slot = 2; slot <= 140; ++slot)
        {
            auto& target = worldObjects[slot];
            if (target.health != health) { continue; }
            DamageObject(target, 0);
            SetObjectHealth(target, 1000);
        }
        return { InteractionStatus::Applied };
    }

    void GameContext::ApplyObjectKnockback(RawGameObject& object, std::int16_t amount)
    {
        if (object.health != 1000) { return; }
        amount = std::min<std::int16_t>(amount, 30);
        const auto dx = WrapSignedWord(soundListenerX - object.posX);
        const auto dz = WrapSignedWord(soundListenerZ - object.posZ);
        const auto distance = WrapSignedWord(AbsoluteWord(dx) + AbsoluteWord(dz));
        if (distance == 0) { throw std::runtime_error("Native object knockback would divide by zero."); }
        const auto numeratorX = WrapSignedWord(-static_cast<std::int32_t>(dx) * amount);
        const auto numeratorZ = WrapSignedWord(-static_cast<std::int32_t>(dz) * amount);
        if (distance == -1 && (numeratorX == -32768 || numeratorZ == -32768))
        {
            throw std::overflow_error("Native object knockback would overflow signed-word division.");
        }
        const auto x = numeratorX / distance;
        object.itemValue = WrapSignedWord(numeratorZ / distance);
        std::int16_t correctionX = 0;
        std::int16_t correctionZ = 0;
        std::uint16_t center = 0;
        QueryCollisionMapNeighborhood(WrapSignedWord(object.posX + x),
            WrapSignedWord(object.posZ + object.itemValue), 1, correctionX, correctionZ, center, 0x38);
        if (correctionX == 0 && correctionZ == 0)
        {
            object.posX = WrapSignedWord(object.posX + x);
            object.posZ = WrapSignedWord(object.posZ + object.itemValue);
        }
    }

    void GameContext::SpawnBreakupParticle(const RawGameObject& source, std::int16_t selector,
        std::int16_t radiusX, std::int16_t radiusY, std::int16_t radiusZ)
    {
        auto& particle = worldObjects[FindFreeObjectIndex()];
        if (source.collisionType != CollisionType::Type_22) { return; }
        const auto linkedSlot = source.generalPurpose1;
        particle.health = static_cast<std::int16_t>(Random(50) + 50);
        particle.modelId = 1;
        particle.modelAnim = 5;
        particle.animFrame = static_cast<std::uint8_t>(Random(2) + 1);
        particle.displayType = DisplayType::SpriteTransparent;
        particle.blendWeightOrSpriteOpacity = 10;
        particle.winY = static_cast<std::int16_t>(Random(2));
        particle.spriteScale = 24;
        particle.groupIndexOrLock = 5;
        particle.itemValue = 75;
        particle.generalPurpose1 = 1;
        if (selector == 0)
        {
            particle.posX = WrapSignedWord(source.posX + RandomSigned(static_cast<std::uint16_t>(radiusX)));
            particle.posY = WrapSignedWord(source.posY + RandomSigned(static_cast<std::uint16_t>(radiusY)));
            particle.posZ = WrapSignedWord(source.posZ + RandomSigned(static_cast<std::uint16_t>(radiusZ)));
            std::int16_t x;
            std::int16_t z;
            std::uint16_t center;
            do
            {
                x = 0;
                z = 0;
                center = 0;
                QueryCollisionMapNeighborhood(particle.posX, particle.posZ, 5, x, z, center, 8);
                particle.posX = WrapSignedWord(particle.posX + x);
                particle.posZ = WrapSignedWord(particle.posZ + z);
            } while ((x != 0 || z != 0) && center != 8);
            particle.velocityX = RandomSigned(4);
            particle.velocityY = static_cast<std::int16_t>(Random(6) + 2);
            particle.velocityZ = RandomSigned(4);
            particle.behavior = BehaviorType::BouncingObject;
        }
        else
        {
            if (linkedSlot >= worldObjects.size())
            {
                throw std::out_of_range("Breakup particle references a world-object slot outside 0..165.");
            }
            const auto& linked = worldObjects[linkedSlot];
            const auto radius = static_cast<std::uint16_t>(linked.collisionRadiusXZ);
            const auto offsetX = RandomSigned(radius >> 1);
            const auto x = WrapSignedWord(linked.posX +
                GetStepToward(linked.posX, soundListenerX, radius >> 2) + offsetX);
            const auto halfY = linked.collisionRadiusY >= 0 ? linked.collisionRadiusY / 2 :
                -((-static_cast<int>(linked.collisionRadiusY) + 1) / 2);
            const auto y = WrapSignedWord(linked.posY + RandomSigned(static_cast<std::uint16_t>(halfY)));
            const auto offsetZ = RandomSigned(radius >> 1);
            const auto z = WrapSignedWord(linked.posZ +
                GetStepToward(linked.posZ, soundListenerZ, radius >> 2) + offsetZ);
            InitializeSmokeParticle(particle, x, y, z, linked.collisionRadiusXZ, 1, linked.renderPlacementMode);
        }
        NotifyObjectCreated(particle);
    }

    std::uint16_t GameContext::SpawnEmitterProjectile(const RawGameObject& source)
    {
        if (source.generalPurpose1 != 1 && source.generalPurpose1 != 11 &&
            source.generalPurpose1 != 7 && source.generalPurpose1 != 8 && source.generalPurpose1 != 9)
        {
            throw std::invalid_argument("Unrecovered emitter projectile selector.");
        }
        const auto emitter = source;
        const auto slot = FindFreeOrLowestHealthObjectIndex();
        RawGameObject shot;
        shot.health = 1000;
        shot.collisionMask = 1;
        shot.spriteScale = 35;
        shot.behavior = BehaviorType::FlyingArrow;
        shot.collisionType = CollisionType::FlyingArrow;
        shot.posX = emitter.posX; shot.posY = emitter.posY; shot.posZ = emitter.posZ;
        GetClampedDirectionDisplacement(shot.velocityX, shot.velocityZ,
            emitter.winY & 511, (emitter.generalPurpose1 >= 7 && emitter.generalPurpose1 <= 9) ?
                emitter.behaviorParameter : emitter.doorLockOrGroupBitmask);
        shot.modelAnim = 1;
        shot.displayType = DisplayType::VectorNormal;
        if (emitter.generalPurpose1 == 1)
        {
            shot.modelId = 31;
            shot.animFrame = 2;
            shot.winY = static_cast<std::int16_t>((emitter.winY & 511) + 256);
            shot.behaviorParameter = 140;
            shot.collisionRadiusXZ = 10;
            shot.collisionRadiusY = 8;
        }
        else if (emitter.generalPurpose1 == 8)
        {
            shot.modelId = 1;
            shot.modelAnim = 5;
            shot.animFrame = static_cast<std::uint8_t>(Random(2) + 1);
            shot.displayType = DisplayType::SpriteTransparent;
            shot.velocityY = static_cast<std::int16_t>(Random(6));
            shot.itemValue = 6;
            shot.behaviorParameter = 70;
            shot.collisionRadiusXZ = 55;
            shot.collisionRadiusY = 25;
            shot.spriteScale = static_cast<std::uint8_t>(Random(20) + 40);
            shot.health = static_cast<std::int16_t>(Random(10) + 25);
            shot.renderPlacementMode = 3;
            shot.blendWeightOrSpriteOpacity = 20;
        }
        else if (emitter.generalPurpose1 == 7 || emitter.generalPurpose1 == 9)
        {
            shot.modelId = 1;
            shot.modelAnim = 5;
            shot.animFrame = 2;
            shot.displayType = DisplayType::SpriteTransparent;
            shot.blendWeightOrSpriteOpacity = 20;
            shot.itemValue = 7;
            shot.velocityY = -1;
            shot.behaviorParameter = 25;
            shot.collisionRadiusXZ = 10;
            shot.collisionRadiusY = 10;
            shot.spriteScale = 5;
            shot.winY = static_cast<std::int16_t>(Random(2));
            shot.health = static_cast<std::int16_t>(Random(5) + 22);
            shot.renderPlacementMode = 1;
            if (emitter.generalPurpose1 == 9)
            {
                shot.health -= 8;
                shot.spriteScale = 21;
                shot.collisionRadiusY = 32;
                shot.collisionRadiusXZ = 40;
                shot.renderPlacementMode = 3;
                shot.behaviorParameter = 30;
                std::int16_t x = 0, z = 0;
                std::uint16_t center = 0;
                QueryCollisionMapNeighborhood(shot.posX, shot.posZ, 3, x, z, center, 0x18);
                if (x != 0 || z != 0) { shot.velocityX = shot.velocityZ = 0; }
                if (center != 0) { shot.health = 0; }
            }
        }
        else
        {
            shot.modelId = emitter.modelId;
            shot.animFrame = 1;
            shot.modelFrame2 = 2;
            shot.renderPlacementMode = 1;
            shot.collisionType = CollisionType::FountainWater;
            shot.collisionRadiusXZ = 22;
            shot.collisionRadiusY = 3;
            PlaySoundEffect(static_cast<SoundEffect>(86), GetSoundVolumeAt(shot.posX, shot.posZ), 500, 1);
            shot.generalPurpose1 = static_cast<std::uint16_t>(emitter.velocityY);
            shot.doorLockOrGroupBitmask = emitter.velocityZ;
            shot.itemValue = 11;
            shot.winY = static_cast<std::int16_t>(Random(512));
            shot.generalPurpose3 = static_cast<std::uint16_t>(emitter.velocityX);
        }
        shot.posY = std::max(shot.posY,
            WrapSignedWord(GetTerrainFloorHeight(shot.posX, shot.posY, shot.posZ) + 8));
        ReplaceWorldObject(slot, shot);
        return slot;
    }

    void GameContext::SpawnActivationParticle(std::int16_t x, std::int16_t y, std::int16_t z,
        std::int16_t angle, std::int16_t speed)
    {
        auto& particle = worldObjects[FindFreeOrLowestHealthObjectIndex()];
        particle.health = 100;
        particle.collisionMask = 1;
        particle.spriteScale = 35;
        particle.behavior = BehaviorType::FlyingArrow;
        particle.collisionType = CollisionType::FlyingArrow;
        particle.posX = x;
        particle.posY = y;
        particle.posZ = z;
        GetClampedDirectionDisplacement(particle.velocityX, particle.velocityZ,
            static_cast<std::int16_t>(angle & 511), speed);
        particle.modelId = 1;
        particle.animFrame = static_cast<std::uint8_t>(Random(2) + 1);
        particle.modelAnim = 5;
        particle.displayType = DisplayType::SpriteTransparent;
        particle.velocityY = static_cast<std::int16_t>(Random(6));
        particle.itemValue = 6;
        particle.behaviorParameter = 70;
        particle.collisionRadiusXZ = 55;
        particle.collisionRadiusY = 25;
        particle.spriteScale = static_cast<std::uint8_t>(Random(20) + 40);
        particle.health = static_cast<std::int16_t>(Random(10) + 25);
        particle.renderPlacementMode = 3;
        particle.blendWeightOrSpriteOpacity = 20;
        const auto floor = WrapSignedWord(GetTerrainFloorHeight(x, y, z) + 8);
        if (particle.posY < floor) { particle.posY = floor; }
        NotifyObjectCreated(particle);
    }

    void GameContext::DamageObject(RawGameObject& object, std::int16_t amount)
    {
        const auto volume = GetSoundVolumeAt(object.posX, object.posZ);
        const auto originalStrength = object.groupIndexOrLock;
        const auto play = [&](std::uint8_t effect, std::uint8_t loudness, std::int16_t limit)
        {
            if (effect != 0) { PlaySoundEffect(static_cast<SoundEffect>(effect), loudness, object, limit); }
        };
        if (amount == 0 && object.health > 1000 && object.health < 2000)
        {
            switch (object.collisionType)
            {
            case CollisionType::BurnableOilPuddle:
                if (object.displayType == DisplayType::VectorNormal)
                {
                    object.displayType = DisplayType::LastVectorBurning;
                }
                break;
            case CollisionType::None:
            case CollisionType::RotatingBlades:
            case CollisionType::Ghost:
            case CollisionType::ClimbableLadder:
            case CollisionType::AttachableDamageObject:
            case CollisionType::Key:
            case CollisionType::Medicine:
            case CollisionType::LiftUp:
            case CollisionType::WalkablePlanks:
            case CollisionType::Weapon:
            case CollisionType::PushPlayer:
                object.health = 1000;
                break;
            default: break;
            }
        }
        // Keep the existing skeleton helper's subtraction and fragment ordering in one place.
        if (object.collisionType == CollisionType::Skeleton) { DamageSkeleton(object, amount); return; }
        if (object.groupIndexOrLock > 0)
        {
            object.groupIndexOrLock = WrapSignedWord(object.groupIndexOrLock - amount);
        }
        switch (object.collisionType)
        {
        case CollisionType::CeilingConcreteSlabStake: return;
        case CollisionType::RopeSwitch:
            object.posY = WrapSignedWord(object.posY + amount);
            return;
        case CollisionType::MirrorToGrab:
            if (amount > 100) { object.winX = 128; }
            return;
        case CollisionType::KnightShootsArrow:
            play(object.soundEffectId, volume, 2);
            object.groupIndexOrLock = originalStrength;
            return;
        case CollisionType::VaseToGrab:
            if (amount < 200) { object.groupIndexOrLock = originalStrength; return; }
            if (object.groupIndexOrLock > 0) { return; }
            StopAllSoundEffects();
            play(object.soundEffectId, volume, 2);
            object.collisionType = CollisionType::None;
            object.collisionMask = 0;
            object.behavior = BehaviorType::None;
            if (object.modelFrame2 > 0) { object.animFrame = object.modelFrame2; }
            if (WrapSignedWord(object.generalPurpose3) > 0)
            {
                const auto slot = FindFreeOrLowestHealthObjectIndex();
                ReplaceWorldObject(slot, object);
                object.collisionType = CollisionType::Key;
                object.pickupType = PickupType::Type_4;
                object.collisionMask = 3;
                object.displayType = DisplayType::VectorUnlit;
                object.renderPlacementMode = 5;
                object.modelId = 39;
                object.modelAnim = 1;
                object.animFrame = 1;
                object.itemValue = WrapSignedWord(object.generalPurpose3);
            }
            return;
        case CollisionType::Weapon:
        case CollisionType::Ammo:
            if (amount == -1) { object.collisionMask = 0; object.health = 10; }
            else { object.groupIndexOrLock = originalStrength; }
            return;
        case CollisionType::Type_138:
            object.behavior = static_cast<BehaviorType>(static_cast<std::uint16_t>(object.doorLockOrGroupBitmask));
            object.collisionType = CollisionType::None;
            object.displayType = DisplayType::SpriteTransparent;
            return;
        case CollisionType::Door:
            if (object.doorLockOrGroupBitmask < 1 && amount == 0)
            {
                if (object.blendWeightOrSpriteOpacity < 100)
                {
                    object.generalPurpose2 = 3;
                    if (object.modelFrame2 == 0) { object.displayType = DisplayType::Hidden; }
                    play(object.soundEffectId, volume, 1);
                }
                object.itemValue = WrapSignedWord(object.generalPurpose1);
            }
            return;
        case CollisionType::WallDestruction:
        {
            if (!level || !collisionMap) { throw std::runtime_error("Wall destruction requires level geometry and collision memory."); }
            const auto cell = GetHeightCell(object.posX, object.posZ);
            const auto column = WrapSignedWord(object.posX - 112) / 25;
            const auto row = WrapSignedWord(162 - WrapSignedWord(object.posZ - 38) / 25);
            const auto stride = static_cast<std::size_t>(collisionMap->widthMinusOne) + 1;
            for (int dx = -1; dx <= 2; ++dx)
            {
                for (int dz = -1; dz <= 2; ++dz)
                {
                    const int px = column + dx;
                    const int pz = row + dz;
                    if (px < 0 || pz < 0 || px > collisionMap->widthMinusOne || pz > collisionMap->heightMinusOne) { continue; }
                    const auto index = static_cast<std::size_t>(pz) * stride + px;
                    if (index >= CollisionMap::VARIABLE_SIZE) { throw std::out_of_range("Wall destruction exceeds collision-map storage."); }
                    if ((collisionMap->data[index] & 0x38) == 0x38)
                    {
                        WriteCollisionMapByte(offsetof(CollisionMap, data) + index, 0);
                    }
                }
            }
            SetObjectHealth(object, 0);
            object.posX = WrapSignedWord(object.posX / 100);
            object.posZ = WrapSignedWord(41 - object.posZ / 100);
            level->wallTextures[cell.row][cell.column] = 0;
            ++level->geometryRevision;
            return;
        }
        case CollisionType::WaterRecharge:
        {
            if (!level) { throw std::runtime_error("Water-recharge activation requires level geometry."); }
            const auto cell = GetHeightCell(object.posX, object.posZ);
            object.collisionType = CollisionType::None;
            level->floorObjects[cell.row][cell.column] = static_cast<std::uint8_t>(object.itemValue);
            collisionmapUploadDirty = true;
            ++level->geometryRevision;
            return;
        }
        case CollisionType::PushingEnemy:
            if (object.groupIndexOrLock < 1)
            {
                object.animFrame = 1; object.modelFrame2 = 2; object.modelAnim = 3;
                object.collisionType = CollisionType::None; object.collisionMask = 0;
                object.generalPurpose1 = 1; object.generalPurpose2 = 0;
                object.blendWeightOrSpriteOpacity = 0; object.itemValue = 0;
                object.renderPlacementMode = 3;
                play(12, volume, 2);
            }
            else if (amount > 1)
            {
                play(11, volume, 1);
                ApplyObjectKnockback(object, amount);
            }
            return;
        case CollisionType::SpiderLarge:
        {
            constexpr std::array<std::array<std::uint8_t, 2>, 32> sounds{{ {16,13}, {26,26} }};
            if (object.soundEffectId >= sounds.size()) { throw std::out_of_range("Spider sound-pair index must be in 0..31."); }
            if (object.groupIndexOrLock < 1)
            {
                object.animFrame = 5; object.modelFrame2 = 4;
                object.collisionType = CollisionType::None; object.collisionMask = 0;
                object.velocityY = 10; object.posY = WrapSignedWord(object.posY + object.velocityY);
                object.generalPurpose1 = 1; object.blendWeightOrSpriteOpacity = -100;
                StopAllSoundEffects();
                play(sounds[object.soundEffectId][0], volume, 2);
            }
            else if (amount > 1) { play(sounds[object.soundEffectId][1], volume, 1); }
            return;
        }
        case CollisionType::Harvestman:
            if (object.groupIndexOrLock < 1)
            {
                object.modelFrame2 = 15; object.collisionType = CollisionType::None; object.collisionMask = 0;
                object.generalPurpose1 = 1; object.blendWeightOrSpriteOpacity = 0; object.generalPurpose2 = 0;
            }
            return;
        case CollisionType::Devil:
            if (object.groupIndexOrLock < 1)
            {
                object.modelFrame2 = object.animFrame; object.modelAnim = 1; object.animFrame = 4;
                object.collisionType = CollisionType::None; object.collisionMask = 0;
                object.generalPurpose1 = 1; object.blendWeightOrSpriteOpacity = 100; object.generalPurpose2 = 0;
                play(12, volume, 2);
            }
            else if (amount > 1) { play(11, volume, 1); }
            return;
        case CollisionType::Dragon:
            if (object.groupIndexOrLock < 1 && object.behavior != BehaviorType::DragonDying)
            {
                object.doorLockOrGroupBitmask = 0; object.behavior = BehaviorType::DragonDying;
                object.blendWeightOrSpriteOpacity = 0; object.animFrame = 1; object.modelFrame2 = 2;
                object.modelAnim = 2; object.generalPurpose2 = 0; object.itemValue = 4; object.generalPurpose1 = 250;
            }
            else
            {
                if (originalStrength / 1000 != object.groupIndexOrLock / 1000 && Random(3) == 0)
                {
                    object.itemValue = -130;
                    play(42, GetPositionalSoundVolume(static_cast<std::int16_t>(
                        GetSoundDistanceAt(object.posX, object.posZ) / 2)), 3);
                }
                object.velocityY = 100;
            }
            return;
        case CollisionType::Cockroach:
            if (object.groupIndexOrLock < 1)
            {
                if (amount < 100) { play(object.soundEffectId, volume, 1); }
                if (object.itemValue < 7)
                {
                    object.collisionType = CollisionType::None;
                    if (object.collisionMask != 131) { object.collisionMask = 0; }
                    object.itemValue = 7; object.winX = 0; object.winZ = 0;
                }
                if (object.itemValue == 15) { object.itemValue = 16; object.blendWeightOrSpriteOpacity = -100; }
                if (object.displayType == DisplayType::Hidden) { SetObjectHealth(object, 0); }
            }
            else { play(26, volume, 1); }
            return;
        case CollisionType::Shark:
            if (object.groupIndexOrLock < 1 && object.health == 1000)
            {
                object.modelAnim = 3; object.velocityY = 3; object.health = 2000;
                object.animFrame = 1; object.modelFrame2 = 2; object.itemValue = 200;
            }
            SpawnWaterImpact(object.posX, object.posZ);
            return;
        case CollisionType::Crab:
            if (object.groupIndexOrLock <= 0)
            {
                object.collisionMask = 0; object.behavior = BehaviorType::None;
                object.modelAnim = 2; object.animFrame = 1; object.modelFrame2 = 0;
                play(26, volume, 1);
            }
            return;
        case CollisionType::Switch:
            if (object.itemValue > 0 && object.blendWeightOrSpriteOpacity == 0)
            {
                if (object.health == 1000) { ActivateObjectGroup(object.itemValue); }
                object.groupIndexOrLock = 1; object.generalPurpose2 = 10;
                play(object.soundEffectId, volume, 1);
            }
            return;
        case CollisionType::BatIndoor:
            if (object.groupIndexOrLock < 1)
            {
                object.velocityY = 2; object.collisionType = CollisionType::None;
                object.health = 2000; object.blendWeightOrSpriteOpacity = -100;
            }
            return;
        case CollisionType::RatAndSnake:
            if (object.health == 1000)
            {
                if (object.modelAnim == 1) { play(17, GetSoundVolume(0), 1); }
                else if (object.modelAnim == 2) { play(20, GetSoundVolume(200), 1); }
                object.modelFrame2 = object.animFrame; object.animFrame = 3;
                object.collisionMask = 0; object.collisionType = CollisionType::None; object.health = 1500;
                object.velocityY = 8; object.posY = WrapSignedWord(object.posY + object.velocityY);
                object.blendWeightOrSpriteOpacity = -100;
            }
            return;
        case CollisionType::FlyingArrow:
            if (object.health == 1000) { SetObjectHealth(object, 0); }
            return;
        case CollisionType::Type_22:
            object.posX = WrapSignedWord(object.posX - 2 * object.velocityX);
            object.posZ = WrapSignedWord(object.posZ - 2 * object.velocityZ);
            PlaySoundEffect(static_cast<SoundEffect>(37), volume, 467, 1);
            FlashLight({object.posX, object.posY, object.posZ}, {255,140,30}, 0.02f, 0.3f, 180.f);
            for (int i = 0; i < 9; ++i) { SpawnBreakupParticle(object, amount, 10, 10, 10); }
            SetObjectHealth(object, 0);
            return;
        case CollisionType::DestroyOnCollide:
            object.collisionMask = 0; object.collisionType = CollisionType::None;
            object.animFrame = static_cast<std::uint8_t>(object.animFrame + 1);
            return;
        case CollisionType::DestroyableBarrier:
            if (object.soundEffectId == 0) { play(52, GetSoundVolume(0), 1); }
            object.generalPurpose1 = static_cast<std::uint16_t>(object.generalPurpose1 + object.behaviorParameter * amount);
            if (static_cast<std::int16_t>(object.generalPurpose1 >> 8) >= object.doorLockOrGroupBitmask)
            {
                object.collisionMask = 0; object.generalPurpose1 = 32000;
            }
            return;
        case CollisionType::DiggableGround:
            if (amount == 5)
            {
                if (selectedWeapon == WeaponType::Showel) { weaponAnimationRecoil = 2; }
                play(54, GetSoundVolume(0), 1);
                object.itemValue = WrapSignedWord(object.itemValue + object.behaviorParameter);
            }
            else { object.groupIndexOrLock = originalStrength; }
            return;
        case CollisionType::Dog:
            if (object.groupIndexOrLock < 1)
            {
                play(50, volume, 2);
                object.itemValue = 100; object.modelAnim = 1; object.animFrame = 3; object.modelFrame2 = 4;
                object.blendWeightOrSpriteOpacity = 0; object.generalPurpose2 = 0;
                object.collisionMask = 0; object.collisionType = CollisionType::None;
            }
            else if (object.itemValue == 1) { object.itemValue = -2; }
            return;
        case CollisionType::AnacondaHead:
            if (object.groupIndexOrLock < 1)
            {
                play(48, GetSoundVolume(0), 1);
                object.behavior = BehaviorType::AnacondaHeadDying; SetObjectHealth(object, 2000);
                object.modelAnim = 3; object.animFrame = 3; object.modelFrame2 = 0; object.renderPlacementMode = 1;
            }
            else
            {
                object.generalPurpose1 = 10;
                if (amount > 1) { play(object.soundEffectId, volume, 1); }
            }
            return;
        case CollisionType::AnacondaTail:
            if (object.groupIndexOrLock < 1)
            {
                SetObjectHealth(object, 2000); play(3, volume, 1); object.modelAnim = 3; object.animFrame = 1;
            }
            return;
        case CollisionType::AttachableDamageObject:
        case CollisionType::KrakenHead:
            if (object.groupIndexOrLock < 1 && object.health == 1000)
            {
                if (object.collisionType == CollisionType::AttachableDamageObject)
                {
                    object.modelFrame2 = 5;
                    if (object.doorLockOrGroupBitmask > 0)
                    {
                        const auto slot = static_cast<std::size_t>(object.doorLockOrGroupBitmask);
                        if (slot >= worldObjects.size()) { throw std::out_of_range("Attached damage target is outside 0..165."); }
                        worldObjects[slot].generalPurpose3 = static_cast<std::uint16_t>(worldObjects[slot].generalPurpose3 - object.generalPurpose3);
                    }
                }
                else { object.modelFrame2 = 2; }
                play(16, volume, 1);
                object.collisionMask = 0; object.collisionType = CollisionType::None; object.health = 2000;
                object.blendWeightOrSpriteOpacity = 0; object.behavior = BehaviorType::AttachableDamageObject;
            }
            return;
        case CollisionType::ActivateSpiders:
            if (object.groupIndexOrLock < 1 && object.health == 1000)
            {
                if (amount < 200) { object.groupIndexOrLock = originalStrength; return; }
                for (int i = 1; i <= 20; ++i)
                {
                    const auto x = WrapSignedWord(object.posX + RandomSigned(15));
                    const auto heightOffset = Random(10);
                    const auto y = WrapSignedWord(GetTerrainFloorHeight(object.posX, object.posY, object.posZ) + heightOffset);
                    const auto z = WrapSignedWord(object.posZ + RandomSigned(15));
                    const auto angle = static_cast<std::int16_t>(Random(512));
                    const auto speed = static_cast<std::int16_t>(Random(
                        static_cast<std::uint16_t>(WrapSignedWord(object.doorLockOrGroupBitmask + 1))));
                    SpawnActivationParticle(x, y, z, angle, speed);
                }
                object.health = 35;
                play(object.soundEffectId, GetSoundVolume(0), 1);
            }
            return;
        case CollisionType::DamageObj:
            if (amount == -1)
            {
                object.behavior = BehaviorType::WalkableDrawBridge;
                std::swap(object.animFrame, object.modelFrame2);
                object.blendWeightOrSpriteOpacity = 100; object.velocityZ = 3;
                object.displayType = static_cast<DisplayType>(80); object.collisionMask = 0;
                play(20, GetSoundVolume(0), 1);
                for (int i = -1; i <= 3; ++i)
                {
                    auto& particle = worldObjects[FindFreeObjectIndex()];
                    const auto x = WrapSignedWord(object.posX + RandomSigned(
                        static_cast<std::uint16_t>(object.collisionRadiusXZ)));
                    const auto y = WrapSignedWord(object.posY + i * 3);
                    const auto z = WrapSignedWord(object.posZ + RandomSigned(
                        static_cast<std::uint16_t>(object.collisionRadiusXZ)));
                    InitializeSmokeParticle(particle, x, y, z, object.collisionRadiusXZ, 1, object.renderPlacementMode);
                }
            }
            return;
        default:
            object.groupIndexOrLock = originalStrength;
            return;
        }
    }

    void GameContext::SpawnSkeletonFragment(const RawGameObject& source, std::uint16_t part,
        std::int16_t x, std::int16_t y, std::int16_t z)
    {
        const auto slot = FindFreeObjectIndex();
        // The native allocator can clear the source itself; read it after allocation.
        if (source.collisionType == CollisionType::None) { return; }
        if (source.collisionType != CollisionType::Skeleton)
        {
            throw std::invalid_argument("SpawnSkeletonFragment requires collision type Skeleton.");
        }
        auto& fragment = worldObjects[slot];
        fragment.modelId = source.modelId;
        fragment.modelAnim = static_cast<std::uint8_t>(part);
        fragment.displayType = source.displayType;
        fragment.animFrame = 5;
        fragment.winY = WrapSignedWord(source.winY + part);
        part &= 255;
        fragment.health = 1000;
        fragment.soundEffectId = 6;
        fragment.behavior = BehaviorType::BouncingObject;
        fragment.itemValue = 85;
        fragment.generalPurpose1 = 8;
        fragment.winX = 128;
        fragment.velocityX = RandomSigned(2);
        fragment.velocityZ = RandomSigned(2);
        fragment.velocityY = WrapSignedWord(5 - part);
        if (part == 1 || part == 2) { fragment.itemValue = 40; }
        else if (part == 4 || part == 5) { fragment.modelFrame2 = 35; }
        else if (part == 6)
        {
            fragment.modelId = 39;
            fragment.modelAnim = 2;
            fragment.animFrame = 2;
            fragment.doorLockOrGroupBitmask = 6;
            fragment.spriteScale = 41;
            fragment.collisionMask = 1;
            fragment.winX = 0;
            fragment.itemValue = 2;
            fragment.collisionType = CollisionType::Weapon;
            fragment.displayType = DisplayType::VectorNormal;
            fragment.generalPurpose1 = 0;
            fragment.collisionRadiusXZ = 15;
            fragment.collisionRadiusY = 10;
            fragment.pickupType = PickupType::Type_40;
            fragment.soundEffectId = 39;
        }
        fragment.posX = WrapSignedWord(source.posX + x);
        fragment.posY = WrapSignedWord(source.posY - y);
        fragment.posZ = WrapSignedWord(source.posZ + z);
        NotifyObjectCreated(fragment);
    }

    void GameContext::DamageSkeleton(RawGameObject& object, std::int16_t amount)
    {
        if (object.collisionType != CollisionType::Skeleton)
        {
            throw std::invalid_argument("DamageSkeleton requires collision type Skeleton.");
        }
        const auto volume = GetSoundVolumeAt(object.posX, object.posZ);
        if (object.groupIndexOrLock > 0)
        {
            object.groupIndexOrLock = WrapSignedWord(object.groupIndexOrLock - amount);
        }
        if (object.groupIndexOrLock < 1)
        {
            std::int16_t x;
            std::int16_t z;
            GetClampedDirectionDisplacement(x, z, WrapSignedWord(object.winY - 128), 3);
            SpawnSkeletonFragment(object, 1, 0, -28, 0);
            SpawnSkeletonFragment(object, 2, 0, -12, 0);
            SpawnSkeletonFragment(object, 3, 0, 0, 0);
            SpawnSkeletonFragment(object, 6, WrapSignedWord(x * 4), 5, WrapSignedWord(z * 4));
            SpawnSkeletonFragment(object, 4, x, -8, z);
            SpawnSkeletonFragment(object, 260, WrapSignedWord(-x), -8, WrapSignedWord(-z));
            SpawnSkeletonFragment(object, 4, x, 14, z);
            SpawnSkeletonFragment(object, 260, WrapSignedWord(-x), 14, WrapSignedWord(-z));
            SetObjectHealth(object, 0);
        }
        else if (amount > 1)
        {
            PlaySoundEffect(static_cast<SoundEffect>(11), volume, object, 1);
        }
    }

    void GameContext::SpawnWaterImpact(std::int16_t x, std::int16_t z)
    {
        auto& impact = worldObjects[FindFreeOrLowestHealthObjectIndex()];
        impact.posX = x;
        impact.posZ = z;
        const auto isWater = [this](std::int16_t px, std::int16_t pz)
        {
            const auto material = GetCollisionMapPixelAtWorldXZ(px, pz) & 7;
            return material == 1 || material == 3;
        };
        for (int dx = -1; dx <= 1; ++dx)
        {
            for (int dz = -1; dz <= 1; ++dz)
            {
                if (!isWater(WrapSignedWord(impact.posX + dx * 25), WrapSignedWord(impact.posZ + dz * 25)))
                {
                    impact.posX = WrapSignedWord(impact.posX - dx * 25);
                    impact.posZ = WrapSignedWord(impact.posZ - dz * 25);
                }
            }
        }
        PlaySoundEffect(static_cast<SoundEffect>(43), GetSoundVolumeAt(x, z), -7, 2);
        impact.modelId = 39;
        impact.posY = GetFloorHeight(impact.posX, 0, impact.posZ);
        impact.modelAnim = 4;
        impact.animFrame = 1;
        impact.modelFrame2 = 2;
        impact.health = 1000;
        impact.displayType = DisplayType::VectorNormal;
        impact.winY = static_cast<std::int16_t>(Random(512));
        impact.behavior = BehaviorType::WaterImpact;
        impact.itemValue = 3;
        impact.renderPlacementMode = 3;
        if ((GetCollisionMapPixelAtWorldXZ(impact.posX, impact.posZ) & 7) == 3)
        {
            impact.displayType = DisplayType::VectorLavaTint;
        }
        NotifyObjectCreated(impact);
    }

    std::uint16_t GameContext::SpawnFireParticle(const RawGameObject& source)
    {
        const auto x = source.posX;
        const auto y = WrapSignedWord(source.posY + source.collisionRadiusY);
        const auto z = source.posZ;
        const auto slot = FindFreeObjectIndex();
        // Allocation can clear the source itself after its lifetime reaches zero.
        if (source.collisionType == CollisionType::None) { return 0; }
        if (source.collisionType != CollisionType::DamageObj)
        {
            throw std::logic_error("Only the fire branch of the native fragment factory is implemented.");
        }
        auto& particle = worldObjects[slot];
        particle.modelId = 39;
        particle.modelAnim = 3;
        particle.animFrame = 5;
        particle.modelFrame2 = 2;
        particle.blendWeightOrSpriteOpacity = 100;
        particle.renderPlacementMode = 130;
        particle.velocityY = static_cast<std::int16_t>(Random(500) + 600);
        particle.behavior = BehaviorType::FireParticle;
        particle.generalPurpose1 = Random(4);
        particle.health = static_cast<std::int16_t>(Random(60) + 50);
        particle.displayType = DisplayType::VectorUnlit;
        const auto acceleration = RandomSigned(30) + particle.velocityY / particle.health;
        // Arithmetic right shift rounds negative odd values down, unlike signed division.
        const auto half = acceleration >= 0 ? acceleration / 2 : -((-acceleration + 1) / 2);
        particle.doorLockOrGroupBitmask = static_cast<std::int16_t>(std::clamp(-half, -30, 1));
        particle.posX = x;
        particle.posY = y;
        particle.posZ = z;
        particle.collisionRadiusXZ = 10;
        particle.collisionRadiusY = 10;
        particle.winX = static_cast<std::int16_t>(Random(512));
        particle.winY = static_cast<std::int16_t>(Random(512));
        NotifyObjectCreated(particle);
        return slot;
    }

    void GameContext::InitializeDriftingParticle(RawGameObject& object, std::uint8_t frame,
        std::int16_t x, std::int16_t z)
    {
        const bool active = object.health > 0;
        object.health = 50;
        object.modelId = 39;
        object.modelAnim = 3;
        object.animFrame = frame;
        object.modelFrame2 = 1;
        object.blendWeightOrSpriteOpacity = 100;
        object.displayType = DisplayType::VectorBrightness0;
        object.behavior = BehaviorType::DriftingParticle;
        object.collisionType = CollisionType::None;
        object.velocityY = 1;
        // The old position chooses the drift direction before X/Z are replaced.
        object.velocityX = SignWord(WrapSignedWord(object.posX - x));
        object.velocityZ = SignWord(WrapSignedWord(object.posZ - z));
        object.posX = x;
        object.posZ = z;
        object.winX = static_cast<std::int16_t>(Random(512));
        object.winY = static_cast<std::int16_t>(Random(512));
        if (!active) { NotifyObjectCreated(object); }
    }

    void GameContext::UpdateMeteor(RawGameObject& object)
    {
        object.collisionRadiusY = 200;
        object.posX = WrapSignedWord(object.posX + object.velocityX * tickCount);
        object.posZ = WrapSignedWord(object.posZ + object.velocityZ * tickCount);
        object.posY = WrapSignedWord(object.posY + object.velocityY * tickCount);
        const auto particleSlot = FindFreeObjectIndex();
        RawGameObject particle;
        InitializeSmokeParticle(particle, WrapSignedWord(object.posX - object.velocityX * 10),
            WrapSignedWord(object.posY - object.velocityY * 10),
            WrapSignedWord(object.posZ - object.velocityZ * 10), 20, 2, 130);
        particle.spriteScale = static_cast<std::uint8_t>(Random(80) + 80);
        particle.velocityY = 0;
        ReplaceWorldObject(particleSlot, particle);
        playerTargetLookHeight = 300;
        playerTargetHeading = GetVectorAngle(WrapSignedWord(object.posX - worldObjects[1].posX),
            WrapSignedWord(worldObjects[1].posZ - object.posZ));
        object.soundEffectId = 60;
        std::int16_t floor = -500;
        if (object.posX >= 0 && object.posX <= 5000 && object.posZ >= 0 && object.posZ <= 4000)
        {
            object.soundEffectId = 65;
            floor = GetFloorHeight(object.posX, object.posY, object.posZ);
        }
        PlaySoundEffect(static_cast<SoundEffect>(object.soundEffectId), 255, object, 1);
        if (object.posY < floor)
        {
            object.displayType = DisplayType::Hidden;
            object.behavior = BehaviorType::MeteorImpact;
            object.velocityX = object.velocityY = object.velocityZ = 0;
            playerRenderTable = 16;
            // Replace the DOS render-table-16 flash with the existing renderer-independent light hook.
            FlashLight({object.posX, object.posY, object.posZ}, {255, 220, 180}, 0.f, 0.75f, 1800.f);
            PlaySoundEffect(static_cast<SoundEffect>(32), 255, -1, 1);
            PlaySoundEffect(static_cast<SoundEffect>(25), 255, -2, 1);
        }
        for (int dx = -2; dx <= 2; ++dx)
        {
            for (int dz = -2; dz <= 2; ++dz)
            {
                lightingCache.AddAtWorldXZ(WrapSignedWord(object.posX + dx * 30),
                    WrapSignedWord(object.posZ + dz * 30), static_cast<std::int16_t>(Random(30)));
            }
        }
    }

    void GameContext::InitializeSmokeParticle(RawGameObject& object, std::int16_t x, std::int16_t y,
        std::int16_t z, std::int16_t radiusXZ, std::int16_t riseFactor, std::uint8_t placement)
    {
        const bool active = object.health > 0;
        object.modelId = 1;
        object.modelAnim = 2;
        object.animFrame = 3;
        object.behavior = BehaviorType::SmokeFading;
        object.displayType = DisplayType::SpriteTransparent;
        object.blendWeightOrSpriteOpacity = 10;
        object.winY = static_cast<std::int16_t>(Random(2));
        object.collisionRadiusXZ = radiusXZ;
        object.collisionRadiusY = 5;
        object.velocityZ = 2;
        const auto health = WrapSignedWord(riseFactor * 50 + Random(50));
        if (active && health <= 0) { SetObjectHealth(object, health); }
        else { object.health = health; }
        const auto size = static_cast<std::uint8_t>(Random(
            static_cast<std::uint16_t>(object.collisionRadiusXZ)) + 10);
        object.spriteScale = size;
        object.velocityY = WrapSignedWord(riseFactor * 200 + Random(130));
        object.posX = x;
        object.posY = y;
        object.posZ = z;
        object.renderPlacementMode = placement;
        const auto floor = GetFloorHeight(object.posX, object.posY, object.posZ);
        if (object.posY < floor) { object.posY = floor; }
        if (!active) { NotifyObjectCreated(object); }
    }

    void GameContext::RefreshWeaponInventory()
    {
        if (inventory[1].collisionType == CollisionType::Weapon && inventory[1].health == 1000)
        {
            requestedWeaponHand = 2;
        }
        else if (inventory[0].collisionType == CollisionType::Weapon && inventory[0].health == 1000)
        {
            requestedWeaponHand = 1;
        }
        weaponInventorySlots.fill(0);
        for (std::size_t index = 0; index < inventory.size(); ++index)
        {
            const auto& item = inventory[index];
            if (item.collisionType != CollisionType::Weapon || item.health != 1000 || item.itemValue <= 0)
            {
                continue;
            }
            if (static_cast<std::size_t>(item.itemValue) >= weaponInventorySlots.size())
            {
                throw std::out_of_range("Inventory weapon ID must fit the native 32-entry registry.");
            }
            weaponInventorySlots[static_cast<std::size_t>(item.itemValue)] =
                static_cast<std::uint16_t>(index + 1);
        }
    }

    void GameContext::UpdateWeaponSelection()
    {
        if (positionalSoundsSuppressed) { return; }
        requestedWeaponHand = 0;
        for (int hand = 2; hand >= 1; --hand)
        {
            const auto& item = inventory[static_cast<std::size_t>(hand - 1)];
            if (item.collisionType != CollisionType::Weapon || item.health != 1000) { continue; }
            if (item.itemValue < 0 || static_cast<std::size_t>(item.itemValue) >= weaponAmounts.size())
            {
                throw std::out_of_range("Held weapon ID must fit the native 32-entry amount table.");
            }
            requestedWeaponHand = static_cast<std::uint8_t>(hand);
            break;
        }
        const auto next = requestedWeaponHand == 0 ? WeaponType::None :
            static_cast<WeaponType>(inventory[requestedWeaponHand - 1].itemValue);
        if (requestedWeapon != next)
        {
            weaponAnimationSpeed = -1;
            requestedWeapon = next;
        }
    }

    void GameContext::CommitWeaponSelection()
    {
        const auto index = static_cast<std::size_t>(requestedWeapon);
        if (index >= weaponAmounts.size()) { throw std::out_of_range("Invalid requested weapon ID."); }
        weaponAnimationSpeed = -2;
        selectedWeapon = requestedWeapon;
        weaponSpriteFrame = 0;
        weaponHand = requestedWeaponHand;
        weaponReady = weaponAmounts[index] > 0;
    }

    bool GameContext::SelectWeapon(WeaponType weapon)
    {
        const auto index = static_cast<std::size_t>(weapon);
        if (index >= weaponAmounts.size()) { throw std::out_of_range("Invalid weapon selection ID."); }
        if (weaponAnimationSpeed != 0 || selectedWeapon == weapon ||
            weaponInventorySlots[index] == 0 ||
            (weaponAmounts[index] <= 0 && weapon != WeaponType::Scythe && weapon != WeaponType::Bucket))
        {
            return false;
        }
        const auto slot = weaponInventorySlots[index];
        if (slot > inventory.size()) { throw std::out_of_range("Weapon registry slot must be in 1..14."); }
        SwapInventoryItems(1, slot - 1);
        requestedWeapon = weapon;
        requestedWeaponHand = 2;
        weaponAnimationSpeed = -1;
        return true;
    }

    void GameContext::InitializeWeaponCollider(std::uint16_t slot, std::int16_t reach,
        std::int16_t yOffset, std::uint8_t damage, std::int16_t radiusXZ,
        std::int16_t radiusY, std::int16_t lifetime)
    {
        if (slot == 0) { return; }
        if (slot >= worldObjects.size()) { throw std::out_of_range("Weapon collider slot exceeds 165."); }
        auto& object = worldObjects[slot];
        object.health = lifetime;
        object.collisionRadiusXZ = radiusXZ;
        object.collisionRadiusY = radiusY;
        object.collisionMask = 254;
        object.behaviorParameter = damage;
        object.behavior = BehaviorType::WeaponDamageCollider;
        const auto displacement = [reach](std::int16_t direction)
        {
            const auto result = WrapSignedWord(direction * reach) / 100;
            if (result < -128 || result > 127)
            {
                throw std::overflow_error("Weapon contact displacement overflows native signed-byte division.");
            }
            return result;
        };
        const auto camera = GetPlayerCamera();
        object.posX = WrapSignedWord(camera.position[0] + displacement(worldObjects[1].velocityX));
        const auto look = WrapSignedWord(playerLookHeight - 90);
        const auto pitchOffset = look >= 0 ? look / 4 : (static_cast<int>(look) - 3) / 4;
        object.posY = WrapSignedWord(camera.position[1] + yOffset + pitchOffset);
        object.posZ = WrapSignedWord(camera.position[2] + displacement(worldObjects[1].velocityZ));
        if (debugWeaponColliders)
        {
            object.modelId = 1;
            object.modelAnim = 1;
            object.displayType = DisplayType::SpriteTransparent;
            object.renderPlacementMode = 64;
        }
        NotifyObjectCreated(object);
    }

    WeaponActionStatus GameContext::AttackWithSelectedWeapon()
    {
        if (selectedWeapon == WeaponType::ShopGold || selectedWeapon == WeaponType::Foil)
        {
            return WeaponActionStatus::NoEffect;
        }
        if (weaponAnimationSpeed != 0 || !weaponReady || positionalSoundsSuppressed)
        {
            return WeaponActionStatus::NoEffect;
        }
        if (selectedWeapon > WeaponType::Showel &&
            selectedWeapon != WeaponType::Bucket &&
            selectedWeapon != WeaponType::Lentils && selectedWeapon != WeaponType::Scythe)
        {
            return WeaponActionStatus::UnimplementedWeapon;
        }
        const auto index = static_cast<std::size_t>(selectedWeapon);
        weaponReady = weaponAmounts[index] > 0;
        if (playerUnderwater && selectedWeapon > WeaponType::Dagger) { return WeaponActionStatus::NoEffect; }
        const bool usesHeldItem = selectedWeapon == WeaponType::Fireball ||
            selectedWeapon == WeaponType::Stone || selectedWeapon == WeaponType::TrapOrPole ||
            selectedWeapon == WeaponType::Lentils;
        if (usesHeldItem && (weaponHand == 0 || weaponHand > inventory.size()))
        {
            throw std::out_of_range("This weapon requires an inventory hand in 1..14.");
        }
        if (selectedWeapon == WeaponType::TrapOrPole &&
            inventory[weaponHand - 1].behavior != BehaviorType::BearTrapAmmo &&
            inventory[weaponHand - 1].behavior != BehaviorType::MetalPole &&
            inventory[weaponHand - 1].behavior != BehaviorType::BonesToGrab &&
            inventory[weaponHand - 1].behavior != BehaviorType::ActionObjectToGrab &&
            inventory[weaponHand - 1].behavior != BehaviorType::PortableCoffin)
        {
            return WeaponActionStatus::UnimplementedWeapon;
        }
        if (loadedLevelNumber == 36 && selectedWeapon == WeaponType::TrapOrPole &&
            inventory[weaponHand - 1].behavior == BehaviorType::MetalPole)
        {
            auto placed = inventory[weaponHand - 1];
            const auto camera = GetPlayerCamera();
            placed.posX = camera.position[0];
            placed.posZ = camera.position[2];
            placed.posY = GetTerrainFloorHeight(placed.posX, camera.position[1], placed.posZ);
            const auto target = FindCollidingObject(placed);
            if (target != 33 || worldObjects[target].collisionType != CollisionType::SwitchForMetalPole)
            {
                return WeaponActionStatus::NoEffect;
            }
        }
        if (selectedWeapon == WeaponType::Stone && inventory[weaponHand - 1].modelId < 30)
        {
            GetSpriteBottom(inventory[weaponHand - 1]);
        }
        if (selectedWeapon == WeaponType::Lentils && inventory[weaponHand - 1].modelId < 30)
        {
            auto thrown = inventory[weaponHand - 1];
            thrown.animFrame = 2;
            GetSpriteBottom(thrown);
        }
        if (selectedWeapon == WeaponType::Bucket)
        {
            // Native A8F7 recursively pours the remaining units in the same input event.
            do
            {
                weaponAmounts[9] = WrapSignedWord(weaponAmounts[9] - 1);
                const auto slot = FindFreeOrLowestHealthObjectIndex();
                auto& water = worldObjects[slot];
                PlaySoundEffect(static_cast<SoundEffect>(92), GetSoundVolume(0), 501, 1);
                water.modelId = 33;
                water.modelAnim = 4;
                water.animFrame = 1;
                water.modelFrame2 = 2;
                water.collisionMask = 4;
                water.displayType = DisplayType::VectorNormal;
                water.renderPlacementMode = 1;
                water.health = 1000;
                water.behavior = BehaviorType::WashingWater;
                water.velocityX = static_cast<std::int16_t>(Random(3) + 2);
                water.winY = static_cast<std::int16_t>(Random(512));
                const auto camera = GetPlayerCamera();
                water.posX = WrapSignedWord(RandomSigned(30) + camera.position[0] +
                    ArithmeticShiftRight(worldObjects[1].velocityX, 2));
                water.posZ = WrapSignedWord(RandomSigned(30) + camera.position[2] +
                    ArithmeticShiftRight(worldObjects[1].velocityZ, 2));
                water.posY = WrapSignedWord(GetTerrainFloorHeight(water.posX, 0, water.posZ) - 3);
                NotifyObjectCreated(water);
            } while (weaponAmounts[9] > 0);
            weaponReady = false;
            weaponAnimationSpeed = -3;
            RefreshWeaponInventory();
            return WeaponActionStatus::Applied;
        }
        const auto oldAmount = weaponAmounts[index];
        weaponAmounts[index] = WrapSignedWord(weaponAmounts[index] - 1);
        weaponReady = weaponAmounts[index] > 0;
        const auto slot = FindFreeOrLowestHealthObjectIndex();
        weaponAnimationSpeed = -3;
        if (selectedWeapon == WeaponType::Dagger)
        {
            InitializeWeaponCollider(slot, 40, -12, 8, 18, 8, 10);
        }
        auto& object = worldObjects[slot];
        const auto camera = GetPlayerCamera();
        const auto& player = worldObjects[1];
        if (selectedWeapon == WeaponType::Crossbow)
        {
            PlaySoundEffect(static_cast<SoundEffect>(7), GetSoundVolume(0), object, 1);
            object.displayType = DisplayType::VectorNormal;
            object.groupIndexOrLock = object.doorLockOrGroupBitmask = 1;
            object.collisionType = CollisionType::Ammo;
            object.itemValue = 3;
            object.collisionRadiusXZ = object.collisionRadiusY = 1;
            object.behavior = BehaviorType::CrossbowBolt;
            object.collisionMask = 126;
            object.renderPlacementMode = 1;
            object.modelId = 31; object.animFrame = 2; object.modelAnim = 1;
            object.winY = WrapSignedWord(512 - GetPlayerHeading());
            object.health = 1000;
            object.velocityX = static_cast<std::int16_t>(player.velocityX / 4);
            object.velocityZ = static_cast<std::int16_t>(player.velocityZ / 4);
            object.winX = WrapSignedWord(11 + WrapSignedWord(playerLookHeight - 90) / 2);
            object.posX = camera.position[0];
            object.posY = WrapSignedWord(camera.position[1] - 20);
            object.posZ = camera.position[2];
            for (int step = 1; step <= 6; ++step)
            {
                if ((GetCollisionMapPixelAtWorldXZ(
                    WrapSignedWord(object.posX + ArithmeticShiftRight(WrapSignedWord(step * object.velocityX), 1)),
                    WrapSignedWord(object.posZ + ArithmeticShiftRight(WrapSignedWord(step * object.velocityZ), 1))) & 8) != 0)
                {
                    object.velocityX = object.velocityZ = 0;
                    object.generalPurpose1 = 1;
                }
            }
        }
        else if (selectedWeapon == WeaponType::Fireball)
        {
            inventory[weaponHand - 1].generalPurpose1 = static_cast<std::uint16_t>(weaponAmounts[4]);
            object.displayType = DisplayType::SpriteTransparent;
            object.blendWeightOrSpriteOpacity = 10;
            object.generalPurpose2 = 100;
            object.collisionRadiusXZ = object.collisionRadiusY = 8;
            object.collisionType = CollisionType::Type_22;
            object.behavior = BehaviorType::FireballProjectile;
            object.collisionMask = 126; object.renderPlacementMode = 1;
            object.modelId = 6; object.animFrame = 1; object.modelAnim = 3;
            object.health = 38; object.spriteScale = 45; object.behaviorParameter = 50;
            object.velocityX = static_cast<std::int16_t>(player.velocityX / 4);
            object.velocityZ = static_cast<std::int16_t>(player.velocityZ / 4);
            object.velocityY = static_cast<std::int16_t>(std::max(-4, WrapSignedWord(playerLookHeight - 110) / 7));
            object.posX = camera.position[0]; object.posY = WrapSignedWord(camera.position[1] - 20);
            object.posZ = camera.position[2];
        }
        else if (selectedWeapon == WeaponType::Stone || selectedWeapon == WeaponType::TrapOrPole)
        {
            if (selectedWeapon == WeaponType::TrapOrPole &&
                (GetCollisionMapPixelAtWorldXZ(camera.position[0], camera.position[2]) & 7) == 1)
            {
                weaponAnimationSpeed = 0;
            }
            else
            {
                auto& held = inventory[weaponHand - 1];
                object = held;
                held.health = 0;
                if (selectedWeapon == WeaponType::Stone)
                {
                    for (std::size_t next = 0; next < inventory.size(); ++next)
                    {
                        auto& candidate = inventory[next];
                        if (next != static_cast<std::size_t>(weaponHand - 1) && held.health == 0 &&
                            candidate.health == 1000 && candidate.collisionType == CollisionType::Weapon &&
                            candidate.itemValue == 5)
                        {
                            held = candidate;
                            candidate.health = 0;
                        }
                    }
                    object.winY = playerTargetHeading;
                    object.collisionRadiusXZ = 10;
                    object.behavior = BehaviorType::BouncingObject;
                    object.itemValue = 60; object.groupIndexOrLock = 300;
                    object.pickupType = PickupType::None; object.generalPurpose1 = 6; object.collisionMask = 126;
                    object.soundEffectId = 41;
                    object.velocityX = static_cast<std::int16_t>(player.velocityX / 6);
                    object.velocityZ = static_cast<std::int16_t>(player.velocityZ / 6);
                    object.velocityY = WrapSignedWord(5 + WrapSignedWord(playerLookHeight - 90) / 12);
                    const auto sign = weaponHand == 1 ? 1 : -1;
                    object.posX = WrapSignedWord(camera.position[0] - object.velocityZ * sign);
                    object.posY = WrapSignedWord(camera.position[1] + 10);
                    object.posZ = WrapSignedWord(camera.position[2] + object.velocityX * sign);
                    object.health = 1000;
                }
                else
                {
                    object.posX = camera.position[0]; object.posY = camera.position[1]; object.posZ = camera.position[2];
                    object.winY = WrapSignedWord(-playerTargetHeading);
                    object.velocityY = -10;
                    object.winX = object.winZ = object.blendWeightOrSpriteOpacity = 0;
                    object.generalPurpose1 = 0;
                    if (object.behavior != BehaviorType::ActionObjectToGrab)
                    {
                        object.generalPurpose3 = 0;
                    }
                }
            }
        }
        else if (selectedWeapon == WeaponType::Lentils)
        {
            auto* thrown = &object;
            for (;;)
            {
                *thrown = inventory[weaponHand - 1];
                thrown->blendWeightOrSpriteOpacity = 10;
                thrown->generalPurpose2 = 100;
                thrown->collisionRadiusXZ = 11;
                thrown->collisionRadiusY = 6;
                thrown->behavior = BehaviorType::BouncingObject;
                thrown->itemValue = 50;
                thrown->generalPurpose1 = 7;
                thrown->groupIndexOrLock = 0;
                thrown->renderPlacementMode = 6;
                thrown->pickupType = PickupType::None;
                thrown->animFrame = 2;
                thrown->health = 200;
                const auto angle = WrapSignedWord(GetPlayerHeading() + RandomSigned(20));
                const auto speed = static_cast<std::int16_t>(Random(5) + 4);
                GetClampedDirectionDisplacement(thrown->velocityX, thrown->velocityZ, angle, speed);
                thrown->velocityZ = WrapSignedWord(-thrown->velocityZ);
                thrown->velocityY = static_cast<std::int16_t>(Random(3) + 3);
                thrown->posX = WrapSignedWord(camera.position[0] + RandomSigned(5));
                thrown->posY = WrapSignedWord(camera.position[1] - 20);
                thrown->posZ = WrapSignedWord(camera.position[2] + RandomSigned(5));
                if (weaponAmounts[20] <= 5)
                {
                    thrown->soundEffectId = 101;
                    NotifyObjectCreated(*thrown);
                    break;
                }
                NotifyObjectCreated(*thrown);
                // Native recurses into A8F7; iterate to preserve large counters without stack growth.
                weaponAmounts[20] = WrapSignedWord(weaponAmounts[20] - 1);
                weaponReady = weaponAmounts[20] > 0;
                thrown = &worldObjects[FindFreeOrLowestHealthObjectIndex()];
            }
        }
        else if (selectedWeapon == WeaponType::Electricity && weaponReady)
        {
            weaponAmounts[7] = static_cast<std::int16_t>(std::clamp(
                static_cast<int>(WrapSignedWord(weaponAmounts[7] - 2 * frameTickCount)), 0, 360));
            std::uint16_t targetSlot = 0;
            int best = 21;
            for (std::uint16_t candidate = 2; candidate <= 165; ++candidate)
            {
                const auto& target = worldObjects[candidate];
                if (target.health <= 0 || target.collisionMask == 0 || target.collisionType <= CollisionType::WallDestruction) { continue; }
                const auto score = std::abs(static_cast<int>(WrapSignedWord(GetSoundDistanceAt(target.posX, target.posZ) - 100)));
                if (score < best) { best = score; targetSlot = candidate; }
            }
            if (targetSlot == 0)
            {
                weaponAnimationSpeed = -4;
                weaponElectricityFiring = false;
                weaponElectricitySparking = true;
                weaponAmounts[7] = oldAmount;
            }
            else
            {
                PlaySoundEffect(static_cast<SoundEffect>(45),
                    GetSoundVolume(WrapSignedWord(200 + Random(200))), object, 1);
                weaponElectricitySparking = false;
                weaponElectricityFiring = weaponAmounts[7] > 0;
                object.posX = WrapSignedWord(camera.position[0] + ArithmeticShiftRight(player.velocityX, 1));
                object.posY = WrapSignedWord(camera.position[1] - 24 +
                    ArithmeticShiftRight(WrapSignedWord(playerLookHeight - 90), 2));
                object.posZ = WrapSignedWord(camera.position[2] + ArithmeticShiftRight(player.velocityZ, 1));
                object.displayType = DisplayType::VectorUnlit; object.renderPlacementMode = 1;
                object.modelId = 31; object.modelAnim = 6;
                object.animFrame = static_cast<std::uint8_t>(Random(3) + 1);
                do { object.modelFrame2 = static_cast<std::uint8_t>(Random(3) + 1); }
                while (object.modelFrame2 == object.animFrame);
                object.blendWeightOrSpriteOpacity = -40;
                object.health = WrapSignedWord(frameTickCount + 2);
                auto& target = worldObjects[targetSlot];
                const auto dx = WrapSignedWord(object.posX - target.posX);
                const auto dz = WrapSignedWord(object.posZ - target.posZ);
                const auto squared = WrapSignedWord(WrapSignedWord(dx * dx) + WrapSignedWord(dz * dz));
                if (squared < 0) { throw std::domain_error("Electric beam squared distance overflows the native square-root domain."); }
                object.winY = GetVectorAngle(dx, dz);
                object.winX = GetVectorAngle(WrapSignedWord(target.posY - object.posY),
                    WrapSignedWord(-static_cast<int>(std::lround(std::sqrt(static_cast<double>(squared))))));
                NotifyObjectCreated(object);
                DamageObject(target, WrapSignedWord(frameTickCount + 1));
                auto& impact = worldObjects[FindFreeObjectIndex()];
                impact.posX = target.posX; impact.posY = target.posY; impact.posZ = target.posZ;
                impact.modelId = 1; impact.modelAnim = 2; impact.animFrame = 2;
                impact.displayType = DisplayType::SpriteTorchlight;
                impact.spriteScale = static_cast<std::uint8_t>(Random(30) + 10);
                impact.health = WrapSignedWord(frameTickCount + 1);
                impact.behavior = BehaviorType::LightSource;
                NotifyObjectCreated(impact);
            }
        }
        if (selectedWeapon != WeaponType::Dagger && selectedWeapon != WeaponType::Lentils &&
            selectedWeapon != WeaponType::Electricity)
        {
            NotifyObjectCreated(object);
        }
        // Sword/unarmed input still clears a reclaiming allocation; their contact is delayed.
        RefreshWeaponInventory();
        return WeaponActionStatus::Applied;
    }

    std::int16_t GameContext::GetSpriteBottom(const RawGameObject&) const
    {
        throw std::runtime_error("Sprite projectile physics requires offsetY and imageHeight from the host's sprite assets.");
    }

    WeaponActionStatus GameContext::UpdateWeaponAnimation(std::int16_t ticks)
    {
        if (ticks < 0) { throw std::invalid_argument("Weapon animation ticks must be nonnegative."); }
        if (worldObjects[1].itemValue > 0) { return WeaponActionStatus::NoEffect; }
        weaponElectricityFiring = selectedWeapon == WeaponType::Electricity &&
            weaponAnimationSpeed == -3 && weaponAmounts[7] > 0;
        weaponElectricitySparking = selectedWeapon == WeaponType::Electricity &&
            weaponAnimationSpeed == -4 && weaponAmounts[7] > 0;
        const auto decay = [&]
        {
            if (weaponAnimationSpeed > 0)
            {
                weaponAnimationSpeed = WrapSignedWord(weaponAnimationSpeed +
                    GetStepToward(weaponAnimationSpeed, 0, ticks));
            }
        };
        if (selectedWeapon == WeaponType::ShopGold)
        {
            weaponAnimationSpeed = 100;
            if (selectedWeapon != requestedWeapon) { CommitWeaponSelection(); }
            return WeaponActionStatus::Applied;
        }
        if (selectedWeapon == WeaponType::None)
        {
            if (field_D500)
            {
                weaponSpriteFrame = 1;
                weaponAmounts[0] = 100;
                if (weaponAnimationSpeed == -1 || weaponAnimationSpeed == -2) { weaponAnimationSpeed = 0; }
                else if (weaponAnimationSpeed == -3) { weaponAnimationSpeed = 14; }
                decay();
                if (weaponAnimationSpeed >= 11 && weaponAnimationSpeed <= 20)
                {
                    weaponAnimationPosition = WrapSignedWord(70 - (weaponAnimationSpeed - 11) * 22);
                }
                else if (weaponAnimationSpeed >= 0 && weaponAnimationSpeed <= 10)
                {
                    weaponAnimationPosition = WrapSignedWord(weaponAnimationSpeed * 6 + 10);
                }
                else if (selectedWeapon != requestedWeapon)
                {
                    CommitWeaponSelection();
                    return WeaponActionStatus::Applied;
                }
                if (weaponAnimationSpeed <= 10 && WrapSignedWord(weaponAnimationSpeed + ticks) > 10)
                {
                    InitializeWeaponCollider(FindFreeObjectIndex(), 30, -10, 4, 10, 10, 3);
                }
            }
        }
        else if (selectedWeapon == WeaponType::Dagger)
        {
            weaponSpriteFrame = 1;
            weaponAmounts[1] = 100;
            weaponReady = true;
            const auto phase = weaponAnimationSpeed;
            if (phase == -3) { weaponAnimationSpeed = 40; }
            else if (phase == -1) { weaponAnimationSpeed = 20; }
            else if (phase == -2) { weaponAnimationPosition = 1; weaponAnimationSpeed = 6; }
            else if (phase == 0) { weaponAnimationPosition = 10; }
            else if (phase >= 1 && phase <= 5) { weaponAnimationPosition = WrapSignedWord(10 - phase * 5); }
            else if (phase >= 15 && phase <= 20) { weaponAnimationPosition = WrapSignedWord((phase - 15) * 5); }
            else if (phase >= 21 && phase <= 30) { weaponAnimationSpeed = 0; }
            else if (phase >= 31 && phase <= 40) { weaponAnimationPosition = WrapSignedWord((phase - 31) * 6 + 10); }
            else
            {
                weaponAnimationPosition = 1;
                if (selectedWeapon != requestedWeapon)
                {
                    CommitWeaponSelection();
                    return WeaponActionStatus::Applied;
                }
            }
            decay();
        }
        else if (selectedWeapon == WeaponType::Sword)
        {
            for (int tick = 0; tick < ticks; ++tick)
            {
                weaponAmounts[2] = 100;
                weaponReady = true;
                weaponSpriteFrame = 1;
                switch (weaponAnimationSpeed)
                {
                case 0: weaponAnimationPosition = 20; break;
                case -3: weaponAnimationPosition = 21; weaponAnimationSpeed = 20; break;
                case -2: weaponAnimationPosition = 10; weaponAnimationSpeed = 10; break;
                case -1: weaponAnimationPosition = 0; weaponAnimationSpeed = 1010; break;
                case -4: weaponAnimationPosition = 0; weaponAnimationSpeed = 0; break;
                default:
                    if (weaponAnimationSpeed >= 900 && weaponAnimationSpeed <= 1000 &&
                        selectedWeapon != requestedWeapon)
                    {
                        CommitWeaponSelection();
                        return WeaponActionStatus::Applied;
                    }
                    break;
                }
                if (weaponAnimationSpeed > 0) { --weaponAnimationSpeed; }
                if (weaponAnimationPosition != 20) { weaponAnimationPosition = WrapSignedWord(weaponAnimationPosition + 1); }
                if (weaponAnimationPosition == 32 && weaponReady)
                {
                    PlaySoundEffect(static_cast<SoundEffect>(19), GetSoundVolume(0), -3, 2);
                    InitializeWeaponCollider(FindFreeObjectIndex(), 45, -10, 20, 22, 12, 10);
                    weaponReady = false;
                }
                if (weaponAnimationPosition >= 40)
                {
                    weaponAnimationSpeed = -2;
                    weaponAnimationPosition = 10;
                }
            }
        }
        else if (selectedWeapon == WeaponType::Crossbow)
        {
            const auto phase = weaponAnimationSpeed;
            if (phase == -3) { weaponAnimationSpeed = weaponAmounts[3] > 0 ? 50 : 0; weaponReady = false; }
            else if (phase == -1) { weaponAnimationSpeed = 50; }
            else if (phase == -2)
            {
                weaponAnimationPosition = 0; weaponAnimationSpeed = 20;
                weaponReady = weaponAmounts[3] > 0;
            }
            else if (phase == 0)
            {
                if (!weaponReady && weaponAmounts[3] > 0) { weaponAnimationSpeed = 50; }
                weaponAnimationPosition = 30;
            }
            else if (phase >= 1 && phase <= 10) { weaponAnimationPosition = WrapSignedWord(30 - 3 * phase); }
            else if (phase >= 30 && phase <= 50) { weaponAnimationPosition = WrapSignedWord(3 * (phase - 40)); }
            else if (phase >= 11 && phase <= 29)
            {
                weaponReady = weaponAmounts[3] > 0;
                weaponAnimationPosition = 1;
                if (selectedWeapon != requestedWeapon) { CommitWeaponSelection(); return WeaponActionStatus::Applied; }
            }
            weaponSpriteFrame = weaponReady ? 2 : 1;
            decay();
        }
        else if (selectedWeapon == WeaponType::Fireball || selectedWeapon == WeaponType::Lentils)
        {
            if (weaponHand == 0 || weaponHand > inventory.size())
            {
                throw std::out_of_range("Casting animation requires an inventory hand in 1..14.");
            }
            auto& held = inventory[weaponHand - 1];
            const auto index = static_cast<std::size_t>(selectedWeapon);
            if (held.itemValue == 4) { weaponAmounts[index] = WrapSignedWord(held.generalPurpose1); }
            weaponReady = weaponAmounts[index] > 0 || held.itemValue != static_cast<std::int16_t>(selectedWeapon);
            if (!weaponReady) { held.health = 0; RefreshWeaponInventory(); }
            if (weaponAnimationSpeed == -1) { weaponAnimationSpeed = 220; }
            else if (weaponAnimationSpeed == -2) { weaponAnimationSpeed = 20; }
            else if (weaponAnimationSpeed == -3) { weaponAnimationSpeed = 120; }
            const auto phase = weaponAnimationSpeed;
            weaponSpriteFrame = 1;
            if (phase >= 201 && phase <= 250) { weaponAnimationPosition = WrapSignedWord(3 * (phase - 201)); }
            else if (phase >= 0 && phase <= 20) { weaponAnimationPosition = WrapSignedWord(3 * (20 - phase)); }
            else if (phase >= 150 && phase <= 200)
            {
                if (selectedWeapon != requestedWeapon) { CommitWeaponSelection(); return WeaponActionStatus::Applied; }
                weaponAnimationSpeed = 0;
            }
            else if (phase >= 30 && phase <= 60) { weaponAnimationSpeed = 0; }
            else if ((phase >= 71 && phase <= 80) || (phase >= 91 && phase <= 100)) { weaponSpriteFrame = 2; }
            else if (phase >= 81 && phase <= 90) { weaponSpriteFrame = 3; }
            weaponAmounts[20] = 12;
            if (weaponAnimationSpeed > 0)
            {
                weaponAnimationSpeed = WrapSignedWord(weaponAnimationSpeed +
                    GetStepToward(weaponAnimationSpeed, 0, WrapSignedWord(2 * ticks)));
            }
        }
        else if (selectedWeapon == WeaponType::Stone)
        {
            if (weaponAnimationSpeed < 0) { weaponAnimationSpeed = 20; }
            decay();
            weaponAnimationPosition = weaponHand == 1 ? 1 : 7;
            weaponAmounts[5] = 100;
        }
        else if (selectedWeapon == WeaponType::TrapOrPole)
        {
            const auto phase = weaponAnimationSpeed;
            if (phase == 0)
            {
                if (selectedWeapon != requestedWeapon) { CommitWeaponSelection(); return WeaponActionStatus::Applied; }
            }
            else if (phase == -2) { weaponAnimationSpeed = 20; }
            else if (phase == -3 || phase == -1) { weaponAnimationSpeed = 110; }
            else if (phase >= 50 && phase <= 100) { weaponAnimationSpeed = 0; }
            else { weaponAnimationSpeed = WrapSignedWord(phase + GetStepToward(phase, 0, ticks)); }
            if (weaponAnimationSpeed >= 1 && weaponAnimationSpeed <= 20) { weaponAnimationPosition = weaponAnimationSpeed; }
            else if (weaponAnimationSpeed >= 99 && weaponAnimationSpeed <= 120)
            {
                weaponAnimationPosition = WrapSignedWord(2 * (110 - weaponAnimationSpeed));
            }
            weaponAmounts[6] = 100;
            weaponReady = true;
        }
        else if (selectedWeapon == WeaponType::Electricity || selectedWeapon == WeaponType::Foil)
        {
            weaponSpriteFrame = 1; weaponReady = true; weaponAmounts[23] = 100;
            weaponAnimationPosition = 0;
            if (weaponAnimationSpeed == -4 || weaponAnimationSpeed == -3) { weaponAnimationSpeed = 0; }
            else if (weaponAnimationSpeed == -2) { weaponAnimationSpeed = 200; }
            else if (weaponAnimationSpeed == -1) { weaponAnimationSpeed = 100; }
            const auto phase = weaponAnimationSpeed;
            if (phase >= 85 && phase <= 100) { weaponAnimationPosition = WrapSignedWord(phase - 85); }
            else if (phase >= 2 && phase <= 100)
            {
                if (selectedWeapon != requestedWeapon) { CommitWeaponSelection(); return WeaponActionStatus::Applied; }
            }
            else if (phase >= 185 && phase <= 200) { weaponAnimationPosition = WrapSignedWord(200 - phase); }
            else if (phase >= 102 && phase <= 200) { weaponAnimationSpeed = 0; }
            decay();
            if (weaponAnimationSpeed == 0) { weaponAnimationPosition = 15; }
            if (selectedWeapon == WeaponType::Electricity)
            {
                weaponAmounts[7] = static_cast<std::int16_t>(std::clamp(static_cast<int>(weaponAmounts[7]), 0, 360));
            }
        }
        else if (selectedWeapon == WeaponType::Bucket)
        {
            if (weaponAnimationSpeed >= -4 && weaponAnimationSpeed <= -1) { weaponAnimationSpeed = 30; }
            weaponAnimationSpeed = WrapSignedWord(weaponAnimationSpeed +
                GetStepToward(weaponAnimationSpeed, 0, ticks));
            weaponAmounts[9] = static_cast<std::int16_t>(std::clamp<int>(weaponAmounts[9], 0, 20));
            weaponReady = weaponAmounts[9] > 0;
            weaponSpriteFrame = 1;
            if (selectedWeapon != requestedWeapon) { CommitWeaponSelection(); }
        }
        else if (selectedWeapon == WeaponType::Showel || selectedWeapon == WeaponType::Scythe)
        {
            for (int tick = 0; tick < ticks; ++tick)
            {
                weaponAmounts[8] = 100; weaponReady = true;
                weaponSpriteFrame = weaponAnimationRecoil == 0 ? 1 : 2;
                switch (weaponAnimationSpeed)
                {
                case 0: weaponAnimationPosition = 10; break;
                case -3: weaponAnimationRecoil = 0; weaponAnimationPosition = 11; weaponAnimationSpeed = 30; break;
                case -2: weaponAnimationRecoil = 0; weaponAnimationPosition = 0; weaponAnimationSpeed = 10; break;
                case -1: weaponAnimationRecoil = 0; weaponAnimationPosition = -10; weaponAnimationSpeed = 1010; break;
                default:
                    if (weaponAnimationSpeed >= 900 && weaponAnimationSpeed <= 1000 && selectedWeapon != requestedWeapon)
                    {
                        CommitWeaponSelection(); return WeaponActionStatus::Applied;
                    }
                    break;
                }
                if (weaponAnimationSpeed > 0) { --weaponAnimationSpeed; }
                weaponAnimationPosition = WrapSignedWord(weaponAnimationPosition + 1);
                if (weaponAnimationPosition >= 38) { weaponAnimationSpeed = -2; weaponAnimationPosition = 0; }
                if (weaponAnimationPosition > 30) { weaponAnimationRecoil = 0; }
                if (weaponAnimationPosition == 17 && weaponReady)
                {
                    PlaySoundEffect(static_cast<SoundEffect>(19), GetSoundVolume(500), -3, 2);
                    InitializeWeaponCollider(FindFreeObjectIndex(), 55, -35, 5, 15, 6, 10);
                    weaponReady = false;
                }
            }
        }
        else { return WeaponActionStatus::UnimplementedWeapon; }
        if (weaponAnimationSpeed == 0 &&
            (weaponHand != requestedWeaponHand || selectedWeapon != requestedWeapon))
        {
            CommitWeaponSelection();
        }
        return WeaponActionStatus::Applied;
    }

    std::uint16_t GameContext::FindFreeObjectIndex()
    {
        std::uint16_t slot = 2;
        while (slot < 165 && worldObjects[slot].health != 0) { ++slot; }
        ReplaceWorldObject(slot, {});
        return slot;
    }

    std::uint16_t GameContext::FindFreeOrLowestHealthObjectIndex()
    {
        std::uint16_t lowestSlot = 165;
        std::int16_t lowestHealth = 1000;
        std::uint16_t slot = 2;
        for (; slot <= 164; ++slot)
        {
            const auto health = worldObjects[slot].health;
            if (health < lowestHealth)
            {
                lowestHealth = health;
                lowestSlot = slot;
            }
            if (health == 0) { break; }
        }
        if (slot > 164) { slot = lowestSlot; }
        ReplaceWorldObject(slot, {});
        return slot;
    }

    bool GameContext::HasCeilingAtPlayer() const
    {
        if (!level) { throw std::logic_error("Player ceiling lookup requires a loaded level."); }
        const auto& player = worldObjects[1];
        const auto position = GetHeightPosition(player.posX, player.posZ);
        return ReadGeometrySample(*level, GeometryPlane::CeilingObjects, position) != 0;
    }

    std::uint8_t GameContext::GetCollisionMapPixelAtWorldXZ(std::int16_t x, std::int16_t z) const
    {
        const auto column = static_cast<std::int16_t>(WrapSignedWord(static_cast<std::int32_t>(x) - 112) / 25);
        const auto row = WrapSignedWord(162 - WrapSignedWord(static_cast<std::int32_t>(z) - 38) / 25);
        return GetCollisionMapPixel(column, row);
    }

    std::uint8_t GameContext::GetCollisionMapPixel(std::int16_t column, std::int16_t row) const
    {
        if (!collisionMap)
        {
            throw std::runtime_error("GetCollisionMapPixelAtWorldXZ requires collision-map memory (DS:69C4).");
        }
        if (column < 0 || column > 319 || row < 0 || row > 239)
        {
            return 0;
        }
        const auto& map = *collisionMap;
        const auto stride = static_cast<std::uint16_t>(map.widthMinusOne + 1u);
        const auto address = static_cast<std::uint16_t>(offsetof(CollisionMap, data) + row * stride + column);
        if (address >= sizeof(CollisionMap))
        {
            throw std::out_of_range("Collision-map read is outside the allocated dummy map.");
        }
        // Wrapped offsets can address the header as well as pixel data.
        const auto* bytes = reinterpret_cast<const unsigned char*>(&map);
        return bytes[address];
    }

    void GameContext::QueryCollisionMapNeighborhood(std::int16_t x, std::int16_t z, std::int16_t step,
        std::int16_t& correctionX, std::int16_t& correctionZ, std::uint16_t& center, std::uint8_t mask) const
    {
        const auto column = WrapSignedWord(x - 112) / 25;
        const auto zPixel = WrapSignedWord(z - 38) / 25;
        for (int dx = -1; dx <= 1; ++dx)
        {
            for (int dz = -1; dz <= 1; ++dz)
            {
                const auto sample = GetCollisionMapPixel(WrapSignedWord(column + dx),
                    WrapSignedWord(162 - WrapSignedWord(zPixel + dz))) & mask;
                if (dx == 0 && dz == 0) { center = static_cast<std::uint16_t>(sample); }
                if (sample > 0)
                {
                    correctionX = WrapSignedWord(correctionX - dx * step);
                    correctionZ = WrapSignedWord(correctionZ - dz * step);
                }
            }
        }
        correctionX = WrapSignedWord(SignWord(correctionX) * step);
        correctionZ = WrapSignedWord(SignWord(correctionZ) * step);
    }

    void GameContext::HandleBlockedObject(RawGameObject& object)
    {
        if (discardBlockedObjects)
        {
            SetObjectHealth(object, 0);
            return;
        }
        const auto found = std::find_if(worldObjects.begin(), worldObjects.end(),
            [&object](const RawGameObject& candidate) { return &candidate == &object; });
        if (found == worldObjects.end())
        {
            throw std::invalid_argument("Blocked-object diagnostics require a world-object slot.");
        }
        object.behavior = BehaviorType::None;
        object.blendWeightOrSpriteOpacity = -100;
        object.posY = WrapSignedWord(object.posY + 50);
        const auto diagnostic = "WC-Error Obj " + std::to_string(found - worldObjects.begin());
        Diagnostics::ReportOnce("blocked object", diagnostic);
#ifndef NDEBUG
        PromptUserMessage(diagnostic, 50);
#endif
    }

    void GameContext::WriteCollisionMapByte(std::size_t address, std::uint8_t value)
    {
        if (!collisionMap) { throw std::runtime_error("Collision-map writes require collision-map memory."); }
        if (address >= sizeof(CollisionMap))
        {
            throw std::out_of_range("Collision-map write is outside the allocated map.");
        }
        // Native wrapped writes can also touch the width/height header.
        auto* bytes = reinterpret_cast<unsigned char*>(collisionMap);
        if (bytes[address] != value)
        {
            bytes[address] = value;
            collisionmapUploadDirty = true;
        }
    }

    void GameContext::SetCollisionMapPixelAtWorldXZ(
        std::int16_t x, std::int16_t z, std::uint16_t value)
    {
        if (!collisionMap)
        {
            throw std::runtime_error("SetCollisionMapPixelAtWorldXZ requires collision-map memory (DS:69C4).");
        }
        auto& map = *collisionMap;
        const auto stride = static_cast<std::uint16_t>(map.widthMinusOne + 1u);
        const auto column = WrapSignedWord(static_cast<std::int32_t>(x) - 112) / 25;
        const auto row = WrapSignedWord(162 - WrapSignedWord(static_cast<std::int32_t>(z) - 38) / 25);
        const auto index = static_cast<std::uint16_t>(row * stride + column);
        constexpr auto dataOffset = offsetof(CollisionMap, data);
        const auto address = static_cast<std::uint16_t>(dataOffset + index);
        if (address >= sizeof(CollisionMap))
        {
            throw std::out_of_range("Collision-map write is outside the allocated dummy map.");
        }
        WriteCollisionMapByte(address, static_cast<std::uint8_t>(value));
    }

    void GameContext::SetDoorCollisionMapAtWorldXZ(
        std::int16_t x, std::int16_t z, std::uint16_t value)
    {
        if (!collisionMap)
        {
            throw std::runtime_error("Door collision updates require collision-map memory.");
        }
        auto& map = *collisionMap;
        const int column = WrapSignedWord(static_cast<std::int32_t>(x) - 137) / 25;
        const int centerRow = 162 - WrapSignedWord(static_cast<std::int32_t>(z) - 38) / 25;
        for (int offset = -1; offset <= 1; ++offset)
        {
            // A wrapped write can touch the header, changing the stride for the next row.
            const auto stride = static_cast<std::uint16_t>(map.widthMinusOne + 1u);
            const auto row = WrapSignedWord(centerRow + offset);
            std::array<std::uint16_t, 3> addresses{};
            for (int pixel = 0; pixel < 3; ++pixel)
            {
                addresses[pixel] = static_cast<std::uint16_t>(
                    offsetof(CollisionMap, data) + row * stride + column + pixel);
                if (addresses[pixel] >= sizeof(CollisionMap))
                {
                    throw std::out_of_range("Door collision write is outside the allocated map.");
                }
            }
            for (const auto address : addresses) { WriteCollisionMapByte(address, static_cast<std::uint8_t>(value)); }
        }
    }

    void GameContext::SetBarrierCollisionMapAtWorldXZ(
        std::int16_t x, std::int16_t z, std::int16_t heading, std::uint8_t value)
    {
        if (!collisionMap) { throw std::runtime_error("Barrier collision updates require collision-map memory."); }
        auto& map = *collisionMap;
        const auto column = WrapSignedWord(x - 112) / 25;
        const auto row = WrapSignedWord(162 - WrapSignedWord(z - 38) / 25);
        const bool horizontal = ((static_cast<std::uint16_t>(heading - 64) & 511u) & 128u) != 0;
        for (int offset = -1; offset <= 1; ++offset)
        {
            const auto start = WrapSignedWord(column + (horizontal ? -1 : 0));
            const auto targetRow = WrapSignedWord(row + (horizontal ? 0 : offset));
            const int count = horizontal ? 3 : 1;
            // 10AC:00DE rejects whole spans at the native right/bottom bounds.
            if (start >= 0 && targetRow >= 0 && targetRow < map.heightMinusOne &&
                WrapSignedWord(start + count) <= map.widthMinusOne)
            {
                const auto address = static_cast<std::size_t>(targetRow) * (map.widthMinusOne + 1u) + start;
                if (address + count > std::size(map.data))
                {
                    throw std::out_of_range("Barrier collision span exceeds the allocated map.");
                }
                for (int pixel = 0; pixel < count; ++pixel)
                {
                    WriteCollisionMapByte(offsetof(CollisionMap, data) + address + pixel, value);
                }
            }
            if (horizontal) { break; }
        }
    }

    bool GameContext::ReplaceSurfaceSelector(std::int16_t x, std::int16_t z,
        std::uint8_t oldSelector, std::uint8_t replacement)
    {
        if (!level) { throw std::logic_error("Surface replacement requires loaded geometry."); }
        const int column = x / 100;
        const int zTile = z / 100;
        if (column < -128 || column > 127 || zTile < -128 || zTile > 127)
        {
            throw std::overflow_error("Surface replacement would overflow the DOS signed-byte division.");
        }
        const int row = 41 - zTile;
        if (column < 1 || column > 50 || row < 1 || row > 40) { return false; }
        auto& surface = level->surfaceFlags[row - 1][column - 1];
        if ((surface & 31) != oldSelector || surface == replacement) { return false; }
        surface = replacement;
        ++level->geometryRevision;
        return true;
    }

    void GameContext::ExtinguishLavaTile(std::int16_t x, std::int16_t z, std::uint8_t floorFrame)
    {
        if (!level || !collisionMap)
        {
            throw std::runtime_error("River flooding requires level geometry and collision-map memory.");
        }
        const auto cell = GetHeightCell(x, z);
        auto& floor = level->floorObjects[cell.row][cell.column];
        const auto replacement = static_cast<std::uint8_t>((floor & 0xe0) | (floorFrame & 31));
        if (floor != replacement)
        {
            floor = replacement;
            ++level->geometryRevision;
            collisionmapUploadDirty = true;
        }
        PatchCollisionMapFootprint(x, z, -3, -3, 1, 1, 128, 128, 2);
    }

    void GameContext::PatchCollisionMapFootprint(std::int16_t x, std::int16_t z,
        std::int16_t left, std::int16_t top, std::int16_t right, std::int16_t bottom,
        std::uint8_t mask, std::uint8_t expected, std::uint8_t replacement)
    {
        if (!collisionMap) { throw std::logic_error("Collision-map footprint requires loaded map memory."); }
        if (left > right || top > bottom) { throw std::invalid_argument("Collision-map footprint bounds are inverted."); }
        const auto column = WrapSignedWord(x - 112) / 25;
        const auto row = WrapSignedWord(162 - WrapSignedWord(z - 38) / 25);
        for (int dx = left; dx <= right; ++dx)
        {
            for (int dz = top; dz <= bottom; ++dz)
            {
                const auto px = WrapSignedWord(column + dx);
                const auto pz = WrapSignedWord(row + dz);
                if (px < 0 || pz < 0 || px > collisionMap->widthMinusOne || pz > collisionMap->heightMinusOne)
                {
                    continue;
                }
                const auto address = static_cast<std::size_t>(pz) * (collisionMap->widthMinusOne + 1u) + px;
                if (address >= std::size(collisionMap->data))
                {
                    throw std::out_of_range("River flooding exceeds collision-map storage.");
                }
                if ((collisionMap->data[address] & mask) == expected)
                {
                    WriteCollisionMapByte(offsetof(CollisionMap, data) + address, replacement);
                }
            }

        }
    }

    void GameContext::UpdateFloodingWater(RawGameObject& object)
    {
        if (object.health != 1000) { return; }
        for (int tick = 0; tick < tickCount; ++tick)
        {
            if (object.health != 1000) { break; }
            PlaySoundEffect(static_cast<SoundEffect>(10), 255, -10, 1);
            PlaySoundEffect(SoundEffect::WaterEntry, 255, -11, 1);
            PlaySoundEffect(static_cast<SoundEffect>(14), 255, -12, 1);
            object.collisionType = CollisionType::PushPlayer;
            object.posX = WrapSignedWord(object.posX + object.velocityX);
            object.posZ = WrapSignedWord(object.posZ + object.velocityZ);
            object.generalPurpose2 = static_cast<std::uint16_t>(object.generalPurpose2 +
                std::abs(static_cast<int>(object.velocityX)) + std::abs(static_cast<int>(object.velocityZ)));
            const auto dx = ArithmeticShiftRight(WrapSignedWord(object.velocityX * 2), 1);
            const auto dz = ArithmeticShiftRight(WrapSignedWord(object.velocityZ * 2), 1);
            PatchCollisionMapFootprint(object.posX, object.posZ, -2, -2, 1, 1, 255, 0, 1);
            ReplaceSurfaceSelector(object.posX, object.posZ, 0, 225);
            object.collisionMask = 0x80;
            const auto contacts = FindCollidingObjects(object);
            object.collisionMask = 1;
            for (const auto slot : contacts)
            {
                auto& debris = worldObjects[slot];
                debris.behavior = BehaviorType::FloatingDebris;
                debris.collisionType = CollisionType::SwimmingParticles;
                debris.collisionMask = 1;
                debris.blendWeightOrSpriteOpacity = static_cast<std::int16_t>(Random(100));
                debris.behaviorParameter = 0;
            }
            if ((GetCollisionMapPixelAtWorldXZ(object.posX, object.posZ) & 0x38) != 0)
            {
                SetObjectHealth(object, 0);
            }
            RawGameObject particle;
            particle.posX = WrapSignedWord(object.posX + RandomSigned(static_cast<std::uint16_t>(std::abs(SignWord(dz) * 45))));
            particle.posZ = WrapSignedWord(object.posZ + RandomSigned(static_cast<std::uint16_t>(std::abs(SignWord(dx) * 45))));
            particle.posY = WrapSignedWord(object.posY + RandomSigned(25));
            particle.modelId = object.modelId;
            particle.collisionRadiusXZ = particle.collisionRadiusY = 5;
            particle.modelAnim = 5;
            particle.animFrame = 5;
            particle.modelFrame2 = 4;
            particle.renderPlacementMode = 3;
            particle.displayType = DisplayType::VectorNormal;
            particle.behavior = BehaviorType::DriftingParticle;
            particle.health = 40;
            particle.blendWeightOrSpriteOpacity = 80;
            particle.velocityX = dx;
            particle.velocityZ = dz;
            particle.velocityY = static_cast<std::int16_t>(Random(2));
            particle.winX = static_cast<std::int16_t>(Random(512));
            particle.winY = static_cast<std::int16_t>(Random(512));
            ReplaceWorldObject(FindFreeObjectIndex(), particle);
        }
    }

    std::int16_t GameContext::GetHeightSurfaceDepth(std::uint16_t surface)
    {
        surface &= 31;
        floorSurfaceValue = -1;
        std::int16_t depth = 1000;
        if (surface >= 1 && surface <= 4)
        {
            if (!level) { throw std::runtime_error("Surface depth requires level information."); }
            const auto& entry = level->heightSurfaces[surface - 1];
            if (!entry)
            {
                throw std::runtime_error("Floor surface slot requires height/value metadata from level information.");
            }
            depth = entry->depth;
            floorSurfaceValue = entry->value;
        }
        return depth;
    }

    std::int16_t GameContext::GetFloorHeight(std::int16_t x, std::int16_t y, std::int16_t z)
    {
        if (!level) { throw std::runtime_error("GetFloorHeight requires level geometry."); }
        const auto position = GetHeightPosition(x, z);
        const auto depth = GetHeightSurfaceDepth(ReadGeometrySample(*level, GeometryPlane::SurfaceFlags, position));
        const auto flatFloor = WrapSignedWord(-static_cast<std::int32_t>(depth));
        if (flatFloor >= -900) { return flatFloor; }
        return GetTerrainFloorHeight(x, y, z);
    }

    std::int16_t GameContext::GetTerrainFloorHeight(std::int16_t x, std::int16_t y, std::int16_t z) const
    {
        if (!level) { throw std::runtime_error("Terrain floor lookup requires level geometry."); }
        return GetTerrainHeight(*level, floorRepeatHeight, x, y, z);
    }

    std::int16_t GameContext::QueryTerrainSupport(std::int16_t x, std::int16_t y, std::int16_t z,
        std::int16_t& correctionX, std::int16_t& correctionZ) const
    {
        const auto center = GetTerrainFloorHeight(x, y, z);
        correctionX = 0;
        correctionZ = 0;
        for (int dx = -1; dx <= 1; ++dx)
        {
            for (int dz = -1; dz <= 1; ++dz)
            {
                const auto neighbor = GetTerrainFloorHeight(
                    WrapSignedWord(x + 30 * dx), y, WrapSignedWord(z + 30 * dz));
                const auto difference = WrapSignedWord(center - neighbor);
                if (AbsoluteWord(difference) <= 16) { continue; }
                correctionX = WrapSignedWord(correctionX + SignWord(difference) * dx);
                correctionZ = WrapSignedWord(correctionZ + SignWord(difference) * dz);
            }
        }
        return center;
    }

    std::int16_t GameContext::GetRoomHeight(std::int16_t x, std::int16_t z) const
    {
        if (!level) { throw std::runtime_error("GetRoomHeight requires level geometry."); }
        const auto position = GetHeightPosition(x, z);
        if (ReadGeometrySample(*level, GeometryPlane::CeilingObjects, position) == 0) { return 20000; }
        const auto corners = GetCorners(*level, GeometryPlane::RoomHeights, position);
        return WrapSignedWord(2 * static_cast<std::int32_t>(InterpolateHeight(corners, position)));
    }

    std::uint16_t GameContext::FindCollidingObject(std::int16_t sourceSlot) const
    {
        if (!objectCollisionsEnabled)
        {
            return 0;
        }
        if (sourceSlot < 0 || static_cast<std::size_t>(sourceSlot) >= worldObjects.size())
        {
            throw std::out_of_range("Collision source slot must be in 0..165.");
        }
        const auto& source = worldObjects[sourceSlot];
        return FindCollidingObject(source);
    }

    std::uint16_t GameContext::FindCollidingObject(const RawGameObject& source) const
    {
        if (!objectCollisionsEnabled) { return 0; }
        const auto sourceSlot = FindWorldObjectSlot(source);
        const auto spatialSource = sourceSlot >= 0 ? GetObjectCollisionState(sourceSlot) : source;
        for (std::uint16_t slot = 2; slot <= 164; ++slot)
        {
            const auto& candidate = worldObjects[slot];
            const auto spatialCandidate = GetObjectCollisionState(slot);
            if (&candidate != &source && spatialCandidate.health > 0 && ObjectsOverlap(spatialSource, spatialCandidate))
            {
                return slot;
            }
        }
        return 0;
    }

    std::uint8_t GameContext::GetPushContactDamageFactor(const RawGameObject& object)
    {
        // Flame-tracked furniture uses this byte as its animation period, not a modern contact hazard.
        return object.behavior == BehaviorType::TrackFireAnimation ? 0 : object.behaviorParameter;
    }

    bool GameContext::OverlapsPlayer(const RawGameObject& source) const
    {
        if (!objectCollisionsEnabled) { return false; }
        const auto slot = FindWorldObjectSlot(source);
        return ObjectsOverlap(slot >= 0 ? GetObjectCollisionState(slot) : source, worldObjects[1]);
    }

    std::vector<std::uint16_t> GameContext::FindCollidingObjects(const RawGameObject& source) const
    {
        std::vector<std::uint16_t> contacts;
        if (!field_D500) { return contacts; }
        const auto sourceSlot = FindWorldObjectSlot(source);
        const auto spatialSource = sourceSlot >= 0 ? GetObjectCollisionState(sourceSlot) : source;
        for (std::uint16_t slot = 2; slot <= 165; ++slot)
        {
            const auto& candidate = worldObjects[slot];
            const auto spatialCandidate = GetObjectCollisionState(slot);
            if (&candidate != &source && spatialCandidate.health > 0 && ObjectsOverlap(spatialSource, spatialCandidate))
            {
                contacts.push_back(slot);
            }
        }
        return contacts;
    }

    std::uint16_t GameContext::FindPlayerCollision() const
    {
        const auto first = FindCollidingObject(1);
        if (first == 0)
        {
            return 0;
        }
        auto slot = first;
        do
        {
            ++slot;
            const auto& candidate = worldObjects[slot];
            if (candidate.health > 999 && candidate.pickupType != PickupType::None &&
                ObjectsOverlap(worldObjects[1], GetObjectCollisionState(slot)))
            {
                return slot;
            }
        } while (slot <= 163);
        return first;
    }

    std::uint16_t GameContext::Random(std::uint16_t range)
    {
        // 2CE4:170A uses the high seed word modulo the range, not multiply-high scaling.
        randomSeed = randomSeed * 0x08088405u + 1u;
        return range == 0 ? 0 : static_cast<std::uint16_t>((randomSeed >> 16) % range);
    }

    double GameContext::RandomReal()
    {
        Random(0);
        // 2CE4:173D takes ABS of the signed seed, then scales by 2^-31.
        const auto signedSeed = randomSeed <= 0x7fffffffu ?
            static_cast<std::int64_t>(randomSeed) : static_cast<std::int64_t>(randomSeed) - 0x100000000ll;
        return std::abs(static_cast<double>(signedSeed)) / 2147483648.0;
    }

    void GameContext::CreateAmbientLoop(std::uint8_t environment)
    {
        if (!audioHandler) { throw std::logic_error("Ambient creation requires an audio handler."); }
        if (environment >= 100 && environment <= 150)
        {
            if (environment == 102)
            {
                if (!musicAmbientLoaded) { throw std::logic_error("Music reuse requires a previously loaded track."); }
                return;
            }
            const auto music = environment <= 101 ? 1 : environment - 100;
            const auto bytes = LoadFile("SAMP\\MUSIC" + std::to_string(music) + ".WAV");
            const auto matches = [&](std::size_t offset, const char* text)
            {
                return bytes.size() >= offset + 4 &&
                    std::equal(bytes.begin() + offset, bytes.begin() + offset + 4, text);
            };
            const auto word = [&](std::size_t offset)
            {
                return static_cast<std::uint16_t>(bytes[offset] | (bytes[offset + 1] << 8));
            };
            const auto dword = [&](std::size_t offset)
            {
                return static_cast<std::uint32_t>(word(offset)) |
                    (static_cast<std::uint32_t>(word(offset + 2)) << 16);
            };
            if (bytes.size() < 12 || !matches(0, "RIFF") || !matches(8, "WAVE") ||
                dword(4) < 4 || dword(4) > bytes.size() - 8)
            {
                throw std::invalid_argument("Music requires a complete RIFF/WAVE payload.");
            }
            const auto end = static_cast<std::size_t>(dword(4)) + 8;
            bool format = false;
            std::optional<std::pair<std::size_t, std::size_t>> data;
            for (std::size_t offset = 12; offset < end;)
            {
                if (end - offset < 8) { throw std::invalid_argument("Truncated music chunk header."); }
                const auto size = static_cast<std::size_t>(dword(offset + 4));
                const auto start = offset + 8;
                if (size > end - start) { throw std::invalid_argument("Truncated music chunk."); }
                if (matches(offset, "fmt "))
                {
                    if (format || size < 16 || word(start) != 1 || word(start + 2) != 1 ||
                        dword(start + 4) != 11025 || dword(start + 8) != 11025 ||
                        word(start + 12) != 1 || word(start + 14) != 8)
                    {
                        throw std::invalid_argument("Music requires mono 8-bit PCM at 11025 Hz.");
                    }
                    format = true;
                }
                else if (matches(offset, "data"))
                {
                    if (data || size == 0) { throw std::invalid_argument("Music requires one nonempty data chunk."); }
                    data = std::make_pair(start, size);
                }
                const auto padded = size + (size & 1);
                if (padded > end - start) { throw std::invalid_argument("Truncated music chunk padding."); }
                offset = start + padded;
            }
            if (!format || !data) { throw std::invalid_argument("Music is missing PCM format or sample data."); }
            constexpr std::size_t musicOneLoopStart = 215000;
            const auto loopStart = music == 1 ? musicOneLoopStart : std::size_t{0};
            if (loopStart >= data->second) { throw std::invalid_argument("Music is shorter than its native loop offset."); }
            audioHandler->CreateMusicPlayback(
                {bytes.begin() + data->first, bytes.begin() + data->first + data->second},
                environment != 101 && environment != 114,
                environment == 101 ? loopStart : 0, loopStart,
                loadedLevelNumber == 98 && environment == 100 ? 1 : 255);
            musicAmbientLoaded = true;
            return;
        }
        struct Overlay
        {
            std::uint8_t sample;
            std::uint16_t count;
        };
        struct Recipe
        {
            std::uint8_t base;
            std::uint16_t gapChance;
            std::array<Overlay, 3> overlays;
        };
        static constexpr std::array<Recipe, 5> recipes{{
            {46, 0, {{{5, 50}, {38, 50}, {0, 0}}}},
            {30, 0, {{{31, 20}, {0, 0}, {0, 0}}}},
            {28, 13, {{{82, 100}, {29, 10}, {40, 4}}}},
            {28, 4, {{{82, 100}, {44, 4}, {73, 8}}}},
            {62, 0, {{{62, 140}, {63, 140}, {64, 140}}}}
        }};
        const auto& recipe = recipes[environment < recipes.size() ? environment : 0];
        constexpr std::size_t capacity = 1800000;
        constexpr std::size_t targetLength = 1499904;
        const auto sampleLength = [&](std::uint8_t sample)
        {
            if (sample == 0 || sample > audioHandler->GetSampleCount())
            {
                throw std::out_of_range("Ambient recipe references a missing sample.");
            }
            const auto length = audioHandler->GetSampleLength(sample);
            if (length == 0 || length > 64000)
            {
                throw std::invalid_argument("Ambient recipe samples must contain 1..64000 PCM frames.");
            }
            return length;
        };
        const auto baseLength = sampleLength(recipe.base);
        std::array<std::size_t, 3> overlayLengths{};
        for (std::size_t i = 0; i < recipe.overlays.size(); ++i)
        {
            if (recipe.overlays[i].count != 0) { overlayLengths[i] = sampleLength(recipe.overlays[i].sample); }
        }

        audioHandler->BeginAmbientLoopCreation(capacity);
        std::size_t cursor = 0;
        do
        {
            if (recipe.gapChance != 0 && Random(recipe.gapChance) == 0)
            {
                cursor += 4u * Random(10000);
            }
            audioHandler->CopyAmbient(recipe.base, cursor);
            cursor += baseLength;
        } while (cursor < targetLength);
        const auto loopLength = cursor - baseLength;
        for (std::size_t i = 0; i < recipe.overlays.size(); ++i)
        {
            const auto& overlay = recipe.overlays[i];
            if (overlay.count == 0) { continue; }
            const auto maximumOffset = loopLength - overlayLengths[i] - 100;
            for (std::uint16_t occurrence = 0; occurrence < overlay.count; ++occurrence)
            {
                const auto offset = static_cast<std::size_t>(
                    std::nearbyint(RandomReal() * static_cast<double>(maximumOffset))) & ~std::size_t{1};
                const auto weight = static_cast<std::uint8_t>(200 - Random(150));
                audioHandler->MixAmbient(overlay.sample, offset, weight);
            }
        }
        audioHandler->EndAmbientLoopCreation(loopLength);
    }

    void GameContext::LoadSoundEffects(const std::uint8_t* data, std::size_t size)
    {
        if (!data || size != SoundEffectTableSize)
        {
            throw std::invalid_argument("S_TAB.PRB must contain its four-byte header and 129 five-byte records.");
        }
        if (data[0] != SoundEffectCount || data[1] != 0 || data[2] != 5 || data[3] != 0)
        {
            throw std::invalid_argument("Unsupported sound-effect table dimensions.");
        }
        for (std::size_t i = 0; i < SoundEffectCount; ++i)
        {
            if (data[4 + i * 5] > 4)
            {
                throw std::invalid_argument("Sound effects support at most four sample references.");
            }
        }
        std::memcpy(soundEffects.data(), data + 4, SoundEffectCount * sizeof(SoundEffectDefinition));
        soundEffectsLoaded = true;
    }

    std::int16_t GameContext::GetSoundDistanceAt(std::int16_t x, std::int16_t z) const
    {
        return positionalSoundsSuppressed ? static_cast<std::int16_t>(10000) :
            WrapSignedWord(AbsoluteWord(WrapSignedWord(soundListenerX - x)) +
                AbsoluteWord(WrapSignedWord(soundListenerZ - z)));
    }

    std::uint8_t GameContext::GetSoundVolumeAt(
        std::int16_t x, std::int16_t z, std::int16_t distanceScale) const
    {
        const auto distance = GetSoundDistanceAt(x, z);
        const auto scaled = WrapSignedWord(static_cast<std::int32_t>(distance) * distanceScale);
        return GetPositionalSoundVolume(scaled);
    }

    std::uint8_t GameContext::GetPositionalSoundVolume(std::int16_t distance, std::uint16_t volumeOffset)
    {
        // Modern attenuation doubles only spatial loss, preserving non-spatial volume shaping and distance queries.
        const auto magnitude = static_cast<std::uint16_t>(AbsoluteWord(distance));
        return static_cast<std::uint8_t>(std::clamp(355 - static_cast<int>(magnitude) - volumeOffset / 2, 0, 255));
    }

    std::uint8_t GameContext::GetSoundVolume(std::int16_t distance)
    {
        const auto magnitude = static_cast<std::uint16_t>(AbsoluteWord(distance));
        return static_cast<std::uint8_t>(std::clamp(355 - static_cast<int>(magnitude >> 1), 0, 255));
    }

    SoundPlaybackStatus GameContext::PlaySoundEffect(
        SoundEffect effect, std::uint8_t volume, std::int16_t sourceId, std::int16_t instanceLimit)
    {
        const auto effectId = static_cast<std::uint16_t>(effect);
        if (effectId == 0) { return SoundPlaybackStatus::NoSample; }
        if (effectId > SoundEffectCount)
        {
            throw std::out_of_range("Sound-effect ID must be zero (no sound) or in the native range 1..129.");
        }
        if (!soundEffectsLoaded)
        {
            if (!audioHandler) { return SoundPlaybackStatus::AudioUnavailable; }
            throw std::runtime_error("PlaySoundEffect requires the S_TAB.PRB effect table.");
        }
        const auto& definition = soundEffects[effectId - 1];
        if (definition.sampleCount == 0) { return SoundPlaybackStatus::NoSample; }
        if (definition.sampleCount > definition.samples.size())
        {
            throw std::invalid_argument("Sound-effect sample count exceeds its four-reference record.");
        }
        const auto sample = definition.samples[Random(definition.sampleCount)];
        if (!audioHandler) { return SoundPlaybackStatus::AudioUnavailable; }
        if (sample == 0 || sample > audioHandler->GetSampleCount()) { return SoundPlaybackStatus::NoSample; }
        if (volume == 0) { return SoundPlaybackStatus::Inaudible; }
        if (!soundEnabled) { return SoundPlaybackStatus::Disabled; }

        std::size_t freeChannel = SoundChannelCount;
        int freeCount = 0;
        int sameSourceCount = 0;
        for (std::size_t channel = 0; channel < SoundChannelCount; ++channel)
        {
            if (!audioHandler->IsChannelPlaying(channel))
            {
                freeChannel = channel;
                ++freeCount;
            }
            else if (soundChannelSources[channel] == sourceId)
            {
                ++sameSourceCount;
            }
        }
        if (instanceLimit < 0 && freeCount < 2) { return SoundPlaybackStatus::ReservedChannel; }
        if (freeCount == 0) { return SoundPlaybackStatus::NoFreeChannel; }
        if (AbsoluteWord(instanceLimit) <= sameSourceCount) { return SoundPlaybackStatus::SourceLimitReached; }
        audioHandler->PlaySample(freeChannel, sample, volume);
        soundChannelSources[freeChannel] = sourceId;
        soundChannelSamples[freeChannel] = sample;
        return SoundPlaybackStatus::Started;
    }

    SoundPlaybackStatus GameContext::PlaySoundEffect(
        SoundEffect effect, std::uint8_t volume, const RawGameObject& source, std::int16_t instanceLimit)
    {
        for (std::size_t slot = 0; slot < worldObjects.size(); ++slot)
        {
            if (&source == &worldObjects[slot])
            {
                return PlaySoundEffect(effect, volume, static_cast<std::int16_t>(slot), instanceLimit);
            }
        }
        if (!audioHandler) { return PlaySoundEffect(effect, volume, 0, instanceLimit); }
        throw std::invalid_argument("Object sound sources must belong to GameContext::worldObjects.");
    }

    void Level::LoadTexturePixels(std::size_t slot, const std::uint8_t* data, std::size_t size)
    {
        if (slot >= texturePixels.size() || !data || size < 4)
        {
            throw std::invalid_argument("Level texture requires a valid slot and four-byte dimensions.");
        }
        const auto width = 1u + data[0] + (static_cast<unsigned int>(data[1]) << 8);
        const auto height = 1u + data[2] + (static_cast<unsigned int>(data[3]) << 8);
        const auto count = static_cast<std::uint64_t>(width) * height;
        if (count > 65535 || size - 4 < count)
        {
            throw std::invalid_argument("Level texture requires complete pixel data within the native 16-bit pixel range.");
        }
        texturePixels[slot] = {static_cast<std::uint16_t>(width), static_cast<std::uint16_t>(height),
            std::vector<std::uint8_t>(data + 4, data + 4 + count), 0};
    }

    void Level::LoadTextureMessages(std::size_t slot, const std::uint8_t* data, std::size_t size)
    {
        if (slot >= textureMessages.size() || !data || size < 4)
        {
            throw std::invalid_argument("Text prompt texture requires a valid slot and four-byte header.");
        }
        const auto width = std::size_t{1} + data[0] + (std::size_t{data[1]} << 8);
        const auto height = std::size_t{1} + data[2] + (std::size_t{data[3]} << 8);
        if (size - 4 != width * height)
        {
            throw std::invalid_argument("Text prompt texture dimensions do not match its payload.");
        }
        std::vector<std::string> rows;
        rows.reserve(height);
        for (std::size_t row = 0; row < height; ++row)
        {
            const auto* text = data + 4 + row * width;
            if (text[0] >= width)
            {
                throw std::invalid_argument("Text prompt row length exceeds the texture width.");
            }
            rows.emplace_back(reinterpret_cast<const char*>(text + 1), text[0]);
        }
        textureMessages[slot] = std::move(rows);
    }

    InteractionResult GameContext::HandleTextPromptContact(RawGameObject& object)
    {
        if (WrapSignedWord(object.generalPurpose3) > 0)
        {
            const auto slot = object.generalPurpose3;
            if (!level || slot >= level->textureFileIndices.size())
            {
                throw std::out_of_range("Text prompt references an unavailable texture slot.");
            }
            // DOS stored Pascal strings inside texture rows, not visible picture pixels:
            // generalPurpose3 chose the level texture slot; itemValue chose its zero-based row.
            // Keep the authored selector, but resolve translator-editable JSON instead.
            // Legacy lookup, retained for comparison with the executable:
            // PromptUserMessage(level->textureMessages[slot][object.itemValue], WrapSignedWord(object.generalPurpose1));
            const auto texture = level->textureFileIndices[slot];
            if (texture != 39 && texture != 38)
            {
                throw std::out_of_range("Text prompt references an unmapped message texture.");
            }
            const auto id = IndexedStringId(texture == 39 ? "tutorial_" : "ending_", object.itemValue);
            PromptUserMessage(GetString(id), WrapSignedWord(object.generalPurpose1));
        }
        if (behaviorDispatchEnabled && object.behaviorParameter > 0) { SetObjectHealth(object, 0); }
        return { InteractionStatus::Applied };
    }

    void Level::LoadObjectDescriptions(const std::uint8_t* data, std::size_t size)
    {
        if (!data || size == 0) { throw std::invalid_argument("Object descriptions require BEZEICH.TXT."); }
        std::vector<std::string> descriptions(1);
        const std::string_view text(reinterpret_cast<const char*>(data), size);
        for (std::size_t start = 0; start < text.size();)
        {
            const auto end = text.find_first_of("\r\n", start);
            const auto line = text.substr(start, end == std::string_view::npos ? text.size() - start : end - start);
            if (line == "@") { objectDescriptions = std::move(descriptions); return; }
            descriptions.emplace_back(line);
            if (end == std::string_view::npos) { break; }
            start = end + 1;
            if (text[end] == '\r' && start < text.size() && text[start] == '\n') { ++start; }
        }
        throw std::invalid_argument("BEZEICH.TXT is missing its terminating @ line.");
    }

    void GameContext::DescribeShopItem(RawGameObject& object)
    {
        if (object.collisionType != CollisionType::BuyItem || WrapSignedWord(object.generalPurpose3) >= 1) { return; }
        // BEZEICH.TXT used one-based lines, a leading style marker and '=' for the price.
        // JSON preserves the object index but uses named placeholders and no style prefix.
        const auto text = FormatString(IndexedStringId("item_", object.generalPurpose1),
            {{"price", std::to_string(object.doorLockOrGroupBitmask)}});
        object.generalPurpose3 = 40;
        PromptUserMessage(text, WrapSignedWord(-3 * static_cast<int>(text.size())));
        PlaySoundEffect(static_cast<SoundEffect>(object.soundEffectId), 255, 514, 1);
    }

    void GameContext::PromptUserMessage(std::string_view, std::int16_t)
    {
    }

    bool GameContext::IsUserMessageActive() const
    {
        return false;
    }

    bool GameContext::IsBottomUserMessageActive() const
    {
        return false;
    }
}
