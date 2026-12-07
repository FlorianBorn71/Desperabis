#include "BehaviorDispatch.h"
#include "GameMath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace Desperabis;

namespace
{
    void Check(bool condition, const char* message)
    {
        if (!condition) { throw std::runtime_error(message); }
    }

    std::int16_t Word(std::int64_t value)
    {
        const auto bits = (value % 65536 + 65536) % 65536;
        return static_cast<std::int16_t>(bits >= 32768 ? bits - 65536 : bits);
    }

    unsigned int Next(std::uint32_t& seed, unsigned int range)
    {
        seed = static_cast<std::uint32_t>((static_cast<std::uint64_t>(seed) * 134775813u + 1) % 4294967296ULL);
        return range == 0 ? 0 : (seed >> 16) % range;
    }

    int Signed(std::uint32_t& seed, int radius)
    {
        const int result = static_cast<int>(Next(seed, static_cast<unsigned int>(2 * radius + 1))) - radius;
        return result == 0 ? radius : result;
    }

    bool Equal(const RawGameObject& first, const RawGameObject& second)
    {
        return std::memcmp(&first, &second, sizeof(first)) == 0;
    }

    void Direction(RawGameObject& object, bool clamped)
    {
        const auto& table = clamped ? ClampedSineTable : SineTable;
        const auto high = [](std::int64_t value)
        {
            return value >= 0 ? value / 65536 : -((-value + 65535) / 65536);
        };
        object.velocityX = Word(high(static_cast<std::int64_t>(table[static_cast<std::uint16_t>(object.winY) % 512]) *
            object.itemValue));
        object.velocityZ = Word(-high(static_cast<std::int64_t>(
            table[(static_cast<std::uint16_t>(object.winY) + 128) % 512]) * object.itemValue));
    }

    RawGameObject Reference(RawGameObject object, std::uint32_t& seed, int ticks, bool collisions,
        std::uint8_t mapValue, std::int16_t listenerX = 0, std::int16_t listenerZ = 0)
    {
        for (int tick = 0; tick < ticks; ++tick)
        {
            if (object.health == 1000)
            {
                if (collisions && (mapValue & 7) != 1)
                {
                    object.posX = Word(object.posX + object.velocityX);
                    object.posZ = Word(object.posZ + object.velocityZ);
                }
                else { object.winY = Word((object.winY + 16) & 511); }
                if (Word(object.generalPurpose1) > 0 && Next(seed, object.generalPurpose1) == 0)
                {
                    auto target = GetVectorAngle(Word(listenerX - object.posX), Word(listenerZ - object.posZ));
                    int current = (static_cast<std::uint16_t>(object.winY) % 512) + 512;
                    while (std::abs(current - target) > 256) { current -= 512; }
                    const int delta = target - current;
                    object.winY = Word(current + std::clamp(delta, -13, 13));
                    Direction(object, true);
                }
                if (Next(seed, 20) == 0) { object.velocityX = 0; object.velocityZ = 0; }
                object.posY = 0;
                if (Next(seed, object.generalPurpose3) == 0)
                {
                    object.winY = Word((object.winY + Signed(seed, 20)) & 511);
                    Direction(object, true);
                    object.generalPurpose3 = 15;
                }
                if (object.velocityX != 0 || object.velocityZ != 0)
                {
                    const auto phase = Word(2LL * object.itemValue * object.itemValue + object.blendWeightOrSpriteOpacity);
                    object.blendWeightOrSpriteOpacity = Word(phase % 200);
                }
                Signed(seed, 1);
                if (object.modelAnim == 1) { Next(seed, 300); }
            }
            else if (object.health > 1100)
            {
                object.velocityY = Word(object.velocityY - 1);
                object.posY = Word(object.posY + object.velocityY);
                if (object.posY < 0) { object.posY = 0; object.velocityY = 0; }
                object.blendWeightOrSpriteOpacity = Word(object.blendWeightOrSpriteOpacity + 1);
                if (object.blendWeightOrSpriteOpacity > 0) { object.behavior = BehaviorType::None; }
            }
        }
        return object;
    }

    RawGameObject Fixture()
    {
        RawGameObject object;
        object.behavior = BehaviorType::RatAndSnake;
        object.health = 1000;
        object.posX = 1500;
        object.posZ = 2000;
        object.posY = 17;
        object.itemValue = 3;
        object.velocityX = 3;
        object.generalPurpose3 = 0;
        return object;
    }

    void TestMath()
    {
        Check(GetVectorAngle(0, 0) == 256 && GetVectorAngle(0, 1) == 256 &&
            GetVectorAngle(0, -1) == 0 && GetVectorAngle(1, 0) == 128 &&
            GetVectorAngle(-1, 0) == 384 && GetVectorAngle(1, 1) == 192 &&
            GetVectorAngle(1, -1) == 64 && GetVectorAngle(-1, 1) == 320 &&
            GetVectorAngle(-1, -1) == 448 && GetVectorAngle(32767, -32768) == 448,
            "Vector angle axes/quadrants or signed ABS overflow differ.");
        for (int bits = 0; bits < 65536; ++bits)
        {
            std::int16_t vectorX = 0;
            std::int16_t vectorZ = 0;
            GetDirectionDisplacement(vectorX, vectorZ, Word(bits), 10000);
            Check(GetVectorAngle(vectorX, vectorZ) == bits % 512,
                "Vector-angle conversion failed to recover an ordinary-table direction.");
            for (int targetBits : { 0, 1, 128, 255, 256, 511, 32767, 65535 })
            {
                auto current = Word(bits);
                auto target = Word(targetBits);
                NormalizeAnglePair(current, target);
                int expected = (bits % 512) + 512;
                while (std::abs(expected - targetBits % 512) > 256) { expected -= 512; }
                Check(current == expected && target == targetBits % 512, "Angle pair normalization differs.");
            }
            for (int speed : { -32768, -1, 0, 1, 3, 32767 })
            {
                RawGameObject expected;
                expected.winY = Word(bits);
                expected.itemValue = Word(speed);
                Direction(expected, true);
                std::int16_t x = 0;
                std::int16_t z = 0;
                GetClampedDirectionDisplacement(x, z, Word(bits), Word(speed));
                Check(x == expected.velocityX && z == expected.velocityZ, "Clamped direction multiplication differs.");
            }
            GameContext context;
            context.randomSeed = static_cast<std::uint32_t>(bits);
            auto seed = context.randomSeed;
            Next(seed, 0);
            Check(context.Random(0) == 0 && context.randomSeed == seed, "Native zero-bound RNG behavior differs.");
        }
    }

    void TestMovement()
    {
        auto level = CreateDummyLevel();
        GameContext context;
        context.level = &level;
        context.collisionMap = level.collisionMap.get();
        const std::array<std::int16_t, 9> health{ 999, 1000, 1001, 1100, 1101, 32767, -1, 0, 1000 };
        const std::array<std::uint16_t, 5> steer{ 0, 1, 70, 32768, 65535 };
        const std::array<std::uint16_t, 4> wander{ 0, 1, 15, 65535 };
        for (unsigned int sample = 0; sample < 65536; ++sample)
        {
            auto object = Fixture();
            object.health = health[sample % health.size()];
            object.generalPurpose1 = steer[sample % steer.size()];
            object.generalPurpose3 = wander[(sample / steer.size()) % wander.size()];
            object.winY = Word(sample);
            object.blendWeightOrSpriteOpacity = Word(sample * 7);
            object.modelAnim = static_cast<std::uint8_t>(sample % 3);
            object.velocityY = Word(sample);
            object.renderPlacementMode = 0xa5;
            object.generalPurpose2 = 0xdead;
            object.behaviorParameter = 1;
            object.spriteScale = 3;
            context.tickCount = static_cast<std::int16_t>(sample % 5);
            context.randomSeed = sample * 65537u;
            context.objectCollisionsEnabled = sample % 2 != 0;
            const std::uint8_t value = (sample & 2) != 0 ? 1 : 0;
            // Both patterns have no masked obstacle bits; the 3x3 query returns no correction.
            if (sample % 4 == 0 || sample % 4 == 2)
            {
                std::fill(std::begin(level.collisionMap->data), std::end(level.collisionMap->data), value);
            }
            context.soundListenerX = Word(sample * 3);
            context.soundListenerZ = Word(sample * 11);
            auto seed = context.randomSeed;
            const auto expected = Reference(object, seed, context.tickCount, context.objectCollisionsEnabled,
                value, context.soundListenerX, context.soundListenerZ);
            const auto result = Function_RatAndSnake(object, context);
            Check(result.status == DispatchStatus::ExecutedCase && result.moduleOffset == 0x15ef &&
                result.behavior == BehaviorType::RatAndSnake && Equal(object, expected) && context.randomSeed == seed,
                "Rat/snake movement, health gate, fields or RNG sequence differ from instruction oracle.");
        }
        auto object = Fixture();
        context.tickCount = 32767;
        object.health = 1101;
        context.randomSeed = 123;
        auto expectedSeed = context.randomSeed;
        const auto maximumExpected = Reference(object, expectedSeed, 32767, true, 0);
        Function_RatAndSnake(object, context);
        Check(Equal(object, maximumExpected) && context.randomSeed == expectedSeed,
            "Maximum-tick alternate-health path must continue after behavior changes.");
        object = Fixture();
        context.tickCount = 0;
        context.level = nullptr;
        context.collisionMap = nullptr;
        const auto before = object;
        const auto seed = context.randomSeed;
        Function_RatAndSnake(object, context);
        Check(Equal(before, object) && seed == context.randomSeed, "Zero-tick rat/snake must do no local work.");
    }

    void TestNeighborhoodAndFallback()
    {
        class MessageContext final : public GameContext
        {
        public:
            std::string userMessage;
            std::int16_t userMessageTicks = 0;
            void PromptUserMessage(std::string_view text, std::int16_t duration) override
            {
                userMessage = text;
                userMessageTicks = duration;
            }
        };
        auto level = CreateDummyLevel();
        MessageContext context;
        context.level = &level;
        context.collisionMap = level.collisionMap.get();
        for (int pattern = 0; pattern < 512; ++pattern)
        {
            std::fill(std::begin(level.collisionMap->data), std::end(level.collisionMap->data), std::uint8_t{ 0 });
            int sumX = 5;
            int sumZ = -7;
            int bit = 0;
            for (int x = -1; x <= 1; ++x)
            {
                for (int z = -1; z <= 1; ++z, ++bit)
                {
                    if ((pattern & (1 << bit)) == 0) { continue; }
                    level.collisionMap->data[(162 - (80 + z)) * 200 + 55 + x] = 0x38;
                    sumX -= x * 4;
                    sumZ -= z * 4;
                }
            }
            std::int16_t x = 5;
            std::int16_t z = -7;
            std::uint16_t center = 123;
            context.QueryCollisionMapNeighborhood(1487, 2038, 4, x, z, center, 0x38);
            Check(x == ((sumX > 0) - (sumX < 0)) * 4 && z == ((sumZ > 0) - (sumZ < 0)) * 4 &&
                center == ((pattern & 16) != 0 ? 0x38 : 0), "Neighborhood scan/mask/in-out corrections differ.");
        }
        std::fill(std::begin(level.collisionMap->data), std::end(level.collisionMap->data), std::uint8_t{ 0 });
        for (int row = 0; row < 200; ++row) { level.collisionMap->data[row * 200 + 2] = 0x38; }
        for (bool discard : { false, true })
        {
            context.discardBlockedObjects = discard;
            context.tickCount = 1;
            context.randomSeed = 1234;
            auto& object = context.worldObjects[2];
            object = Fixture();
            object.posX = 150;
            object.posZ = 4050;
            object.velocityX = 0;
            object.itemValue = 1;
            context.userMessage.clear();
            Function_RatAndSnake(object, context);
            Check(discard ? object.health == 0 :
                object.behavior == BehaviorType::None && object.blendWeightOrSpriteOpacity == -100 &&
                object.posY == 50,
                "Sixteen failed obstacle retries must take the recovered discard/diagnostic path.");
            if (!discard)
            {
#ifndef NDEBUG
                Check(context.userMessage == "WC-Error Obj 2" && context.userMessageTicks == 50,
                    "Debug must show the blocked-object diagnostic.");
#else
                Check(context.userMessage.empty(), "Release must not show blocked-object debug prompts.");
#endif
            }
        }
    }

    struct Audio : AudioHandler
    {
        unsigned int calls = 0;
        std::uint8_t volume = 0;
        std::uint16_t GetSampleCount() const override { return 10; }
        bool IsChannelPlaying(std::size_t) const override { return false; }
        void StopAllSamples() override {}
        void PlaySample(std::size_t, std::uint8_t sample, std::uint8_t value) override
        {
            Check(sample == 4, "Wrong rat/snake sound sample.");
            ++calls;
            volume = value;
        }
    };

    struct ContactFixture
    {
        struct Input final : InputHandler
        {
            int calls = 0;
            bool IsKeyPressed(InputKey) override { ++calls; return false; }
        } input;
        GameContext context;
        explicit ContactFixture(const RawGameObject& object)
        {
            context.worldObjects[2] = object;
            auto& player = context.worldObjects[1];
            player = object;
            player.health = 1000;
            player.collisionMask = 1;
            player.pickupType = PickupType::None;
            context.playerLife = 100 * 65536;
            context.playerHitEffectTicks = 3;
        }
        InteractionResult Contact() { return UpdatePlayerInteraction(context, input); }
    };

    void TestContactDamage()
    {
        for (const auto type : {CollisionType::RatAndSnake, CollisionType::Flies,
            CollisionType::AttachableDamageObject})
        {
            RawGameObject object{};
            object.health = 1000;
            object.collisionType = type;
            object.collisionMask = 3;
            object.collisionRadiusXZ = object.collisionRadiusY = 10;
            for (int damage = 0; damage <= 255; ++damage)
            {
                object.behaviorParameter = static_cast<std::uint8_t>(damage);
                for (int suppression = 0; suppression < 3; ++suppression)
                {
                    ContactFixture f(object);
                    f.context.playerLifeDeltaSuppressed = suppression == 1 ? 1 : 0;
                    f.context.DEBUG_noPlayerCollision = suppression == 2;
                    f.context.tickCount = 17;
                    const auto life = f.context.playerLife;
                    const auto result = f.Contact();
                    const auto expected = suppression == 2 && damage > 0 ? f.context.playerLifeMaximum * 65536 :
                        suppression == 0 ? std::max(0, life - 29491 * damage) : life;
                    Check(f.context.playerLife == expected &&
                        result.status == (damage == 0 ? InteractionStatus::NoEffect : InteractionStatus::Applied) &&
                        f.context.playerHitEffectTicks == (damage == 0 ? 3 : 8),
                        "Rat/snake, fly and attached-part contacts must apply byte-52 damage once per update through shared suppression/clamping.");
                    Check(f.input.calls == 0 && f.context.playerCollisionSlot == 2 &&
                        Equal(f.context.worldObjects[2], object) && f.context.worldObjects[1].health == 1000,
                        "Contact damage must require no Enter press and must not mutate enemy state or player object health.");
                    if (expected == 0)
                    {
                        Check(f.context.positionalSoundsSuppressed && f.context.worldObjects[1].velocityZ == 400,
                            "Lethal contact must enter the shared player-death state.");
                    }
                }
            }
            object.behaviorParameter = 1;
            for (int gate = 0; gate < 4; ++gate)
            {
                ContactFixture f(object);
                auto& source = f.context.worldObjects[2];
                if (gate == 0) { source.health = 0; }
                else if (gate == 1) { f.context.objectCollisionsEnabled = false; }
                else if (gate == 2) { source.collisionMask = 0; }
                else { source.posX = 1000; }
                const auto life = f.context.playerLife;
                Check(f.Contact().status == InteractionStatus::NoEffect && f.context.playerLife == life &&
                    f.context.playerHitEffectTicks == 3, "Removed, collision-disabled, masked or distant objects must not damage the player.");
            }
        }
    }

    void TestOriginalContacts(const std::filesystem::path& directory)
    {
        int rats = 0, flies = 0, tentacles = 0;
        for (const auto level : {12, 13, 14, 16, 19, 21, 22})
        {
            std::ifstream input(directory / ("OBJPOS" + std::to_string(level) + ".DAT"), std::ios::binary);
            Check(static_cast<bool>(input), "Cannot open original contact-damage fixture.");
            RawGameObject object{};
            while (input.read(reinterpret_cast<char*>(&object), sizeof(object)))
            {
                if (object.health <= 999 ||
                    (object.collisionType != CollisionType::RatAndSnake && object.collisionType != CollisionType::Flies &&
                        object.collisionType != CollisionType::AttachableDamageObject))
                {
                    continue;
                }
                if (object.collisionType == CollisionType::RatAndSnake) { ++rats; }
                else if (object.collisionType == CollisionType::Flies) { ++flies; }
                else { ++tentacles; }
                ContactFixture f(object);
                const auto life = f.context.playerLife;
                const auto damage = 29491 * object.behaviorParameter;
                Check(f.Contact().status == (damage == 0 ? InteractionStatus::NoEffect : InteractionStatus::Applied) &&
                    f.context.playerLife == life - damage && f.context.playerHitEffectTicks == (damage == 0 ? 3 : 8),
                    "Original contacts must preserve authored damage, including harmless first-sewer tentacles.");
                f.Contact();
                Check(f.context.playerLife == life - 2 * damage,
                    "Continued overlap must apply damage again on the next interaction update.");
            }
            Check(input.eof() && input.gcount() == 0, "Partial original contact-damage object record.");
        }
        Check(rats == 34 && flies == 2 && tentacles == 91,
            "Expected 34 rats/snakes, two flies and all 91 original tentacles in the audited levels.");
    }

    void TestSoundAndAssets(const std::filesystem::path& directory)
    {
        auto level = CreateDummyLevel();
        GameContext context;
        context.level = &level;
        context.collisionMap = level.collisionMap.get();
        context.tickCount = 1;
        context.soundEffectsLoaded = true;
        context.soundEffects[16].sampleCount = 1;
        context.soundEffects[16].samples[0] = 4;
        Audio audio;
        context.audioHandler = &audio;
        context.soundListenerX = 1500;
        context.soundListenerZ = 2000;
        for (unsigned int seed = 0; seed < 1024; ++seed)
        {
            auto& object = context.worldObjects[2];
            object = Fixture();
            object.modelAnim = 1;
            context.randomSeed = seed;
            Function_RatAndSnake(object, context);
        }
        Check(audio.calls > 0 && audio.volume == 255 && context.soundChannelSources[3] == 2,
            "Animation-1 rat/snake sound must use effect 17 and the object source slot.");
        context.audioHandler = nullptr;
        context.soundEffectsLoaded = false;
        int count = 0;
        for (const auto& file : std::filesystem::directory_iterator(directory))
        {
            const auto name = file.path().filename().string();
            if (name.rfind("OBJPOS", 0) != 0 || file.path().extension() != ".DAT") { continue; }
            std::ifstream input(file.path(), std::ios::binary);
            Check(static_cast<bool>(input), "Cannot open original object table.");
            RawGameObject object;
            while (input.read(reinterpret_cast<char*>(&object), sizeof(object)))
            {
                if (object.behavior != BehaviorType::RatAndSnake) { continue; }
                ++count;
                for (int ticks : { 0, 1, 3 })
                {
                    auto actual = object;
                    context.tickCount = static_cast<std::int16_t>(ticks);
                    context.randomSeed = static_cast<std::uint32_t>(count);
                    auto seed = context.randomSeed;
                    const auto expected = Reference(actual, seed, ticks, true, 0, 1500, 2000);
                    Function_RatAndSnake(actual, context);
                    Check(Equal(actual, expected) && context.randomSeed == seed, "Original rat/snake record differs.");
                }
            }
            Check(input.eof() && input.gcount() == 0, "Partial original object record.");
        }
        Check(count == 40, "Expected all 40 original rat/snake records.");
        std::cout << "PASS: all 40 original rat/snake records with explicit dummy geometry/map.\n";
    }
}

int main(int argc, char** argv)
{
    try
    {
        Check(argc == 2, "Expected original level directory.");
        TestMath();
        TestMovement();
        TestNeighborhoodAndFallback();
        TestContactDamage();
        TestOriginalContacts(argv[1]);
        TestSoundAndAssets(argv[1]);
        std::cout << "PASS: rat/snake gates, RNG, movement, sound, health transition and shared rat/snake/fly/tentacle contact damage.\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
