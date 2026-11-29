#pragma once

#include "GameRuntime.h"
#include "GameSettings.h"

#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace Desperabis
{
    // Original application-state values; unidentified pages retain their numeric identities.
    enum class MenuPage : std::uint16_t
    {
        Gameplay = 0,
        MainMenu = 1,
        Settings = 2,
        Configuration = 3,
        ChapterSelection = 4,
        UnidentifiedPage5 = 5,
        LoadGame = 6,
        SaveGame = 7,
        UnidentifiedPage8 = 8,
        UnidentifiedPage9 = 9,
        Inventory = 10,
        Map = 11,
        Presentation20 = 20,
        AlternateMainMenu = 21,
        Presentation22 = 22,
        Presentation23 = 23,
        Presentation25 = 25,
        CastleIntroduction = 26,
        Presentation31 = 31,
        Presentation32 = 32,
        Presentation33 = 33,
        ReturnToGameplay = 99,
        Dialog100 = 100,
        Dialog101 = 101,
        ResourcePresentationFirst = 200,
        ResourcePresentationLast = 299,
        CodeBook = 300, // Host modal for the native blocking book reader, not a DOS page number.
        StoryBook = 301,
        KeyboardLayout = 302,
        KeyboardSetup = 303,
        DisplayConfirmation = 304,
        Quit = 0xffff
    };

    enum class MainMenuAction : std::int16_t
    {
        Cancel = -2, // Escape command, not a numbered menu entry.
        ResumeGame = -1,
        NewGame = 0,
        LoadGame = 1,
        SaveGame = 2,
        Settings = 3,
        Configuration = 4,
        Quit = 5
    };

    struct ApplicationUpdateResult
    {
        std::optional<GameTickResult> tick;
        GameTickTiming timing{ 0, 0 };
        double worldDeltaSeconds = 0;
    };

    struct UiRectangle
    {
        float x, y, width, height;
    };

    struct UiColor
    {
        std::uint8_t r = 255, g = 255, b = 255, a = 255;
    };

    struct UiFill
    {
        UiRectangle bounds;
        UiColor color;
    };

    enum class UiTextAlignment { Left, Center, Right };
    enum class UiTextLayout { TopAligned, Native, Menu, ViewportTopLeft };

    struct UiText
    {
        float x, y;
        std::string text;
        float scale = 1;
        UiColor color;
        UiTextAlignment alignment = UiTextAlignment::Left;
        UiTextLayout layout = UiTextLayout::TopAligned;
        bool caret = false;
    };

    enum class UiBitmapSource { Hud, LevelSprite, ModelTexture, InventoryIcons, MapPaper, MenuBackground, MenuCursor, TextIllustration, IntroCredits, BookCover, CastleIntroduction };
    enum class UiBitmapLayout { Fit, TopLeft, SpriteAnchor, Center, Stretch };

    struct UiBitmap
    {
        UiRectangle bounds;
        UiBitmapSource source;
        // Animation frames are zero-based; model textures retain their native slot index.
        std::uint8_t assetSlot, animation, frame;
        UiColor color;
        UiBitmapLayout layout = UiBitmapLayout::Fit;
        bool flipHorizontal = false;
        std::uint8_t shade = 0;
    };

    struct UiHealthMeter
    {
        float x, y;
        std::int16_t filledColumns;
    };

    struct UiModel
    {
        UiRectangle bounds;
        std::uint8_t modelId, animation, frame, blendFrame;
        std::int16_t blendWeight;
        DisplayType displayType;
        std::array<std::int16_t, 3> angles;
        std::int16_t depth;
        float focalLength = 128;
        UiColor color;
        std::optional<std::array<std::int16_t, 3>> cameraSpacePosition;
        std::optional<float> projectionCenterY;
    };

    struct UiMap
    {
        UiRectangle bounds;
        bool overview = false;
        float centerColumn = 0, centerRow = 0;
        std::int16_t heading = 0;
        float pixelsPerMapPixel = 2;
    };

    using UiDrawCommand = std::variant<UiFill, UiText, UiBitmap, UiHealthMeter, UiModel, UiMap>;

    struct UiStoryBook
    {
        std::uint64_t generation;
        std::size_t pageIndex;
        double seconds, turn;
        std::vector<UiDrawCommand> current, next;
        bool rigidTurn = false;
    };

    struct ApplicationPresentation
    {
        static constexpr float Width = 360, Height = 240;
        MenuPage page;
        std::vector<UiDrawCommand> commands;
        std::optional<UiStoryBook> story;
        UiColor screenTint;
        float menuContentOpacity = 1.f;
    };

    inline bool UsesMenuBackground(MenuPage page)
    {
        return page == MenuPage::MainMenu || page == MenuPage::AlternateMainMenu ||
            page == MenuPage::ChapterSelection || page == MenuPage::LoadGame ||
            page == MenuPage::SaveGame || page == MenuPage::Settings ||
            page == MenuPage::KeyboardLayout || page == MenuPage::KeyboardSetup ||
            page == MenuPage::DisplayConfirmation;
    }
}
