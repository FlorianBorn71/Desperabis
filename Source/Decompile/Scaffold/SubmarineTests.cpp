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

    bool Same(const RawGameObject& left, const RawGameObject& right)
    {
        return std::memcmp(&left, &right, sizeof(left)) == 0;
    }

    struct Input final : InputHandler
    {
        bool interact = false, right = false;
        bool IsKeyPressed(InputKey key) override
        {
            return (interact && key == InputKey::InteractionKey) || (right && key == InputKey::TurnRightKey);
        }
    };

    struct Host final : GameContext
    {
        std::filesystem::path assets;
        int failures = 0;
        int fallbackCreations = 0;
        void OnObjectCreated(int slot) override { if (slot == 165) { ++fallbackCreations; } }
        explicit Host(const std::filesystem::path& path) : assets(path)
        {
            StartNewGame(2);
            StartLevel(32);
            Check(GetRuntimeState() == GameRuntimeState::Ready, "Original submarine level must load.");
        }
        void OnObjectUpdateFailed(int, BehaviorType, std::string_view message) override
        {
            ++failures;
            throw std::runtime_error(std::string(message));
        }
        void IsolateSubmarine()
        {
            for (int slot = 2; slot <= 164; ++slot)
            {
                if (slot != 16) { SetObjectHealth(worldObjects[slot], 0); }
            }
            auto& sub = worldObjects[16];
            sub.posX = 1500; sub.posY = -100; sub.posZ = 2500;
            sub.velocityX = sub.velocityY = sub.velocityZ = 0;
            sub.winY = WrapSignedWord(512 - GetPlayerHeading());
            std::fill(std::begin(collisionMap->data), std::end(collisionMap->data), std::uint8_t{0});
            for (auto& row : level->floorHeights) { std::fill(std::begin(row), std::end(row), std::uint8_t{10}); }
            worldObjects[1].posX = sub.posX;
            worldObjects[1].posZ = sub.posZ;
            worldObjects[1].posY = WrapSignedWord(sub.posY + playerBodyHeight - worldObjects[1].collisionRadiusY - 2);
        }
    protected:
        std::vector<std::uint8_t> LoadFile(std::string_view name) override
        {
            std::ifstream file(assets / name, std::ios::binary);
            if (!file) { throw std::runtime_error("Missing submarine fixture: " + std::string(name)); }
            return {std::istreambuf_iterator<char>(file), {}};
        }
        void LoadLevel(const LevelLoadRequest& request) override
        {
            LevelLoadData data;
            LoadLevelGeometry(request.levelNumber, data);
            LoadLevelObjects(request.levelNumber, data);
            InitializeLevelPlayerSpawn(data, {0, 0, 100});
            CompleteLevelLoad(request.id, std::move(data));
        }
    };

    void TestTextureNoise(const std::filesystem::path& assets)
    {
        Host host(assets);
        auto& noise = host.worldObjects[36];
        auto& target = host.level->texturePixels[8];
        const auto& source = host.level->texturePixels[9];
        Check(noise.behavior == BehaviorType::UnderwaterTextureNoise && noise.itemValue == 8 &&
            noise.generalPurpose1 == 9 && noise.generalPurpose3 == 30 &&
            !target.pixels.empty() && !source.pixels.empty(),
            "The original noise object must load its two original paletted textures.");
        const auto original = target.pixels;
        const auto object = noise;
        host.tickCount = 7;
        host.randomSeed = 1234;
        DispatchObjectCase(noise, host);
        Check(target.pixels == original && Same(noise, object) && host.randomSeed == 1234 && target.revision == 0,
            "Texture noise must be completely inert outside underwater mode.");
        host.playerUnderwater = true;
        auto expected = original;
        GameContext reference;
        reference.randomSeed = host.randomSeed;
        std::int16_t last = 0;
        for (int copy = 0; copy < 210; ++copy)
        {
            const auto color = source.pixels.at(reference.Random(source.width));
            last = WrapSignedWord(reference.Random(static_cast<std::uint16_t>(expected.size())));
            expected.at(static_cast<std::uint16_t>(last)) = color;
        }
        DispatchObjectCase(noise, host);
        Check(target.pixels == expected && expected != original && noise.velocityX == last &&
            target.revision == 1 && host.randomSeed == reference.randomSeed,
            "Noise must copy exactly thirty pixels per tick, sampling the source's FIRST row in native RNG order.");
        host.tickCount = 0;
        const auto seed = host.randomSeed;
        DispatchObjectCase(noise, host);
        Check(target.revision == 1 && host.randomSeed == seed, "Zero-tick noise must not upload or consume random numbers.");
        const std::uint8_t truncated[]{1,0,1,0,7};
        bool rejected = false;
        try { host.level->LoadTexturePixels(8, truncated, sizeof(truncated)); }
        catch (const std::invalid_argument&) { rejected = true; }
        Check(rejected && target.pixels == expected, "Malformed texture input must be rejected without losing the live pixels.");
    }

    void TestFish(const std::filesystem::path& assets)
    {
        Host original(assets);
        auto level = CreateDummyLevel();
        GameContext fish, split;
        fish.level = split.level = &level;
        fish.collisionMap = split.collisionMap = level.collisionMap.get();
        int count = 0;
        for (const auto& record : original.worldObjects)
        {
            if (record.behavior != BehaviorType::DecoFish) { continue; }
            ++count;
            auto batched = record, stepped = record;
            fish.randomSeed = split.randomSeed = 789;
            fish.tickCount = 127;
            DispatchObjectCase(batched, fish);
            split.tickCount = 1;
            for (int tick = 0; tick < 127; ++tick) { DispatchObjectCase(stepped, split); }
            Check(Same(batched, stepped) && fish.randomSeed == split.randomSeed,
                "Every authored decorative fish must preserve phase, fixed-point carries and RNG over batched ticks.");
            Check(batched.posY == record.posY && batched.collisionMask == record.collisionMask,
                "Decorative fish must retain their authored depth and collision mask.");
        }
        Check(count == 22, "Level 32 must contain exactly twenty-two decorative fish.");
        auto& object = fish.worldObjects[2];
        object = {};
        object.behavior = BehaviorType::DecoFish;
        object.health = 1000;
        object.posX = 1000; object.posZ = 2000;
        object.winY = 128; object.velocityY = -17;
        object.blendWeightOrSpriteOpacity = 95;
        object.generalPurpose1 = 100; object.generalPurpose3 = 10;
        fish.tickCount = 1; fish.randomSeed = 1;
        DispatchObjectCase(object, fish);
        Check(object.blendWeightOrSpriteOpacity == 105 && object.generalPurpose3 == 3 &&
            object.generalPurpose1 == 97 && object.posX == 999 && object.velocityX == 159 &&
            object.posZ == 2000 && object.winY == 127 && object.velocityY == -16,
            "Native fish slow-half phase, negative fixed-point carry and truncation-toward-zero turn must match exactly.");
        object.winY = 0; object.velocityX = object.velocityZ = object.velocityY = 0;
        const auto z = object.posZ;
        object.generalPurpose1 = 500;
        fish.randomSeed = 1;
        DispatchObjectCase(object, fish);
        Check(object.posZ > z, "Heading-zero fish must swim in positive native Z, not the reflected camera direction.");
        object.velocityY = 0;
        fish.randomSeed = 0;
        DispatchObjectCase(object, fish);
        Check(object.velocityY != 0, "The native one-percent random turn must initialize and accelerate a turn.");
    }

    void TestVehicle(const std::filesystem::path& assets)
    {
        Host host(assets);
        host.IsolateSubmarine();
        auto& sub = host.worldObjects[16];
        Input input;
        input.interact = true;
        Check(UpdatePlayerInteraction(host, input).status == InteractionStatus::Applied && host.controlledVehicleSlot == 16,
            "Actual player contact and Enter must board the authored submarine through collision 78.");
        input.interact = false;
        const auto z = sub.posZ;
        const auto oxygen = host.playerOxygen;
        for (int tick = 0; tick < 34; ++tick)
        {
            Check(host.Tick({0,1}, input).status == GameTickStatus::Advanced, "Submarine controller must run on player-frame ticks.");
            const auto camera = host.GetPlayerCamera();
            Check(camera.position[0] == sub.posX && camera.position[2] == sub.posZ &&
                camera.position[1] == sub.posY + host.playerBodyHeight,
                "The submarine camera must follow its controlled pose without gravity.");
        }
        Check(sub.posZ > z && sub.modelFrame2 == 2 && sub.animFrame == 1 &&
            sub.blendWeightOrSpriteOpacity == 0 && sub.collisionRadiusXZ == 62 && sub.collisionRadiusY == 50,
            "The submarine must travel forward, close its hatch at phase greater than 200, and use native collision bounds.");
        host.Tick({0,1}, input);
        Check(host.playerUnderwater && host.playerOxygen == oxygen &&
            host.lightingCache.contributions[10][10] == 28 &&
            host.lightingCache.contributions[7][7] == 4,
            "Closed-cabin movement must set underwater presentation and the 7x7 headlamp without consuming player oxygen.");
        HandlePlayerObjectInteraction(sub, host);
        Check(sub.blendWeightOrSpriteOpacity == 100, "Enter in the moving submarine must open its steering pulse.");
        const auto yaw = sub.winY;
        input.right = true;
        host.Tick({0,1}, input);
        Check(sub.winY != yaw && sub.blendWeightOrSpriteOpacity == 95 && sub.modelFrame2 >= 2 && sub.modelFrame2 <= 3,
            "A steering pulse must rotate the submarine toward keyboard heading, select the turn pose and decay by five.");
        input.right = false;
        const auto snapshot = host.CaptureSaveGame("Submarine");
        Host loaded(assets);
        loaded.LoadGame(snapshot);
        Check(loaded.controlledVehicleSlot == 16 && Same(loaded.worldObjects[16], sub),
            "Reloading a riding save must restore the submarine selection and complete native object state.");
        loaded.randomSeed = host.randomSeed;
        host.Tick({0,1}, input);
        loaded.Tick({0,1}, input);
        Check(Same(loaded.worldObjects[16], sub) && loaded.GetPlayerCamera().position == host.GetPlayerCamera().position,
            "The restored submarine must continue its fixed-point motion and riding camera exactly.");
        const auto pose = sub;
        host.Tick({7,0}, input);
        Check(Same(sub, pose), "Behavior ticks alone must select but not move the controlled submarine.");
        host.SetObjectHealth(sub, 0);
        host.Tick({0,1}, input);
        Check(host.controlledVehicleSlot == 0, "Retiring a controlled submarine must release normal player movement.");
    }

    void TestStressAndExit(const std::filesystem::path& assets)
    {
        Input input;
        Host host(assets);
        host.IsolateSubmarine();
        auto& sub = host.worldObjects[16];
        sub.modelFrame2 = 2;
        HandlePlayerObjectInteraction(sub, host);
        auto& obstacle = host.worldObjects[2];
        obstacle = {};
        obstacle.health = 1000; obstacle.collisionMask = 1;
        obstacle.collisionType = CollisionType::PushPlayer;
        obstacle.posX = sub.posX; obstacle.posY = sub.posY; obstacle.posZ = sub.posZ;
        obstacle.collisionRadiusXZ = 100; obstacle.collisionRadiusY = 100;
        obstacle.behaviorParameter = 17;
        host.Tick({0,1}, input);
        Check(host.windX == 17 && obstacle.behaviorParameter == 0,
            "Obstacle contact must add authored hull stress and consume its damage byte.");
        host.Tick({0,1}, input);
        Check(host.windX == 17, "The same obstacle must not repeatedly apply consumed hull stress.");
        obstacle.collisionType = CollisionType::LevelEnd;
        obstacle.doorLockOrGroupBitmask = 1;
        host.Tick({0,1}, input);
        Check(sub.behavior == BehaviorType::None && sub.collisionMask == 0 &&
            host.controlledVehicleSlot == 0 && obstacle.collisionRadiusXZ == 200,
            "Submarine exit contact must retire the controller and widen the exit trigger for the player.");

        Host wall(assets);
        wall.IsolateSubmarine();
        auto& boat = wall.worldObjects[16];
        HandlePlayerObjectInteraction(boat, wall);
        wall.SetCollisionMapPixelAtWorldXZ(WrapSignedWord(boat.posX + 25), boat.posZ, 0x18);
        wall.Tick({0,1}, input);
        Check(wall.windX == 3 && boat.velocityY == 30,
            "A blocking map correction must add three hull stress and start a thirty-step impact cooldown.");
        wall.Tick({0,1}, input);
        Check(wall.windX == 3 && boat.velocityY == 29,
            "Map impacts must not add stress again while the native cooldown is positive.");

        boat.modelFrame2 = 2;
        boat.blendWeightOrSpriteOpacity = 0;
        auto& contact = wall.worldObjects[2];
        contact = {};
        contact.health = 1000;
        contact.collisionMask = 1;
        contact.posX = boat.posX;
        contact.posY = boat.posY;
        contact.posZ = boat.posZ;
        contact.collisionRadiusXZ = contact.collisionRadiusY = 100;
        Check(wall.FindPlayerCollision() == 2,
            "The post-impact fixture must put another contact ahead of the submarine in collision order.");
        input.interact = input.right = true;
        const auto heading = boat.winY;
        for (int tick = 0; tick < 5; ++tick) { wall.Tick({0,1}, input); }
        Check(boat.winY != heading && boat.blendWeightOrSpriteOpacity > 0 &&
            wall.controlledVehicleSlot == 16 && wall.playerCollisionSlot == 16,
            "Interaction must keep steering the occupied submarine after an impact, even while another object overlaps.");
    }

    void TestWindow(const std::filesystem::path& assets)
    {
        Host host(assets);
        auto& window = host.worldObjects[60];
        Check(window.behavior == BehaviorType::CrackingSubmarineWindow && window.itemValue == 54,
            "The original cracking window must retain its authored failure threshold.");
        host.windX = 20;
        host.tickCount = 0;
        DispatchObjectCase(window, host);
        Check(window.blendWeightOrSpriteOpacity == 0, "Zero ticks cannot advance a crack below overload.");
        host.tickCount = 5;
        DispatchObjectCase(window, host);
        Check(window.blendWeightOrSpriteOpacity == 1 && window.behavior == BehaviorType::CrackingSubmarineWindow,
            "Pressure must advance cracking by one, not by a whole frame's tick count.");
        host.windX = 0;
        DispatchObjectCase(window, host);
        Check(window.blendWeightOrSpriteOpacity == 1, "Reduced hull stress must not heal the window.");
        host.windX = 100;
        window.blendWeightOrSpriteOpacity = 53;
        host.tickCount = 0;
        DispatchObjectCase(window, host);
        Check(window.behavior == BehaviorType::CrackingSubmarineWindow, "Stress exactly 100 must not force immediate overload.");
        host.windX = 101;
        DispatchObjectCase(window, host);
        Check(window.behavior == BehaviorType::None && window.animFrame == 2 && window.modelFrame2 == 0 &&
            window.blendWeightOrSpriteOpacity == 55 && host.playerLife == 0 &&
            host.playerHitEffectTicks == 1000 && host.playerPostureDelta == -1,
            "Stress above 100 must shatter even on zero ticks and enter the shared player-death state.");

        Host threshold(assets);
        auto& pane = threshold.worldObjects[60];
        pane.blendWeightOrSpriteOpacity = 53;
        threshold.windX = 54; threshold.tickCount = 5;
        DispatchObjectCase(pane, threshold);
        Check(pane.blendWeightOrSpriteOpacity == 54 && pane.behavior == BehaviorType::None && threshold.playerLife == 0,
            "Reaching the authored threshold exactly must also shatter the pane.");
    }

    void TestHeldPole(const std::filesystem::path& assets)
    {
        Host host(assets);
        auto& pole = host.worldObjects[49];
        Check(pole.behavior == BehaviorType::MetalPole && pole.modelId == 37 &&
            pole.modelAnim == 1 && pole.animFrame == 3, "The original underwater pole must retain its authored model.");
        host.inventory.fill({});
        host.RefreshWeaponInventory();
        const auto pickup = HandlePlayerObjectInteraction(pole, host);
        Check(pickup.status == InteractionStatus::Applied, "The underwater pole must enter the player's inventory.");
        Input input;
        for (int tick = 0; tick < 60; ++tick)
        {
            host.Tick({1, 1}, input);
        }
        const auto view = host.GetWeaponView();
        Check(host.selectedWeapon == WeaponType::TrapOrPole && host.weaponSpriteFrame == 0 &&
            view && view->kind == WeaponView::Kind::Model && view->object.modelId == 37 &&
            view->object.modelAnim == 1 && view->object.animFrame == 3 && !view->bindWeaponBitmap,
            "Picking up the actual level-32 pole must show its first-person model without a weapon sprite frame.");
    }

    void TestNavigationHints(const std::filesystem::path& assets)
    {
        Host host(assets);
        const auto countHints = [](const Host& game)
        {
            return std::count_if(game.worldObjects.begin(), game.worldObjects.end(), [](const auto& object)
            {
                return object.health > 0 && object.behavior == BehaviorType::SubmarineNavigationHint;
            });
        };
        Check(countHints(host) == 1, "Fresh submarine levels must contain one route guide.");
        Check(std::count_if(host.worldObjects.begin() + 142, host.worldObjects.begin() + 165,
            [](const auto& object) { return object.health == 0; }) == 22,
            "The guide must leave twenty-two ordinary dynamic slots free.");
        std::ifstream file(assets / "LEVEL" / "OBJPOS32.DAT", std::ios::binary);
        const std::vector<std::uint8_t> authored{std::istreambuf_iterator<char>(file), {}};
        Check(authored.size() == 140 * 54, "The original level must retain its 140 authored records.");
        for (std::size_t index = 0; index < authored.size() / 54; ++index)
        {
            Check(Same(host.worldObjects[index + 2], DecodeGameObject(authored.data() + index * 54, 54)),
                "Navigation hints must not modify authored submarine objects.");
        }
        auto& hint = host.worldObjects[142];
        Check(hint.collisionMask == 0 && hint.health == 1000 &&
            hint.posY == host.GetTerrainFloorHeight(hint.posX, 0, hint.posZ) + 45,
            "Hints must be nonblocking, persistent and positioned above the terrain.");
        const auto startIndex = hint.itemValue;
        const auto startX = hint.posX - host.worldObjects[16].posX;
        const auto startZ = hint.posZ - host.worldObjects[16].posZ;
        Check(startIndex > 0 && startX * startX + startZ * startZ >= 450 * 450,
            "The fairy must begin ahead on the route, at least 450 units from the moored submarine.");
        host.worldObjects[1].posX = hint.posX;
        host.worldObjects[1].posY = hint.posY;
        host.worldObjects[1].posZ = hint.posZ;
        host.tickCount = 1;
        const auto phase = hint.blendWeightOrSpriteOpacity;
        UpdateObject(hint, host);
        Check(hint.health == 1000 && hint.blendWeightOrSpriteOpacity == ((phase + 4) & 511),
            "The guide must pulse without advancing for the player on foot.");
        auto& sub = host.worldObjects[16];
        host.controlledVehicleSlot = 16;
        sub.doorLockOrGroupBitmask = 1;
        sub.posX = hint.posX;
        sub.posY = static_cast<std::int16_t>(hint.posY - 45);
        sub.posZ = hint.posZ;
        host.tickCount = 0;
        UpdateObject(hint, host);
        Check(hint.health == 1000 && hint.itemValue == startIndex, "A paused guide must not advance.");
        host.tickCount = 1;
        sub.posX = static_cast<std::int16_t>(hint.posX + 501);
        UpdateObject(hint, host);
        Check(hint.itemValue == startIndex, "A submarine outside the waypoint radius must not advance the guide.");
        sub.posX = static_cast<std::int16_t>(hint.posX + 450);
        const auto start = hint;
        UpdateObject(hint, host);
        Check(hint.health == 1000 && sub.health == 1000 && countHints(host) == 1 &&
            hint.itemValue == startIndex + 1 && hint.generalPurpose1 > 0 && hint.posX != start.posX,
            "The guide must move away while the submarine is still 450 units away, without retiring.");
        const auto paused = hint;
        host.tickCount = 0;
        UpdateObject(hint, host);
        Check(Same(hint, paused), "Pausing must freeze guide travel and pulse phase.");
        host.tickCount = 1;
        auto save = host.CaptureSaveGame("Moving guide");
        Host loaded(assets);
        loaded.LoadGame(save);
        Check(countHints(loaded) == 1 && Same(loaded.worldObjects[142], hint),
            "Save restoration must preserve the guide's exact mid-flight position and progress.");
        loaded.tickCount = 1;
        for (int tick = 0; tick < 30; ++tick)
        {
            UpdateObject(hint, host);
            UpdateObject(loaded.worldObjects[142], loaded);
            Check(Same(loaded.worldObjects[142], hint),
                "A saved guide must continue the same straight-line flight and wait at the same next point.");
        }
        Check(hint.itemValue == startIndex + 1 && hint.generalPurpose1 == 0 && hint.posX == 1700 && hint.posZ == 1750,
            "The guide must stop at the next waypoint until the submarine catches up.");
        host.SetObjectHealth(hint, 0);
        save = host.CaptureSaveGame("Before hints existed");
        loaded.LoadGame(save);
        Check(countHints(loaded) == 0, "Savegames without navigation hints must not receive new ones.");

        auto oldGuide = start;
        oldGuide.behaviorParameter = 1;
        oldGuide.posX = 3550;
        oldGuide.posZ = 850;
        oldGuide.itemValue = 40;
        oldGuide.generalPurpose1 = 10;
        host.ReplaceWorldObject(142, oldGuide);
        loaded.LoadGame(host.CaptureSaveGame("Old moving guide"));
        Check(countHints(loaded) == 1 && loaded.worldObjects[142].behaviorParameter == 2 &&
            loaded.worldObjects[142].posX == 3550 && loaded.worldObjects[142].posZ == 800 &&
            loaded.worldObjects[142].itemValue != 40 && loaded.worldObjects[142].generalPurpose1 == 0,
            "Older moving guides must rebase onto the corrected route, not reuse obsolete waypoint indices.");

        constexpr std::array<std::array<std::int16_t, 2>, 8> oldPositions{{
            {1150,1050}, {2050,450}, {2950,750}, {3550,1050},
            {4050,1350}, {4190,2130}, {3450,3250}, {3050,3700}
        }};
        for (std::size_t index = 0; index < oldPositions.size(); ++index)
        {
            auto legacy = start;
            legacy.behaviorParameter = 0;
            legacy.posX = oldPositions[index][0];
            legacy.posZ = oldPositions[index][1];
            host.ReplaceWorldObject(static_cast<int>(142 + index), legacy);
        }
        host.SetObjectHealth(host.worldObjects[142], 0);
        loaded.LoadGame(host.CaptureSaveGame("Old route lights"));
        Check(countHints(loaded) == 1 && loaded.worldObjects[143].behaviorParameter == 2 &&
            loaded.worldObjects[143].posX == 2050 && loaded.worldObjects[143].posZ == 625 &&
            loaded.worldObjects[143].itemValue > 1,
            "Older stationary-light saves must consolidate to one guide at the first uncollected light.");
        auto invalid = start;
        invalid.itemValue = 300;
        bool rejected = false;
        try { UpdateObject(invalid, host); }
        catch (const std::invalid_argument&) { rejected = true; }
        Check(rejected, "Invalid saved waypoint indices must be rejected before indexing the route.");
    }

    void TestNavigationRoute(const std::filesystem::path& assets)
    {
        Host host(assets);
        auto& guide = host.worldObjects[142];
        auto& sub = host.worldObjects[16];
        sub.doorLockOrGroupBitmask = 1;
        sub.collisionMask = 3;
        sub.collisionRadiusXZ = 62;
        sub.collisionRadiusY = 50;
        host.controlledVehicleSlot = 16;
        host.tickCount = 1;
        int reached = 0;
        bool wideGap = false, switchedGate = false;
        constexpr std::array<std::array<std::int16_t, 2>, 8> drawnRoute{{
            {1150,850}, {2050,625}, {3400,775}, {3900,1350},
            {3975,2750}, {3700,3250}, {2500,3450}, {2800,3600}
        }};
        std::array<bool, drawnRoute.size()> visited{};
        auto legStart = guide;
        std::vector<RawGameObject> legSamples;
        for (int tick = 0; tick < 5000 && guide.health > 0; ++tick)
        {
            std::int16_t dx = 0, dz = 0;
            std::uint16_t obstacle = 0;
            host.QueryCollisionMapNeighborhood(guide.posX, guide.posZ, 2, dx, dz, obstacle, 0x18);
            if (dx != 0 || dz != 0 || obstacle != 0)
            {
                throw std::runtime_error("Guide crosses submarine-blocking geometry at " +
                    std::to_string(guide.posX) + "," + std::to_string(guide.posZ));
            }
            Check(guide.posY >= host.GetTerrainFloorHeight(guide.posX, 0, guide.posZ) + 10,
                "The moving corona must stay above the terrain, including inside the descending tunnel.");
            Check(guide.posZ >= 575, "The guide must follow the drawn southern curve, not detour to the southern buoy.");
            for (std::size_t index = 0; index < drawnRoute.size(); ++index)
            {
                const auto x = guide.posX - drawnRoute[index][0];
                const auto z = guide.posZ - drawnRoute[index][1];
                visited[index] = visited[index] || x * x + z * z <= 75 * 75;
            }
            if (guide.generalPurpose1 == 0)
            {
                ++reached;
                wideGap |= guide.posX <= 1750 && guide.posZ >= 1600 && guide.posZ <= 2050;
                for (const auto& sample : legSamples)
                {
                    const auto cross = (guide.posX - legStart.posX) * (sample.posZ - legStart.posZ) -
                        (guide.posZ - legStart.posZ) * (sample.posX - legStart.posX);
                    Check(std::abs(cross) <= std::abs(guide.posX - legStart.posX) +
                        std::abs(guide.posZ - legStart.posZ),
                        "The guide must fly on a straight line between waypoints, within integer rounding.");
                }
                legSamples.clear();
                legStart = guide;
                sub.posX = guide.posX;
                sub.posY = static_cast<std::int16_t>(guide.posY - 45);
                sub.posZ = guide.posZ;
                if (guide.posX == 3050 && guide.posZ == 3250)
                {
                    Check(host.FindCollidingObject(sub) == 61,
                        "The guide must not steal the hidden tunnel switch's contact.");
                    host.DamageObject(host.worldObjects[61], 0);
                    Check(host.worldObjects[62].generalPurpose2 == 3,
                        "The finer route must pass through the switch that unlocks the final gate.");
                    switchedGate = true;
                }
            }
            const auto previous = guide;
            UpdateObject(guide, host);
            const auto stepX = guide.posX - previous.posX;
            const auto stepY = guide.posY - previous.posY;
            const auto stepZ = guide.posZ - previous.posZ;
            Check(stepX * stepX + stepY * stepY + stepZ * stepZ <= 400,
                "The guide must travel visibly at bounded speed rather than teleporting.");
            legSamples.push_back(guide);
        }
        Check(guide.health == 0 && reached >= 60 && wideGap && switchedGate &&
            std::all_of(visited.begin(), visited.end(), [](bool value) { return value; }) &&
            guide.posX == 3050 && guide.posZ == 3830,
            "One guide must follow the user's drawn curve through the switch and gate, then retire.");
        std::cout << "Submarine guide: " << reached <<
            " waypoints, native-clear moving segments, wider initial gap and hidden switch contact passed.\n";
        Host restored(assets);
        restored.LoadGame(host.CaptureSaveGame("Guide finished"));
        Check(restored.worldObjects[142].health == 0,
            "Completing the route must remain completed after loading a save.");
    }

    void TestUnderwaterMist(const std::filesystem::path& assets)
    {
        Host host(assets);
        host.IsolateSubmarine();
        auto& sub = host.worldObjects[16];
        HandlePlayerObjectInteraction(sub, host);
        sub.modelFrame2 = 2;
        Input input;
        int slot = 0;
        for (int tick = 0; tick < 300 && slot == 0; ++tick)
        {
            host.Tick({0,1}, input);
            for (int index = 2; index <= 164; ++index)
            {
                if (host.worldObjects[index].health > 0 &&
                    host.worldObjects[index].behavior == BehaviorType::UnderwaterMistParticle) { slot = index; break; }
            }
        }
        Check(slot != 0 && host.failures == 0, "The occupied submarine must emit modern underwater mist.");
        auto& mist = host.worldObjects[slot];
        const auto initial = mist;
        const auto dx = mist.posX - sub.posX, dz = mist.posZ - sub.posZ;
        Check(dx * dx + dz * dz >= 80 * 80 && dx * dx + dz * dz <= 175 * 175 &&
            dx * host.worldObjects[1].velocityX + dz * host.worldObjects[1].velocityZ > 0 &&
            mist.posY >= host.GetTerrainFloorHeight(mist.posX, 0, mist.posZ) + 20,
            "Mist must spawn a short distance ahead of the actual view and above the terrain.");
        Check(mist.modelId == 39 && mist.modelAnim == 3 && mist.animFrame == mist.modelFrame2 &&
            mist.collisionMask == 0 && mist.blendWeightOrSpriteOpacity == 0 &&
            std::none_of(host.worldObjects.begin(), host.worldObjects.end(), [](const auto& object)
                { return object.health > 0 && object.behavior == BehaviorType::DriftingParticle; }),
            "The submarine must use noncolliding, initially transparent point clouds instead of morphing gravity dust.");
        host.tickCount = host.frameTickCount = 0;
        UpdateObject(mist, host);
        Check(Same(mist, initial), "Paused mist must not age, move or change opacity.");
        auto batch = initial;
        GameContext batched;
        batched.objectCollisionsEnabled = false;
        batched.tickCount = 90;
        UpdateObject(batch, batched);
        Host restored(assets);
        host.tickCount = 1;
        for (int age = 1; age <= 90; ++age)
        {
            const auto opacity = mist.blendWeightOrSpriteOpacity;
            UpdateObject(mist, host);
            Check(mist.blendWeightOrSpriteOpacity >= 0 && mist.blendWeightOrSpriteOpacity <= 20 &&
                mist.posX == initial.posX && mist.posY == initial.posY && mist.posZ == initial.posZ &&
                mist.velocityY == 0 && mist.animFrame == initial.animFrame && mist.modelFrame2 == initial.modelFrame2,
                "Mist must remain suspended without gravity or morphing and never exceed twenty percent opacity.");
            if (age <= 36) { Check(mist.blendWeightOrSpriteOpacity >= opacity, "Mist must fade in gradually."); }
            if (age >= 67) { Check(mist.blendWeightOrSpriteOpacity <= opacity, "Mist must fade out gradually."); }
            if (age == 18)
            {
                Check(mist.blendWeightOrSpriteOpacity == 10, "Mist must still be halfway through its longer fade-in after eighteen ticks.");
            }
            if (age == 36)
            {
                Check(mist.blendWeightOrSpriteOpacity == 20, "Mist must reach its capped opacity after fading in.");
                restored.LoadGame(host.CaptureSaveGame("Suspended mist"));
                restored.tickCount = 1;
            }
            else if (age > 36)
            {
                UpdateObject(restored.worldObjects[slot], restored);
                Check(Same(mist, restored.worldObjects[slot]), "Saved mist must resume the same fade and lifetime.");
            }
        }
        Check(mist.health == 0 && mist.blendWeightOrSpriteOpacity == 0 && Same(mist, batch),
            "Mist must retire after fading out, including batched ticks with object collisions disabled.");
    }

    void TestParticleHeadroom(const std::filesystem::path& assets)
    {
        Host host(assets);
        host.controlledVehicleSlot = 16;
        host.worldObjects[16].doorLockOrGroupBitmask = 1;
        host.worldObjects[16].modelFrame2 = 2;
        std::fill(std::begin(host.collisionMap->data), std::end(host.collisionMap->data), std::uint8_t{0});
        Input input;
        for (int tick = 0; tick < 6000; ++tick)
        {
            auto& sub = host.worldObjects[16];
            sub.posX = 1950;
            sub.posZ = 2328;
            host.Tick({1,1}, input);
            Check(host.controlledVehicleSlot == 16 && host.failures == 0,
                "The seeded particle-pressure run must keep the submarine controlled without handler failures.");
        }
        Check(host.fallbackCreations == 0, "Navigation hints must leave enough particle slots without using fallback slot 165.");
        Check(host.worldObjects[142].behavior == BehaviorType::SubmarineNavigationHint &&
            host.worldObjects[142].health == 1000, "Particle allocation must preserve the route guide.");
        Host full(assets);
        full.IsolateSubmarine();
        HandlePlayerObjectInteraction(full.worldObjects[16], full);
        full.worldObjects[16].modelFrame2 = 2;
        for (int slot = 2; slot <= 164; ++slot)
        {
            if (slot == 16) { continue; }
            full.worldObjects[slot] = {};
            full.worldObjects[slot].health = 1000;
        }
        for (int tick = 0; tick < 300; ++tick)
        {
            full.worldObjects[16].posX = 1500;
            full.worldObjects[16].posZ = 2500;
            full.Tick({1,1}, input);
        }
        Check(full.fallbackCreations == 0 && full.failures == 0 && full.worldObjects[165].health == 0,
            "A full particle pool must skip cosmetic emissions even without a surviving guide, never using slot 165.");
    }

    void TestCoverage(const std::filesystem::path& assets)
    {
        Host host(assets);
        Input input;
        for (int tick = 0; tick < 30; ++tick)
        {
            const auto result = host.Tick({1,1}, input);
            Check(result.status == GameTickStatus::Advanced && host.failures == 0,
                "The original submarine level must advance without failed object handlers.");
            for (const auto& dispatch : result.objects.value())
            {
                Check(dispatch.status != DispatchStatus::UnimplementedHandler && dispatch.status != DispatchStatus::Failed,
                    "Every authored level-32 behavior must now have an implemented handler.");
            }
        }
    }
}

int main(int argc, char** argv)
{
    try
    {
        if (argc != 2) { throw std::invalid_argument("Expected original assets directory."); }
        const std::filesystem::path assets(argv[1]);
        TestTextureNoise(assets);
        TestFish(assets);
        TestVehicle(assets);
        TestStressAndExit(assets);
        TestWindow(assets);
        TestHeldPole(assets);
        TestNavigationHints(assets);
        TestNavigationRoute(assets);
        TestUnderwaterMist(assets);
        TestParticleHeadroom(assets);
        TestCoverage(assets);
        std::cout << "Submarine level 32 tests passed.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
