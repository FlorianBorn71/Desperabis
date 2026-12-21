#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace Desperabis
{
    struct ScreenResolution { int width, height; };
    inline constexpr std::array<ScreenResolution, 3> ScreenResolutions{{
        {960, 640}, {1440, 960}, {1920, 1280}}};
    // Stable keyboard IDs matching Win32 virtual keys; no platform API is required by the core.
    inline constexpr std::array<std::string_view, 14> BindingActions{
        "forward", "backward", "turn_left", "turn_right", "strafe_left", "strafe_right",
        "crouch", "jump", "look_up", "look_down", "center_look", "attack", "interact", "swap_hands"};

    struct GameSettings
    {
        std::uint8_t resolution = 0;
        bool fullscreen = false;
        bool shadows = true;
        std::uint8_t soundVolume = 100, musicVolume = 100;
        std::array<std::uint16_t, BindingActions.size()> keys{
            0x26, 0x28, 0x25, 0x27, 0xa0, 0xa1, 0x22, 0x21, 0x24, 0x23, 0x2e, 0x20, 0x0d, 'H'};
    };

    bool IsBindableKey(std::uint16_t key);
    std::string KeyboardKeyName(std::uint16_t key);
    void ValidateSettings(const GameSettings& settings);
    GameSettings DecodeSettings(std::string_view json);
    std::string EncodeSettings(const GameSettings& settings);
}
