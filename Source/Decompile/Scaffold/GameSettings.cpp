#include "GameSettings.h"
#include "StringResources.h"

#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>

namespace Desperabis
{
    bool IsBindableKey(std::uint16_t key)
    {
        return key == 0x08 || key == 0x0d || key == 0x20 || (key >= 0x21 && key <= 0x28) ||
            key == 0x2d || key == 0x2e || key == '0' || (key >= 'A' && key <= 'Z') ||
            (key >= 0x60 && key <= 0x6f && key != 0x6c) ||
            key == 0x72 || key == 0x73 || (key >= 0x76 && key <= 0x7b) ||
            (key >= 0xa0 && key <= 0xa5) || (key >= 0xba && key <= 0xc0) ||
            (key >= 0xdb && key <= 0xde) || key == 0xe2;
    }

    std::string KeyboardKeyName(std::uint16_t key)
    {
        if (!IsBindableKey(key)) { throw std::invalid_argument("Unsupported or reserved keyboard key."); }
        if (key >= 'A' && key <= 'Z') { return std::string(1, static_cast<char>(key)); }
        if (key == '0') { return "0"; }
        if (key >= 0x70 && key <= 0x7b) { return "F" + std::to_string(key - 0x70 + 1); }
        if (key >= 0x60 && key <= 0x69) { return GetString("key_numpad") + " " + std::to_string(key - 0x60); }
        const struct KeyName { int code; std::string_view name; } names[]{
            {0x08,"backspace"},{0x0d,"enter"},{0x20,"space"},{0x21,"page_up"},{0x22,"page_down"},
            {0x23,"end"},{0x24,"home"},{0x25,"left"},{0x26,"up"},{0x27,"right"},{0x28,"down"},
            {0x2d,"insert"},{0x2e,"delete"},{0xa0,"left_shift"},{0xa1,"right_shift"},
            {0xa2,"left_ctrl"},{0xa3,"right_ctrl"},{0xa4,"left_alt"},{0xa5,"right_alt"}};
        for (const auto& [code, name] : names)
        {
            if (key == code) { return GetString("key_" + std::string(name)); }
        }
        // OEM punctuation varies by keyboard language; show its stable ID rather than inventing a label.
        return GetString("key_code") + " " + std::to_string(key);
    }

    void ValidateSettings(const GameSettings& settings)
    {
        if (settings.resolution >= ScreenResolutions.size() || settings.soundVolume > 100 || settings.musicVolume > 100)
        {
            throw std::invalid_argument("Settings contain an invalid resolution or volume.");
        }
        std::set<std::uint16_t> assigned;
        for (const auto key : settings.keys)
        {
            if (!IsBindableKey(key) || !assigned.insert(key).second)
            {
                throw std::invalid_argument("Settings contain unsupported, reserved or duplicate keys.");
            }
        }
    }

    GameSettings DecodeSettings(std::string_view text)
    {
        nlohmann::json json;
        try { json = nlohmann::json::parse(text); }
        catch (const nlohmann::json::exception& error) { throw std::invalid_argument(error.what()); }
        if (!json.is_object() || json.size() != (json.contains("shadows") ? 7 : 6) ||
            (json.contains("shadows") && !json["shadows"].is_boolean()) || !json.contains("version") ||
            !json["version"].is_number_integer() || json["version"] != 1 ||
            !json.contains("fullscreen") || !json["fullscreen"].is_boolean() ||
            !json.contains("keys") || !json["keys"].is_object() || json["keys"].size() != BindingActions.size())
        {
            throw std::invalid_argument("Unrecognized settings.json schema.");
        }
        const auto integer = [&](const nlohmann::json& object, std::string_view field, int maximum)
        {
            if (!object.contains(field) || !object[field].is_number_integer() ||
                object[field] < 0 || object[field] > maximum)
            {
                throw std::invalid_argument("Invalid settings field: " + std::string(field));
            }
            return object[field].get<int>();
        };
        GameSettings settings;
        settings.resolution = static_cast<std::uint8_t>(integer(json, "resolution", 2));
        settings.fullscreen = json["fullscreen"].get<bool>();
        if (json.contains("shadows")) { settings.shadows = json["shadows"].get<bool>(); }
        settings.soundVolume = static_cast<std::uint8_t>(integer(json, "sound_volume", 100));
        settings.musicVolume = static_cast<std::uint8_t>(integer(json, "music_volume", 100));
        for (std::size_t i = 0; i < BindingActions.size(); ++i)
        {
            settings.keys[i] = static_cast<std::uint16_t>(integer(json["keys"], BindingActions[i], 255));
        }
        ValidateSettings(settings);
        return settings;
    }

    std::string EncodeSettings(const GameSettings& settings)
    {
        ValidateSettings(settings);
        nlohmann::json keys = nlohmann::json::object();
        for (std::size_t i = 0; i < BindingActions.size(); ++i) { keys[BindingActions[i]] = settings.keys[i]; }
        return nlohmann::json{{"version",1},{"resolution",settings.resolution},{"fullscreen",settings.fullscreen},
            {"shadows",settings.shadows},{"sound_volume",settings.soundVolume},
            {"music_volume",settings.musicVolume},{"keys",keys}}.dump(2) + "\n";
    }
}
