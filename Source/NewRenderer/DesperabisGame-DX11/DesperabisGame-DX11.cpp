// Desperabis-Game-DX11: minimal DX11 window that loads a level and renders it.
// Game objects are owned and simulated by Desperabis-GameCore (GameContext); the renderer only
// presents the world state after each simulation step and follows the player camera.

#include "pch.h"
#include <GameContext.h>
#include <BehaviorDispatch.h>
#include <GameMath.h>
#include <StringResources.h>
#include "AudioPlayer.h"
#include "ApplicationUi.h"
#include "ApplicationPaths.h"
#include "LightningPresentation.h"

#include <DesperabisCommon.h>
#include <Asset/AssetManager.h>
#include <Asset/Level.h>
#include <Asset/Font.h>
#include <Asset/Palette.h>
#include <DX11/RendererDX11.h>
#include <IO/FileManagerBuiltIn.h>
#include <Renderer/RenderableInstance.h>
#include <Renderer/TextMesh.h>
#include <Renderer/LightSource.h>
#include <Sample/FreeCamera.h>
#include <Sample/LevelScene.h>
#include <Renderer/Camera.h>
#include <Renderer/RenderingSettings.h>
#include <Renderer/VisibilitySettings.h>
#include <GamePlay/GamePlay.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <filesystem>
#include <fstream>

namespace
{
#ifdef _DEBUG
	constexpr bool g_cheatMode = true;
	bool IsShadowDebugKey(UINT key)
	{
		return key == VK_F3 || key == VK_F4 || (key >= VK_F7 && key <= VK_F11);
	}
#else
	constexpr bool g_cheatMode = false;
#endif

	constexpr int g_numObjectSlots = static_cast<int>(std::tuple_size_v<decltype(Desperabis::GameContext::worldObjects)>);
	static_assert(g_numObjectSlots == LevelScene::ObjectSlotCount);
	// OBJPOS has no player record, so the initial view vector is a host choice.
	// GameContext seeds the player heading from it at load and rewrites velocityX/Z from the heading every tick.
	const wchar_t* g_windowClass = L"DesperabisGameDX11Window";
	const wchar_t* g_windowTitle = L"Desperabis (DX11)";

	HWND g_hWnd = nullptr;
	void SetDebugWindowTitle(const std::string& title)
	{
#ifdef _DEBUG
		SetWindowTextA(g_hWnd, title.c_str());
#else
		(void)title;
#endif
	}
	Desperabis::GameSettings g_displaySettings;
	bool g_changingDisplay = false;
	std::array<bool, 256> g_pressedKeyboardKeys{};

	// DX
	ComPtr<ID3D11Device3> g_d3dDevice;
	ComPtr<ID3D11DeviceContext3> g_d3dContext;
	ComPtr<IDXGISwapChain1> g_swapChain;
	ComPtr<ID3D11RenderTargetView1> g_renderTargetView;
	ComPtr<ID3D11DepthStencilView> g_depthStencilView;
	D3D11_VIEWPORT g_viewport = {};

	// Desperabis
	RendererDX11 g_renderer;
	FileManagerBuiltIn g_fileManager;
	NullPhysicsModule g_physics;
	RenderingSettings g_renderSettings;
	bool g_shadowDebugEnabled = true;
	VisibilitySettings g_visSettings{ (uint32_t)GamePlay::VisibilityFilter::NormalRendering };
	ProfilingStats g_profilingStats;
	std::unique_ptr<LevelScene> g_scene;
	std::shared_ptr<TextureAnim> g_fireballFrames;
	std::shared_ptr<TextureAnim> g_hudAnimations;
	std::unique_ptr<FreeCamera> g_freeCam;
	std::shared_ptr<Camera> g_camera;
	class GameAppContext;
	std::unique_ptr<GameAppContext> g_gameCore;
	std::unique_ptr<AudioPlayer> g_audioPlayer;
	std::array<std::shared_ptr<TextureAnim>, 3> g_fontAnimations;
	std::unique_ptr<Font> g_promptFont;
	ApplicationUi g_applicationUi;
	bool g_initialized = false;

	// presentation of the game world, indexed by native slot
	std::array<RenderableInstancePtr, g_numObjectSlots> g_objectInst{};
	RawGameObject g_objectState[g_numObjectSlots] = {};
	RawGameObject g_presentedState[g_numObjectSlots] = {};
	bool g_objectBehaviorCreated[g_numObjectSlots] = {};
	double g_worldTime = 0.0;
	bool g_useFreeCam = false;
	Vector g_playerForward(0.f, 0.f, 1.f, 0.f);

	std::chrono::steady_clock::time_point g_startTime;
	double g_currentTime = 0.0;
	double g_previousTime = 0.0;

	inline void ThrowIfFailed(HRESULT hr)
	{
		if (FAILED(hr))
		{
			throw std::runtime_error("DirectX operation failed (HRESULT " + std::to_string(hr) + ").");
		}
	}

	std::vector<byte> ReadGameFile(const std::wstring& filename);
	std::filesystem::path SaveFilePath(std::uint8_t slot);
	std::filesystem::path SettingsFilePath();
	void ChangeDisplaySettings(const Desperabis::GameSettings& settings);
	void ClearGameObjects();
	void ReportGameCoreError(const char* context, const std::string& error);

	class GameAppContext final : public Desperabis::GameContext
	{
	public:
		void ApplyDisplaySettings(const Desperabis::GameSettings& settings) override
		{
			ChangeDisplaySettings(settings);
		}

		void PreviewSettingsVolumes(std::uint8_t sound, std::uint8_t music) override
		{
			g_audioPlayer->SetSettingsVolumes(sound / 100.f, music / 100.f);
		}

		void WriteSettings(const Desperabis::GameSettings& settings) override
		{
			const auto path = SettingsFilePath();
			auto temporary = path;
			temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
			const auto contents = Desperabis::EncodeSettings(settings);
			std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
			if (!file) { throw std::runtime_error("Cannot create settings.json in the game's user-data directory."); }
			file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
			file.close();
			if (!file || !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			{
				const auto error = GetLastError();
				if (!DeleteFileW(temporary.c_str())) { throw std::runtime_error("Settings write and temporary-file cleanup failed."); }
				throw std::runtime_error("Cannot save settings.json (Windows error " + std::to_string(error) + ").");
			}
		}

		void OnObjectUpdateFailed(int slot, Desperabis::BehaviorType behavior, std::string_view message) override
		{
			const auto* descriptor = Desperabis::FindBehavior(behavior);
			const auto levelNumber = GetLoadedLevelNumber();
			const std::string source = "object update failed [level " +
				(levelNumber ? std::to_string(*levelNumber) : "none") +
				", slot " + std::to_string(slot) + ", behavior " +
				(descriptor ? descriptor->name : std::to_string(static_cast<unsigned int>(behavior))) + "]";
			const std::string error(message);
			ReportGameCoreError(source.c_str(), error);
			const std::string title = "Desperabis (DX11) - " + source + ": " + error;
			SetDebugWindowTitle(title);
		}

		void OnLightFlash(const Desperabis::LightFlash& flash) override
		{
			if (!g_scene) { throw std::logic_error("Light flash requires a scene."); }
			g_scene->FlashLight(Level::DespToPos(flash.position[0], flash.position[1], flash.position[2]),
				{flash.color[0], flash.color[1], flash.color[2]}, flash.fadeInSeconds, flash.fadeOutSeconds,
				flash.radius * DespToFloat);
		}

		void OnFireEmitted(int slot, const std::array<std::int16_t, 3>& position) override
		{
			if (!g_scene) { throw std::logic_error("Fire emission requires a scene."); }
			if (slot == -1) { return; } // Standalone recovery fixtures have no renderer slot.
			RawGameObject state{};
			Desperabis::EncodeGameObject(GetObjectRenderState(slot), state.m_rawBytes, sizeof(state.m_rawBytes));
			g_scene->FireEmitted(slot, state, Level::DespToPos(position[0], position[1], position[2]));
		}

		void OnObjectCreated(int slot) override
		{
			if (!g_scene || !g_scene->m_level) { throw std::logic_error("Object creation requires a loaded scene."); }
			RawGameObject state{};
			state.m_level = g_scene->m_level;
			state.m_objectNumber = slot;
			Desperabis::EncodeGameObject(GetObjectRenderState(slot), state.m_rawBytes, sizeof(state.m_rawBytes));
			g_scene->UpdateObjectPresentation(slot, state, g_objectInst[slot].get());
		}

		void OnObjectDestroyed(int slot) override
		{
			if (!g_scene) { throw std::logic_error("Object destruction requires a scene."); }
			g_scene->RemoveObjectPresentation(slot);
			if (g_objectInst[slot]) { g_scene->RemoveRenderableInstance(g_objectInst[slot]); }
			g_objectInst[slot].reset();
			g_presentedState[slot] = {};
			g_objectBehaviorCreated[slot] = false;
		}

		void OnLightningShown(const Desperabis::LightningFlash& flash) override
		{
			if (!g_scene || !g_camera) { throw std::logic_error("Lightning requires an active scene and camera."); }
			m_lightning.Show(*g_scene, flash, *g_camera);
		}

		void OnLightningHidden() override
		{
			m_lightning.Hide();
		}

		void OnPlayerHealthChanged(std::int32_t, std::int32_t) override
		{
			UpdateHealthBar();
		}

		void OnUnderwaterChanged(bool underwater) override
		{
			m_underwaterView = underwater;
			ApplyPlayerLightMode();
			UpdateHealthBar();
		}

		RenderingSettings GetWorldRenderSettings() const
		{
			auto settings = g_renderSettings;
			settings.directionalShadows = g_shadowDebugEnabled;
			if (g_scene) { g_scene->ApplyDirectionalShadowPolicy(settings, GetSettings().shadows, playerIndoors); }
			else { settings.directionalShadows = false; }
			m_lightning.ApplyShadowDirection(settings);
			settings.renderSky = g_scene ? g_scene->IsSkyVisible() : skyEnabled;
			settings.clearColorOverride = Vector4{0.015f,0.015f,0.015f,0.f};
			settings.scissorRect.reset();
			if (IsCutscenePlaying() && cinematicDepthShade > 0 && g_scene)
			{
				FogParameters fog;
				g_scene->GetFogParams(fog.color, fog.falloff);
				fog.falloff *= 1.f + cinematicDepthShade / 7.f;
				settings.fogOverride = fog;
			}
			if (m_underwaterView)
			{
				settings.fogOverride = FogParameters{
					{0.045f,0.065f,0.055f}, 1.f / (400.f * DespToFloat), 160.f * DespToFloat, true};
				settings.renderSky = false;
				settings.directionalShadows = false;
			}
			return settings;
		}

		void OnPlayerOxygenChanged(std::int32_t previous, std::int32_t current) override
		{
			if (previous / 65536 != current / 65536) { UpdateHealthBar(); }
		}

		float GetHealthBarHeight() const
		{
			const auto* frame = g_hudAnimations->GetFrame(1, 0);
			return (std::min)(g_viewport.Height,
				g_viewport.Width * static_cast<float>(frame->m_height) / frame->m_width) * 0.25f;
		}

		void UpdateHealthBar()
		{
			if (!g_scene || GetRuntimeState() != Desperabis::GameRuntimeState::Ready) { return; }
			if (GetMenuPage() != Desperabis::MenuPage::Gameplay || IsCutscenePlaying()) { ClearHealthBar(); return; }
			if (playerLifeMaximum <= 0) { throw std::logic_error("Health bar requires a positive player-life maximum."); }
			const auto* frame = g_hudAnimations->GetFrame(1, 0);
			const float height = GetHealthBarHeight();
			const float fraction = std::clamp(
				static_cast<float>(playerLife) / (static_cast<float>(playerLifeMaximum) * 65536.f), 0.f, 1.f);
			const auto oxygen = m_underwaterView ? std::optional<float>{
				std::clamp(static_cast<float>(playerOxygen) / PlayerOxygenMaximum, 0.f, 1.f) } : std::nullopt;
			auto meters = ApplicationUi::CreateVitalMeters(*frame,
				{ 0.f, g_viewport.Height - height, g_viewport.Width, height }, fraction, oxygen);
			ClearHealthBar();
			for (const auto& meter : meters) { g_scene->AddTextMeshInstance(meter); }
			m_healthMeters = std::move(meters);
		}

		void ClearHealthBar()
		{
			for (const auto& meter : m_healthMeters) { g_scene->RemoveTextMeshInstance(meter); }
			m_healthMeters.clear();
		}

		void PromptUserMessage(std::string_view text, std::int16_t duration) override
		{
			const auto ticks = text.empty() ? std::int16_t{ 0 } :
				duration < 0 ? Desperabis::WrapSignedWord(-static_cast<std::int32_t>(duration)) : duration;
			if (ticks > 0 && (!m_promptInstance || m_promptText != text))
			{
				auto mesh = g_promptFont->CreateGlyphMesh(text, Color4{ 204,102,0,255 },
					Font::HorizontalAlignment::Center, Font::VerticalAlignment::Center);
				auto instance = std::make_shared<TextMeshInstance>(std::move(mesh));
				RemovePromptMesh();
				g_scene->AddTextMeshInstance(instance);
				m_promptInstance = std::move(instance);
			}
			m_promptText = text;
			m_promptTicks = ticks;
			m_promptBottomAnchored = duration < 0;
			if (IsUserMessageActive()) { UpdatePromptPosition(); }
			else { RemovePromptMesh(); }
		}

		bool IsUserMessageActive() const override { return m_promptTicks > 0; }
		bool IsBottomUserMessageActive() const override { return IsUserMessageActive() && m_promptBottomAnchored; }

		std::int16_t GetSpriteBottom(const Desperabis::RawGameObject& object) const override
		{
			if (!g_scene || !g_scene->m_level) { throw std::runtime_error("Sprite physics requires loaded level assets."); }
			const auto animation = g_scene->m_level->GetLevelInfo().GetTextureAnim(object.modelId);
			const int row = static_cast<int>(object.modelAnim) - 1;
			const int frame = static_cast<int>(object.animFrame) - 1;
			if (!animation || !animation->IsValidFrame(row, frame))
			{
				throw std::runtime_error("Sprite physics references an unavailable animation frame.");
			}
			const auto* image = animation->GetFrame(row, frame);
			return Desperabis::WrapSignedWord(image->m_relY + image->m_height - 1);
		}

		void UpdateUserMessage(std::int16_t ticks)
		{
			if (ticks < 0) { throw std::invalid_argument("Message updates require nonnegative ticks."); }
			if (m_promptTicks > 0)
			{
				m_promptTicks = Desperabis::WrapSignedWord(m_promptTicks - ticks);
				if (m_promptTicks <= 0) { RemovePromptMesh(); }
			}
		}

		void ClearPrompt()
		{
			RemovePromptMesh();
			m_promptText.clear();
			m_promptTicks = 0;
		}

		void UpdatePromptPosition()
		{
			if (m_promptInstance)
			{
				const float scale = (std::min)(2.f, g_viewport.Width /
					(std::max)(1.f, m_promptInstance->GetMesh()->GetExtent().x + 16.f));
				m_promptInstance->SetScale(scale);
				const float y = m_promptBottomAnchored ?
					g_viewport.Height - GetHealthBarHeight() - 16.f -
						m_promptInstance->GetMesh()->GetExtent().y * scale * 0.5f :
					g_viewport.Height * 0.5f;
				m_promptInstance->SetPosition(g_viewport.Width * 0.5f, y);
			}
		}

		void ApplyCheatLoadout()
		{
			using Desperabis::CollisionType;
			using Desperabis::WeaponType;
			struct CheatWeapon
			{
				WeaponType type;
				std::int16_t amount;
			};
			const CheatWeapon weapons[] =
			{
				{ WeaponType::Dagger, 360 },
				{ WeaponType::Sword, 360 },
				{ WeaponType::Crossbow, 10 },
				{ WeaponType::Fireball, (std::numeric_limits<std::int16_t>::max)() },
				{ WeaponType::Electricity, 360 },
				{ WeaponType::Stone, 360 }
			};
			auto items = inventory;
			auto amounts = weaponAmounts;
			std::array<Desperabis::RawGameObject, 32> templates{};
			for (const auto* filename : { "LEVEL\\OBJPOS0.DAT", "LEVEL\\OBJPOS10.DAT", "LEVEL\\OBJPOS50.DAT" })
			{
				const auto bytes = LoadFile(filename);
				constexpr auto recordSize = sizeof(Desperabis::RawGameObject);
				if (bytes.empty() || bytes.size() % recordSize != 0)
				{
					throw std::runtime_error(std::string(filename) + ": invalid cheat weapon templates.");
				}
				for (size_t offset = 0; offset < bytes.size(); offset += recordSize)
				{
					const auto item = Desperabis::DecodeGameObject(bytes.data() + offset, recordSize);
					if (item.health == 1000 && item.collisionType == CollisionType::Weapon &&
						item.itemValue > 0 && static_cast<size_t>(item.itemValue) < templates.size() &&
						templates[item.itemValue].health == 0)
					{
						templates[item.itemValue] = item;
					}
				}
			}
			for (const auto& weapon : weapons)
			{
				const auto id = static_cast<size_t>(weapon.type);
				auto slot = std::find_if(items.begin(), items.end(), [id](const auto& item)
				{
					return item.health == 1000 && item.collisionType == CollisionType::Weapon &&
						item.itemValue == static_cast<std::int16_t>(id);
				});
				if (slot == items.end())
				{
					slot = std::find_if(items.begin(), items.end(), [](const auto& item) { return item.health == 0; });
					if (slot == items.end()) { throw std::runtime_error("Cheat loadout requires six weapon inventory slots."); }
					if (templates[id].health == 0) { throw std::runtime_error("Missing original cheat weapon template."); }
					*slot = templates[id];
				}
				if (weapon.type == WeaponType::Fireball) { slot->generalPurpose1 = static_cast<std::uint16_t>(weapon.amount); }
				amounts[id] = weapon.amount;
			}
			inventory = items;
			weaponAmounts = amounts;
			RefreshWeaponInventory();
		}

	protected:
		std::optional<std::vector<std::uint8_t>> ReadSaveFile(std::uint8_t slot) override
		{
			const auto path = SaveFilePath(slot);
			std::ifstream file(path, std::ios::binary | std::ios::ate);
			if (!file)
			{
				if (!std::filesystem::exists(path)) { return std::nullopt; }
				throw std::runtime_error("Cannot open " + path.filename().string() + ".");
			}
			const auto size = file.tellg();
			if (size < 0 || size > static_cast<std::streamoff>(Desperabis::NativeSaveGame::MaximumSize))
			{
				throw std::runtime_error("Invalid save-file size.");
			}
			std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
			file.seekg(0);
			file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
			if (!file || file.peek() != std::char_traits<char>::eof()) { throw std::runtime_error("Cannot read complete save file."); }
			return bytes;
		}

		void WriteSaveFile(std::uint8_t slot, const std::vector<std::uint8_t>& bytes) override
		{
			const auto path = SaveFilePath(slot);
			std::filesystem::create_directories(path.parent_path());
			auto temporary = path;
			temporary += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
			std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
			if (!file) { throw std::runtime_error("Cannot create temporary save file."); }
			file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
			file.close();
			if (!file || !MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			{
				const auto error = GetLastError();
				if (!DeleteFileW(temporary.c_str()))
				{
					throw std::runtime_error("Save failed; temporary-file cleanup also failed.");
				}
				if (!file) { throw std::runtime_error("Cannot write complete save file."); }
				throw std::runtime_error("Cannot replace save file (Windows error " + std::to_string(error) + ").");
			}
		}

		std::vector<std::uint8_t> LoadFile(std::string_view filename) override
		{
			return ReadGameFile(std::wstring(filename.begin(), filename.end()));
		}

		void LoadLevel(const Desperabis::LevelLoadRequest& request) override
		{
			Desperabis::LevelLoadData data;
			LoadLevelGeometry(request.levelNumber, data);
			LoadLevelObjects(request.levelNumber, data);
			InitializeLevelPlayerSpawn(data);
			const auto* savedData = GetPendingSaveGame();
			std::shared_ptr<Level> savedLevel;
			if (savedData)
			{
				savedLevel = std::make_shared<Level>();
				FORCE_WAIT(savedLevel->LoadSaveGameData(savedData->data(), static_cast<int>(savedData->size())));
			}
			auto scene = std::make_unique<LevelScene>(request.levelNumber, std::move(savedLevel));
			scene->m_createGameObjects = false;
			scene->m_createMapIcons = false;
			FORCE_WAIT(scene->CreateScene());
			ClearPrompt();
			ClearHealthBar();
			ClearGameObjects();
			g_applicationUi.Clear();
			g_scene = std::move(scene);
			g_scene->ConfigureDirectionalShadows(g_renderSettings);
			g_worldTime = 0;
			g_freeCam->JumpTo(g_scene->GetInitialPosition());
			if (g_cheatMode && !savedData && CanApplyWeaponCheatLoadout(request.levelNumber)) { ApplyCheatLoadout(); }
			const auto title = "Desperabis (DX11) - level " + std::to_string(request.levelNumber);
			SetDebugWindowTitle(title);
			if (g_initialized)
			{
				g_previousTime = std::chrono::duration<double>(
					std::chrono::steady_clock::now() - g_startTime).count();
			}
			CompleteLevelLoad(request.id, std::move(data));
			if (g_cheatMode && CanApplyMapCheat(request.levelNumber)) { hasMap = true; }
			ApplyPlayerLightMode();
		}

		void OnFreshLevelLoaded() override
		{
			if (!g_scene || !g_scene->m_level) { throw std::logic_error("Fresh object placement requires a loaded render level."); }
			for (std::size_t slot = 2; slot <= 164; ++slot)
			{
				RawGameObject raw{};
				raw.m_level = g_scene->m_level;
				raw.m_objectNumber = static_cast<int>(slot - 2);
				std::memcpy(raw.m_rawBytes, &worldObjects[slot], sizeof(worldObjects[slot]));
				g_scene->m_level->CorrectInitialObjectPlacement(raw);
				worldObjects[slot].posX = raw.m_rawShorts[6];
				worldObjects[slot].posY = raw.m_rawShorts[7];
				worldObjects[slot].posZ = raw.m_rawShorts[8];
			}
		}

	private:
		LightningPresentation m_lightning;
		void ApplyPlayerLightMode()
		{
			if (!g_scene) { return; }
			if (const auto& light = g_scene->GetPlayerLight())
			{
				light->SetMode(m_underwaterView ? PlayerLight::Mode::Blue : PlayerLight::Mode::Normal);
			}
		}
		void RemovePromptMesh()
		{
			if (m_promptInstance)
			{
				g_scene->RemoveTextMeshInstance(m_promptInstance);
				m_promptInstance.reset();
			}
		}

		std::shared_ptr<TextMeshInstance> m_promptInstance;
		std::vector<std::shared_ptr<TextMeshInstance>> m_healthMeters;
		bool m_underwaterView = false;
		std::string m_promptText;
		std::int16_t m_promptTicks = 0;
		bool m_promptBottomAnchored = false;
	};

	class GameInput final : public Desperabis::InputHandler
	{
	public:
		bool forward = false;
		bool backward = false;
		bool strafeLeft = false;
		bool strafeRight = false;
		bool turnLeft = false;
		bool turnRight = false;
		bool interaction = false;
		bool attack = false;
		bool selectDagger = false;
		bool selectSword = false;
		bool jump = false;
		bool crouch = false;
		bool lookUp = false;
		bool lookDown = false;
		bool centerLook = false;
		std::array<bool, 6> selectOtherWeapons{};
		bool selectBucket = false;
		bool mainMenu = false;
		bool inventory = false;
		bool quickSave = false;
		bool quickLoad = false;
		bool uiUp = false;
		bool uiDown = false;
		bool uiLeft = false;
		bool uiRight = false;
		bool uiConfirm = false;
		bool uiCancel = false;
		bool debugNextLevel = false;
		bool debugNextGamePart = false;
		bool anyKeyPressed = false;
		bool swapHands = false;
		std::optional<std::uint16_t> keyboardKey;

		bool WasAnyKeyPressed() override { return anyKeyPressed; }
		std::optional<std::uint16_t> PressedKeyboardKey() override { return keyboardKey; }

		bool IsKeyPressed(Desperabis::InputKey key) override
		{
			switch (key)
			{
			case Desperabis::InputKey::ForwardKey: return forward;
			case Desperabis::InputKey::BackwardKey: return backward;
			case Desperabis::InputKey::StrafeLeftKey: return strafeLeft;
			case Desperabis::InputKey::StrafeRightKey: return strafeRight;
			case Desperabis::InputKey::TurnLeftKey: return turnLeft;
			case Desperabis::InputKey::TurnRightKey: return turnRight;
			case Desperabis::InputKey::InteractionKey: return interaction;
			case Desperabis::InputKey::AttackKey: return attack;
			case Desperabis::InputKey::SelectDaggerKey: return selectDagger;
			case Desperabis::InputKey::SelectSwordKey: return selectSword;
			case Desperabis::InputKey::JumpKey: return jump;
			case Desperabis::InputKey::CrouchKey: return crouch;
			case Desperabis::InputKey::LookUpKey: return lookUp;
			case Desperabis::InputKey::LookDownKey: return lookDown;
			case Desperabis::InputKey::CenterLookKey: return centerLook;
			case Desperabis::InputKey::SelectCrossbowKey: return selectOtherWeapons[0];
			case Desperabis::InputKey::SelectFireballKey: return selectOtherWeapons[1];
			case Desperabis::InputKey::SelectStoneKey: return selectOtherWeapons[2];
			case Desperabis::InputKey::SelectPlaceableKey: return selectOtherWeapons[3];
			case Desperabis::InputKey::SelectElectricityKey: return selectOtherWeapons[4];
			case Desperabis::InputKey::SelectShovelKey: return selectOtherWeapons[5];
			case Desperabis::InputKey::SelectScytheKey:
			case Desperabis::InputKey::SelectLentilsKey: return false;
			case Desperabis::InputKey::SelectBucketKey: return selectBucket;
			case Desperabis::InputKey::MainMenuKey: return mainMenu;
			case Desperabis::InputKey::InventoryKey: return inventory;
			case Desperabis::InputKey::QuickSaveKey: return quickSave;
			case Desperabis::InputKey::QuickLoadKey: return quickLoad;
			case Desperabis::InputKey::SwapHandsKey: return swapHands;
			case Desperabis::InputKey::UiUpKey: return uiUp;
			case Desperabis::InputKey::UiDownKey: return uiDown;
			case Desperabis::InputKey::UiLeftKey: return uiLeft;
			case Desperabis::InputKey::UiRightKey: return uiRight;
			case Desperabis::InputKey::UiConfirmKey: return uiConfirm;
			case Desperabis::InputKey::UiCancelKey: return uiCancel;
			case Desperabis::InputKey::DebugNextLevelKey: return debugNextLevel;
			case Desperabis::InputKey::DebugNextGamePartKey: return debugNextGamePart;
			case Desperabis::InputKey::Count: break;
			}
			throw std::invalid_argument("Unknown game input key.");
		}
	};

	void CreateWindowSizeDependentResources()
	{
		ID3D11RenderTargetView* nullViews[] = { nullptr };
		g_d3dContext->OMSetRenderTargets(ARRAYSIZE(nullViews), nullViews, nullptr);
		g_renderer.ReleaseWindowSizeDependentResources();
		g_renderTargetView.Reset();
		g_depthStencilView.Reset();
		g_d3dContext->Flush();

		RECT rect;
		GetClientRect(g_hWnd, &rect);
		UINT width = (UINT)__max(1, rect.right - rect.left);
		UINT height = (UINT)__max(1, rect.bottom - rect.top);
		const auto resolution = Desperabis::ScreenResolutions[g_displaySettings.resolution];
		if (g_displaySettings.fullscreen)
		{
			const double aspect = static_cast<double>(width) / height;
			width = static_cast<UINT>(std::ceil((std::max)(static_cast<double>(resolution.width), resolution.height * aspect)));
			height = static_cast<UINT>(std::ceil((std::max)(static_cast<double>(resolution.height), resolution.width / aspect)));
			width += (width - resolution.width) % 2;
			height += (height - resolution.height) % 2;
		}

		if (g_swapChain != nullptr)
		{
			ThrowIfFailed(g_swapChain->ResizeBuffers(2, width, height, DXGI_FORMAT_B8G8R8A8_UNORM, 0));
		}
		else
		{
			ComPtr<IDXGIDevice3> dxgiDevice;
			ThrowIfFailed(g_d3dDevice.As(&dxgiDevice));
			ComPtr<IDXGIAdapter> dxgiAdapter;
			ThrowIfFailed(dxgiDevice->GetAdapter(&dxgiAdapter));
			ComPtr<IDXGIFactory2> dxgiFactory;
			ThrowIfFailed(dxgiAdapter->GetParent(IID_PPV_ARGS(&dxgiFactory)));

			DXGI_SWAP_CHAIN_DESC1 desc = {};
			desc.Width = width;
			desc.Height = height;
			desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
			desc.SampleDesc.Count = 1;
			desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
			desc.BufferCount = 2;
			desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
			desc.Scaling = DXGI_SCALING_STRETCH;
			desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
			ThrowIfFailed(dxgiFactory->CreateSwapChainForHwnd(g_d3dDevice.Get(), g_hWnd, &desc, nullptr, nullptr, &g_swapChain));
			ThrowIfFailed(dxgiFactory->MakeWindowAssociation(g_hWnd, DXGI_MWA_NO_ALT_ENTER));
			ThrowIfFailed(dxgiDevice->SetMaximumFrameLatency(1));
		}

		ComPtr<ID3D11Texture2D1> backBuffer;
		ThrowIfFailed(g_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer)));
		ThrowIfFailed(g_d3dDevice->CreateRenderTargetView1(backBuffer.Get(), nullptr, &g_renderTargetView));

		// typeless + shader resource: the renderer reads depth back for coronas
		CD3D11_TEXTURE2D_DESC1 depthDesc(DXGI_FORMAT_R32_TYPELESS, width, height, 1, 1,
			D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE);
		ComPtr<ID3D11Texture2D1> depthStencil;
		ThrowIfFailed(g_d3dDevice->CreateTexture2D1(&depthDesc, nullptr, &depthStencil));

		CD3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc(D3D11_DSV_DIMENSION_TEXTURE2D, DXGI_FORMAT_D32_FLOAT);
		ThrowIfFailed(g_d3dDevice->CreateDepthStencilView(depthStencil.Get(), &dsvDesc, &g_depthStencilView));

		g_viewport = CD3D11_VIEWPORT(0.0f, 0.0f, (float)width, (float)height);
		if (g_displaySettings.fullscreen)
		{
			g_viewport = CD3D11_VIEWPORT((width - resolution.width) * 0.5f,
				(height - resolution.height) * 0.5f, static_cast<float>(resolution.width), static_cast<float>(resolution.height));
		}
		g_d3dContext->RSSetViewports(1, &g_viewport);
		if (g_gameCore)
		{
			g_gameCore->UpdatePromptPosition();
			g_gameCore->UpdateHealthBar();
		}
	}

	void UpdateProjection()
	{
		if (g_camera != nullptr)
		{
			Matrix4 projMat;
			projMat.CreateProjection(g_viewport.Width / g_viewport.Height);
			g_camera->SetProjectionMatrix(projMat);
		}
		if (g_freeCam != nullptr)
		{
			g_freeCam->SetWindowCenter(g_viewport.Width * 0.5f, g_viewport.Height * 0.5f);
		}
	}

	void ChangeDisplaySettings(const Desperabis::GameSettings& settings)
	{
		Desperabis::ValidateSettings(settings);
		MONITORINFO monitor{sizeof(MONITORINFO)};
		if (!GetMonitorInfoW(MonitorFromWindow(g_hWnd, MONITOR_DEFAULTTONEAREST), &monitor))
		{
			throw std::runtime_error("Cannot determine the current monitor.");
		}
		const auto resolution = Desperabis::ScreenResolutions[settings.resolution];
		RECT bounds{0,0,resolution.width,resolution.height};
		const LONG_PTR style = (settings.fullscreen ? WS_POPUP : WS_OVERLAPPEDWINDOW) |
			(GetWindowLongPtrW(g_hWnd, GWL_STYLE) & WS_VISIBLE);
		if (!settings.fullscreen && !AdjustWindowRect(&bounds, static_cast<DWORD>(style), FALSE))
		{
			throw std::runtime_error("Cannot calculate the selected window size.");
		}
		if (settings.fullscreen) { bounds = monitor.rcMonitor; }
		else
		{
			const int width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
			bounds.left = monitor.rcWork.left + (std::max)(0L, (monitor.rcWork.right - monitor.rcWork.left - width) / 2);
			bounds.top = monitor.rcWork.top + (std::max)(0L, (monitor.rcWork.bottom - monitor.rcWork.top - height) / 2);
			bounds.right = bounds.left + width;
			bounds.bottom = bounds.top + height;
		}
		g_changingDisplay = true;
		SetLastError(0);
		const auto previousStyle = SetWindowLongPtrW(g_hWnd, GWL_STYLE, style);
		const auto styleError = GetLastError();
		if ((!previousStyle && styleError) || !SetWindowPos(g_hWnd, nullptr, bounds.left, bounds.top,
			bounds.right - bounds.left, bounds.bottom - bounds.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED))
		{
			g_changingDisplay = false;
			throw std::runtime_error("Cannot apply the selected display mode.");
		}
		g_displaySettings = settings;
		g_changingDisplay = false;
		if (g_d3dDevice)
		{
			CreateWindowSizeDependentResources();
			UpdateProjection();
		}
	}

	bool InitDX()
	{
		UINT creationFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#if defined(_DEBUG)
		creationFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
		D3D_FEATURE_LEVEL featureLevels[] =
		{
			D3D_FEATURE_LEVEL_12_1,
			D3D_FEATURE_LEVEL_12_0,
			D3D_FEATURE_LEVEL_11_1,
			D3D_FEATURE_LEVEL_11_0,
		};

		ComPtr<ID3D11Device> device;
		ComPtr<ID3D11DeviceContext> context;
		D3D_FEATURE_LEVEL featureLevel;
		HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, 0, creationFlags,
			featureLevels, ARRAYSIZE(featureLevels), D3D11_SDK_VERSION, &device, &featureLevel, &context);
		if (FAILED(hr) && (creationFlags & D3D11_CREATE_DEVICE_DEBUG))
		{
			// SDK layers might not be installed
			creationFlags &= ~D3D11_CREATE_DEVICE_DEBUG;
			hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, 0, creationFlags,
				featureLevels, ARRAYSIZE(featureLevels), D3D11_SDK_VERSION, &device, &featureLevel, &context);
		}
		if (FAILED(hr))
		{
			hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, 0, creationFlags,
				featureLevels, ARRAYSIZE(featureLevels), D3D11_SDK_VERSION, &device, &featureLevel, &context);
		}
		if (FAILED(hr) || FAILED(device.As(&g_d3dDevice)) || FAILED(context.As(&g_d3dContext)))
		{
			return false;
		}

		ComPtr<ID3D11Multithread> contextMultithread;
		if (SUCCEEDED(context.As(&contextMultithread)))
		{
			contextMultithread->SetMultithreadProtected(true);
		}

		CreateWindowSizeDependentResources();
		return true;
	}

	std::vector<byte> ReadGameFile(const std::wstring& filename)
	{
		FileManager& fileManager = FileManager::Instance();
		const std::wstring path = fileManager.FilenameToNative(filename);
		return FORCE_GET(fileManager.ReadDataFuture(path));
	}

	std::filesystem::path SaveFilePath(std::uint8_t slot)
	{
		if (slot < 1 || slot > Desperabis::GameContext::QuickSaveSlot)
		{
			throw std::out_of_range("Unknown save slot.");
		}
		std::array<wchar_t, 32768> executable{};
		const auto length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
		if (length == 0 || length >= executable.size()) { throw std::runtime_error("Cannot locate the game's save directory."); }
		const auto directory = ApplicationPaths::UserDataDirectory(std::filesystem::path(std::wstring(executable.data(), length)));
		return directory / L"SaveGames" / (slot == Desperabis::GameContext::QuickSaveSlot ?
			L"quicksav.spl" : L"STAND" + std::to_wstring(slot) + L".SPL");
	}

	std::filesystem::path SettingsFilePath()
	{
		std::array<wchar_t, 32768> executable{};
		const auto length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
		if (length == 0 || length >= executable.size()) { throw std::runtime_error("Cannot locate settings.json."); }
		return ApplicationPaths::UserDataDirectory(std::filesystem::path(std::wstring(executable.data(), length))) / L"settings.json";
	}

	Desperabis::GameSettings ReadSettings()
	{
		const auto path = SettingsFilePath();
		std::ifstream file(path, std::ios::binary | std::ios::ate);
		if (!file)
		{
			if (!std::filesystem::exists(path)) { return {}; }
			throw std::runtime_error("Cannot open settings.json.");
		}
		const auto size = file.tellg();
		if (size < 0 || size > 65536) { throw std::runtime_error("Invalid settings.json file size."); }
		std::string contents(static_cast<std::size_t>(size), '\0');
		file.seekg(0);
		file.read(contents.data(), static_cast<std::streamsize>(contents.size()));
		if (!file) { throw std::runtime_error("Cannot read complete settings.json."); }
		return Desperabis::DecodeSettings(contents);
	}

	int16_t ToNativeWord(float value)
	{
		return (int16_t)std::clamp(std::lround(value), -32768L, 32767L);
	}

	// inverse of Level::DespToPos
	std::array<int16_t, 3> PosToDesp(const Vector& pos)
	{
		const float invScale = 1.f / DespToFloat;
		const float xofs = (float)Level::tileCenterX * 100.0f + 100.0f;
		const float zofs = 41 * 100.0f - (float)Level::tileCenterY * 100.0f;
		return { ToNativeWord(pos.GetX() * invScale + xofs), ToNativeWord(pos.GetY() * invScale), ToNativeWord(zofs - pos.GetZ() * invScale) };
	}

	void ReportGameCoreError(const char* context, const std::string& error)
	{
		Desperabis::Diagnostics::ReportOnce(context, error);
	}

	std::string DescribeInteraction(const Desperabis::InteractionResult& interaction)
	{
		std::string message;
		switch (interaction.status)
		{
		case Desperabis::InteractionStatus::Applied: message = "Interaction applied"; break;
		case Desperabis::InteractionStatus::NoEffect:
			message = g_gameCore->playerCollisionSlot == 0 ?
				"No interaction target in reach" : "Interaction had no effect (locked, busy, or not pickable)";
			break;
		case Desperabis::InteractionStatus::InventoryFull: message = "Inventory full"; break;
		case Desperabis::InteractionStatus::InactiveObject: message = "Interaction target is inactive"; break;
		case Desperabis::InteractionStatus::UnimplementedHandler: message = "Interaction not implemented"; break;
		}
		const auto slot = g_gameCore->playerCollisionSlot;
		if (slot != 0)
		{
			message += " [slot " + std::to_string(slot) + ", collision type " +
				std::to_string(static_cast<unsigned int>(g_gameCore->GetWorldObjects()[slot].collisionType)) + "]";
		}
		return message;
	}

	void ClearGameObjects()
	{
		g_renderer.SetItemPreview(nullptr, false, {});
		if (g_scene) { g_scene->ClearObjectPresentations(); }
		for (int slot = 0; slot < g_numObjectSlots; slot++)
		{
			if (g_objectInst[slot] != nullptr && g_scene != nullptr)
			{
				g_scene->RemoveRenderableInstance(g_objectInst[slot]);
			}
			g_objectInst[slot].reset();
			g_objectState[slot] = {};
			g_presentedState[slot] = {};
			g_objectBehaviorCreated[slot] = false;
		}
	}

	void UpdateItemPreview()
	{
		g_renderer.SetItemPreview(nullptr, false, {});
		if (g_useFreeCam || g_gameCore->IsCutscenePlaying() ||
			g_gameCore->GetRuntimeState() != Desperabis::GameRuntimeState::Ready ||
			g_gameCore->playerLife <= 0) { return; }
		const auto slot = g_gameCore->playerCollisionSlot;
		if (slot < 2 || slot > 164) { return; }
		const auto& object = g_gameCore->GetWorldObjects().at(slot);
		using Desperabis::CollisionType;
		const bool pickable = object.pickupType != Desperabis::PickupType::None ||
			object.collisionType == CollisionType::Poison || object.collisionType == CollisionType::Medicine ||
			object.collisionType == CollisionType::Gold || object.collisionType == CollisionType::PickableMap;
		const auto& instance = g_objectInst[slot];
		if (object.health <= 0 || !pickable || !instance || !instance->IsValid() || !instance->GetVisible()) { return; }
		const float margin = (std::min)(g_viewport.Width, g_viewport.Height) * 0.02f;
		const float side = (std::min)(g_viewport.Width - margin * 2.f,
			g_viewport.Height - g_gameCore->GetHealthBarHeight() - margin * 2.f) * 0.16f;
		if (side <= 0.f) { return; }
		const float previewBottom = g_gameCore->hasMap ?
			g_viewport.Height - 71.f * (std::min)(g_viewport.Width / 360.f, g_viewport.Height / 240.f) :
			g_viewport.Height - g_gameCore->GetHealthBarHeight();
		const D3D11_VIEWPORT viewport = {
			g_viewport.Width - margin - side,
			previewBottom - margin - side,
			side,side,0.f,1.f };
		const GamePlay::PropertyAccessorBase properties(g_objectState[slot]);
		g_renderer.SetItemPreview(instance, GamePlay::IsSpriteDisplayType(properties.GetDisplayType()), viewport);
	}

	// Copies the world state out of the game context and updates the renderables of changed slots.
	void SyncGameObjects()
	{
		g_scene->SetSkyEnabled(g_gameCore->skyEnabled);
		Level* level = g_scene->m_level;
		const auto* geometry = g_gameCore->GetLevel();
		if (!geometry) { throw std::logic_error("World presentation requires loaded core geometry."); }
		ApplicationUi::SynchronizeLevelGeometry(*level, *geometry,
			[](const char* operation, const char* message)
			{
				ReportGameCoreError(operation, message);
				const std::string title = std::string("Desperabis (DX11) - ") + operation + ": " + message;
				SetDebugWindowTitle(title);
			});
		ApplicationUi::SynchronizeObjectPresentations([&](int slot)
		{
			const auto& object = g_gameCore->GetWorldObjects()[slot];
			if (object.health <= 0) { return; }
			const bool meteor = object.behavior == Desperabis::BehaviorType::Meteor ||
			    object.behavior == Desperabis::BehaviorType::MeteorImpact;
			const bool crystalMask = object.behavior == Desperabis::BehaviorType::TrackFireAnimation &&
			    object.itemValue == 6;
			if (!meteor && !crystalMask && object.behavior != Desperabis::BehaviorType::WitchMouthAnimation) { return; }
			const int target = meteor ? 15 : 12 + object.groupIndexOrLock;
			const auto frame = geometry->trackedTextureFrames.at(target);
			if (frame != 0) { g_scene->SetFireAnimationFrame(target, frame - 1); }
		}, [](int slot, const char* message)
		{
			ReportGameCoreError(("tracked texture update failed [slot " + std::to_string(slot) + "]").c_str(), message);
		});
		ApplicationUi::SynchronizeObjectPresentations([&](int slot)
		{
			RawGameObject& state = g_objectState[slot];
			state.m_level = level;
			state.m_objectNumber = slot;
			Desperabis::EncodeGameObject(g_gameCore->GetObjectRenderState(slot), state.m_rawBytes, sizeof(state.m_rawBytes));
			state.m_rawBytes[48] = 0; // render-list scratch, rewritten every tick
			state.m_rawBytes[49] = 0;
			if (state == g_presentedState[slot])
			{
				return;
			}

			auto inst = g_objectInst[slot];
			const GamePlay::PropertyAccessorBase prop(state);
			if (!prop.Isvalid())
			{
				g_scene->RemoveObjectPresentation(slot);
				if (inst != nullptr)
				{
					g_scene->RemoveRenderableInstance(inst);
					g_objectInst[slot].reset();
				}
				g_presentedState[slot] = state;
				return;
			}

			const bool firstAssignment = inst == nullptr;
			if (firstAssignment)
			{
				inst = std::make_shared<RenderableInstance>(nullptr, (uint32_t)GamePlay::VisibilityFilter::GameObjects);
			}
			Texture* spriteOverride = nullptr;
			const auto& coreObject = g_gameCore->GetWorldObjects().at(slot);
			if (coreObject.behavior == Desperabis::BehaviorType::FireballProjectile)
			{
				const auto frame = coreObject.doorLockOrGroupBitmask == 0 ? 0 : coreObject.doorLockOrGroupBitmask - 1;
				if (!g_fireballFrames || frame < 0 || frame >= static_cast<int>(g_fireballFrames->m_frames.size()))
				{
					throw std::runtime_error("Fireball animation frame is unavailable.");
				}
				spriteOverride = &g_fireballFrames->m_frames[frame];
			}
			level->ApplyRenderProperties(inst, state, spriteOverride);
			g_scene->UpdateObjectPresentation(slot, state, inst.get());

			const GamePlay::BehaviorType behavior = prop.GetBehaviorType();
			if (behavior == GamePlay::BehaviorType::Moon && inst->GetRenderable() != nullptr && inst->m_materialOverride.size() == 1)
			{
				GamePlay::ConvertToMoon(*inst, state);
			}

			if (firstAssignment)
			{
				g_scene->AddRenderableInstance(inst);
				g_objectInst[slot] = inst;
				inst->UpdateGlobalBounds();
			}
			else { g_scene->AssignFireAnimations(*inst); }

			// Scene-wide texture animations, once per slot. The renderer-side
			// game object is not added to the scene, so it does not simulate anything itself.
			if (!g_objectBehaviorCreated[slot] && behavior != GamePlay::BehaviorType::Moon)
			{
				LevelGameObject presentation(g_scene.get(), state);
				presentation.m_renderInst = inst;
				FORCE_WAIT(GamePlay::CreateObjectBehavior(*g_scene, presentation, state));
				g_objectBehaviorCreated[slot] = true;
			}
			g_presentedState[slot] = state;
		}, [](int slot, const char* message)
		{
			g_presentedState[slot] = {};
			if (g_objectInst[slot]) { g_objectInst[slot]->SetVisible(false); }
			g_scene->RemoveObjectPresentation(slot);
			const auto context = "object presentation failed [slot " + std::to_string(slot) + "]";
			ReportGameCoreError(context.c_str(), message);
			const auto title = "Desperabis (DX11) - " + context + ": " + message;
			SetDebugWindowTitle(title);
		});
	}

	void ApplyPlayerCamera()
	{
		const auto playerCam = g_gameCore->GetPlayerCamera();
		Vector pos = Level::DespToPos(playerCam.position[0], playerCam.position[1], playerCam.position[2]);

		// a zero direction is not a valid orientation: keep the previous one
		const auto& dir = playerCam.direction;
		if (dir[0] != 0 || dir[1] != 0 || dir[2] != 0)
		{
			// Present the DOS horizon shift as pitch in the modern perspective camera.
			const float horizontalLength = Vector((float)dir[0], 0.f, (float)dir[2], 0.f).GetLength();
			Vector forward(-(float)dir[0],
				(float)dir[1] + (110.f - playerCam.lookHeight) * horizontalLength / 100.f, (float)dir[2], 0.f);
			if (playerCam.elevationSlope)
			{
				forward.Set(forward.GetX(), -*playerCam.elevationSlope * horizontalLength, forward.GetZ(), 0.f);
			}
			forward.Normalize();
			Vector worldUp(0.f, 1.f, 0.f, 0.f);
			if (worldUp.GetCross(forward).GetLength() > 1e-4f) // looking straight up/down has no defined right vector
			{
				g_playerForward = forward;
			}
		}

		if (const auto camera = g_gameCore->GetRecordedCutsceneCamera())
		{
			pos = Level::DespToPos(0, 0, 0) + Vector(
				static_cast<float>(camera->position[0]) * DespToFloat,
				static_cast<float>(camera->position[1]) * DespToFloat,
				-static_cast<float>(camera->position[2]) * DespToFloat, 0.f);
			const double horizontal = std::cos(camera->pitch);
			g_playerForward = Vector(static_cast<float>(-std::sin(camera->yaw) * horizontal),
				static_cast<float>(std::sin(camera->pitch)), static_cast<float>(std::cos(camera->yaw) * horizontal), 0.f);
		}

		// Same basis as GamePlay::PropertyAccessorPlayer::GetCameraTransform. With the right-handed projection the
		// camera looks along -forward, i.e. along native (velocityX, -velocityZ): the direction the player walks.
		Vector forward = g_playerForward;
		Vector up(0.f, 1.f, 0.f, 0.f);
		Vector right = up.GetCross(forward);
		right.Normalize();
		up = forward.GetCross(right);
		Matrix4 cameraTransform;
		cameraTransform.Create(pos, right, up, forward);
		g_camera->SetCameraTransformMatrix(cameraTransform);
	}

#ifdef _DEBUG
	void ToggleFreeCamera()
	{
		if (g_gameCore->GetRuntimeState() != Desperabis::GameRuntimeState::Ready)
		{
			return;
		}
		g_useFreeCam = !g_useFreeCam;
		if (g_useFreeCam)
		{
			g_freeCam->SetUseGravity(false);
			g_freeCam->JumpTo(g_camera->GetCameraTransformMatrix(0));
			POINT mouse;
			if (GetCursorPos(&mouse) && ScreenToClient(g_hWnd, &mouse))
			{
				g_freeCam->SetWindowCenter(static_cast<float>(mouse.x), static_cast<float>(mouse.y));
			}
		}
		g_gameCore->PromptUserMessage(g_useFreeCam ?
			"Free camera: WASD, Q/E down/up, Shift fast, F return" : "Player camera", 120);
	}
#endif

	FUTURE(void) InitDesperabis()
	{
		RenderingSettings::SetRelativeGeometryScaling(1.f);
		g_fileManager.Initialize();
		g_renderSettings.gridVisibility = true;

		// the renderer must exist before assets can be loaded
		CO_AWAIT g_renderer.Initialize(g_d3dDevice.Get(), g_d3dContext.Get(),
			g_renderTargetView.Get(), g_depthStencilView.Get(), g_viewport);
		CO_AWAIT AssetManager::Instance().Initialize();

		g_promptFont = std::make_unique<Font>();
		g_promptFont->SetSpaceWidth(6.f);
		const std::wstring_view fontFiles[] =
		{
			L"ANIMS\\SCHRIFT0.AN2", L"ANIMS\\SCHRIFT1.AN2", L"ANIMS\\SCHRIFT2.AN2"
		};
		auto fontPalette = std::make_shared<Palette>();
		fontPalette->BuildGrayscale();
		for (size_t i = 0; i < g_fontAnimations.size(); ++i)
		{
			g_fontAnimations[i] = CO_AWAIT AssetManager::Instance().LoadAsset<TextureAnim>(fontFiles[i], fontPalette);
			g_promptFont->AddGlyphs(g_fontAnimations[i].get(), ApplicationUi::FontCharacters[i]);
		}

		g_gameCore = std::make_unique<GameAppContext>();
		g_gameCore->InitializeSettings(g_displaySettings);
		const auto strings = ReadGameFile(L"Strings.json");
		Desperabis::LoadStringResourcesJson(std::string_view(reinterpret_cast<const char*>(strings.data()), strings.size()));
		g_gameCore->LoadGameParts();
		g_fireballFrames = CO_AWAIT AssetManager::Instance().LoadAsset<TextureAnim>(L"ANIMS\\SCHUSS1.AN2");
		g_hudAnimations = CO_AWAIT AssetManager::Instance().LoadAsset<TextureAnim>(L"ANIMS\\AMA_ANI.AN2");
		CO_AWAIT g_applicationUi.Initialize();
		std::vector<std::shared_ptr<const SoundSample>> samples;
		for (int sample = 1; sample <= 129; ++sample)
		{
			samples.push_back(CO_AWAIT AssetManager::Instance().LoadAsset<SoundSample>(
				L"SAMP\\SOUND" + std::to_wstring(sample) + L".SMP"));
		}
		const auto soundTable = CO_AWAIT FileManager::Instance().ReadDataFuture(
			FileManager::Instance().FilenameToNative(L"SAMP\\S_TAB.PRB"));
		g_gameCore->LoadSoundEffects(soundTable.data(), soundTable.size());
		g_audioPlayer = std::make_unique<AudioPlayer>(std::move(samples));
		g_gameCore->PreviewSettingsVolumes(g_displaySettings.soundVolume, g_displaySettings.musicVolume);
		g_gameCore->audioHandler = g_audioPlayer.get();
		if (!g_fireballFrames || g_fireballFrames->m_frames.size() != 10)
		{
			throw std::runtime_error("Expected the original ten-frame SCHUSS1 fireball animation.");
		}
		if (!g_hudAnimations || !g_hudAnimations->IsValidFrame(1, 0) ||
			g_hudAnimations->GetFrame(1, 0)->m_width != 90 || g_hudAnimations->GetFrame(1, 0)->m_height != 2)
		{
			throw std::runtime_error("Expected the original 90x2 AMA_ANI health gradient.");
		}

		g_freeCam = std::make_unique<FreeCamera>();
		g_freeCam->SetUseGravity(false);

		g_camera = Renderer::Instance().GetOrCreateCamera();
		UpdateProjection();

		g_gameCore->screenTransitionsEnabled = true;
		g_gameCore->StartMuseumIntro();
		SyncGameObjects();
		g_gameCore->UpdateHealthBar();

		g_startTime = std::chrono::steady_clock::now();
		g_initialized = true;
	}

	void DeinitDesperabis()
	{
		g_initialized = false;
		g_gameCore->StopAllSoundEffects();
		g_audioPlayer->StopAmbientPlayback();
		g_gameCore->audioHandler = nullptr;
		g_audioPlayer.reset();
		g_gameCore->ClearPrompt();
		g_gameCore->ClearHealthBar();
		g_gameCore->ClearLightningFlashes();
		ClearGameObjects();
		g_applicationUi.Deinitialize();
		g_scene.reset();
		g_promptFont.reset();
		g_fontAnimations = {};
		g_hudAnimations.reset();
		g_freeCam.reset();
		g_camera.reset();
		g_gameCore.reset();

		AssetManager::Instance().Deinitialize();
		g_renderer.Deinitialize();
		g_fileManager.Deinitialize();

		g_renderTargetView.Reset();
		g_depthStencilView.Reset();
		g_swapChain.Reset();
		g_d3dContext.Reset();
		g_d3dDevice.Reset();
	}

	void Update()
	{
		g_profilingStats.m_duration_game = {};
		std::chrono::duration<double> duration = std::chrono::steady_clock::now() - g_startTime;
		g_currentTime = duration.count();
		const double deltaTime = g_currentTime - g_previousTime;
		g_previousTime = g_currentTime;

		const bool hasFocus = GetForegroundWindow() == g_hWnd;
		auto IsKeyPressed = [hasFocus](int key)
		{
#ifdef _DEBUG
			if (hasFocus && g_gameCore->GetMenuPage() == Desperabis::MenuPage::Gameplay &&
				IsShadowDebugKey(static_cast<UINT>(key)))
			{
				return false;
			}
#endif
			return g_pressedKeyboardKeys[key] || (hasFocus && (GetAsyncKeyState(key) & 0x8000) != 0);
		};

		GameInput input;
		static std::array<bool, 256> previousKeys{};
		for (int keyCode = VK_BACK; keyCode < 256; ++keyCode)
		{
			const bool down = IsKeyPressed(keyCode);
			input.anyKeyPressed |= down && !previousKeys[keyCode];
			if (down && !previousKeys[keyCode] && keyCode != VK_SHIFT && keyCode != VK_CONTROL &&
				keyCode != VK_MENU && keyCode != VK_CAPITAL && keyCode != VK_NUMLOCK &&
				keyCode != VK_SCROLL && keyCode != VK_LWIN && keyCode != VK_RWIN && !input.keyboardKey)
			{
				input.keyboardKey = static_cast<std::uint16_t>(keyCode);
			}
			previousKeys[keyCode] = down;
		}
		if (!g_useFreeCam)
		{
			const auto& keys = g_gameCore->GetSettings().keys;
			input.forward = IsKeyPressed(keys[0]);
			input.backward = IsKeyPressed(keys[1]);
			input.turnLeft = IsKeyPressed(keys[2]);
			input.turnRight = IsKeyPressed(keys[3]);
			input.strafeLeft = IsKeyPressed(keys[4]);
			input.strafeRight = IsKeyPressed(keys[5]);
			input.crouch = IsKeyPressed(keys[6]);
			input.jump = IsKeyPressed(keys[7]);
			input.lookUp = IsKeyPressed(keys[8]);
			input.lookDown = IsKeyPressed(keys[9]);
			input.centerLook = IsKeyPressed(keys[10]);
			input.attack = IsKeyPressed(keys[11]) || IsKeyPressed(VK_LBUTTON);
			input.interaction = IsKeyPressed(keys[12]);
			input.swapHands = IsKeyPressed(keys[13]);
			input.selectDagger = IsKeyPressed('1');
			input.selectSword = IsKeyPressed('2');
			input.selectBucket = IsKeyPressed('9');
			for (size_t weapon = 0; weapon < input.selectOtherWeapons.size(); ++weapon)
			{
				input.selectOtherWeapons[weapon] = IsKeyPressed('3' + static_cast<int>(weapon));
			}
		}
		input.mainMenu = IsKeyPressed(VK_F1);
		input.inventory = IsKeyPressed(VK_F2);
		input.quickSave = IsKeyPressed(VK_F5);
		input.quickLoad = IsKeyPressed(VK_F6);
		input.uiUp = IsKeyPressed(VK_UP);
		input.uiDown = IsKeyPressed(VK_DOWN);
		input.uiLeft = IsKeyPressed(VK_LEFT);
		input.uiRight = IsKeyPressed(VK_RIGHT);
		input.uiConfirm = IsKeyPressed(VK_RETURN);
		input.uiCancel = IsKeyPressed(VK_ESCAPE);
#ifdef _DEBUG
		input.debugNextLevel = IsKeyPressed(VK_TAB) && !IsKeyPressed(VK_SHIFT);
		input.debugNextGamePart = IsKeyPressed(VK_TAB) && IsKeyPressed(VK_SHIFT);
#endif
		g_pressedKeyboardKeys.fill(false);

		Desperabis::ApplicationUpdateResult application;
		const auto levelBeforeUpdate = g_gameCore->GetLoadedLevelNumber();
		const auto pageBeforeUpdate = g_gameCore->GetMenuPage();
		const bool cutsceneBeforeUpdate = g_gameCore->IsCutscenePlaying();
		const auto* sceneBeforeUpdate = g_scene.get();
		try
		{
			ProfilingScope _(g_profilingStats.m_duration_game);
			application = g_gameCore->UpdateApplication(deltaTime, input);
		}
		catch (const std::exception& error)
		{
			application = {};
			ReportGameCoreError("application update failed", error.what());
			const std::string title = std::string("Desperabis (DX11) - ") + error.what();
			SetDebugWindowTitle(title);
		}
		try
		{
			if (g_scene.get() != sceneBeforeUpdate || g_gameCore->GetLoadedLevelNumber() != levelBeforeUpdate)
			{
				if (g_gameCore->GetRuntimeState() == Desperabis::GameRuntimeState::Ready)
				{
					SyncGameObjects();
					g_gameCore->UpdateHealthBar();
				}
				else
				{
					g_gameCore->ClearPrompt();
					g_gameCore->ClearHealthBar();
				}
			}
			if (g_gameCore->GetMenuPage() != pageBeforeUpdate ||
				g_gameCore->IsCutscenePlaying() != cutsceneBeforeUpdate)
			{
				g_gameCore->UpdateHealthBar();
			}
			if (application.tick && application.tick->status == Desperabis::GameTickStatus::Advanced)
			{
				const auto& result = *application.tick;
				g_gameCore->UpdateUserMessage(application.timing.frameTicks);
				SyncGameObjects();
				if (input.attack && result.weapon &&
					result.weapon->attack == Desperabis::WeaponActionStatus::UnimplementedWeapon)
				{
					SetDebugWindowTitle("Desperabis (DX11) - this weapon's attack is not recovered yet");
				}
				if (input.interaction && result.interaction)
				{
					const std::string title = "Desperabis (DX11) - " + DescribeInteraction(*result.interaction);
					SetDebugWindowTitle(title);
				}
			}
		}
		catch (const std::exception& error)
		{
			ReportGameCoreError("world presentation update failed", error.what());
			const std::string title = std::string("Desperabis (DX11) - ") + error.what();
			SetDebugWindowTitle(title);
		}
		g_worldTime += application.worldDeltaSeconds;
		if (application.worldDeltaSeconds > 0) { g_scene->Update(application.worldDeltaSeconds); }

		if (!g_useFreeCam && g_gameCore->GetRuntimeState() == Desperabis::GameRuntimeState::Ready)
		{
			ApplyPlayerCamera();
			const auto view = g_gameCore->GetWeaponView();
			const bool firing = view && g_gameCore->selectedWeapon == Desperabis::WeaponType::Electricity &&
				g_gameCore->weaponElectricityFiring && g_gameCore->weaponAmounts[7] > 0;
			const bool sparking = view && g_gameCore->selectedWeapon == Desperabis::WeaponType::Electricity &&
				g_gameCore->weaponElectricitySparking && g_gameCore->weaponAmounts[7] > 0;
			Vector tip(0,0,0);
			if (firing || sparking)
			{
				tip = ApplicationUi::ElectricityTipWorld(*view, *g_scene->m_level, *g_camera, g_viewport);
			}
			g_scene->SetElectricityLight(firing || sparking, tip, sparking);
			if (firing) { ApplicationUi::AlignElectricBolts(*g_gameCore, *g_scene->m_level, g_objectInst, tip); }
			const bool burning = view && view->object.health == 1000 &&
				g_gameCore->selectedWeapon == Desperabis::WeaponType::TrapOrPole &&
				view->object.behavior == Desperabis::BehaviorType::MetalPole &&
				view->object.doorLockOrGroupBitmask == 21;
			g_scene->SetHeldTorchLight(burning, burning ?
				ApplicationUi::HeldTorchTipWorld(*view, *g_scene->m_level, *g_camera, g_viewport) : Vector(0,0,0));
			return;
		}
		g_scene->SetElectricityLight(false, Vector(0,0,0));
		g_scene->SetHeldTorchLight(false, Vector(0,0,0));
		if (application.worldDeltaSeconds == 0) { return; }

		// free camera input
		float forward = 0.f;
		float sideways = 0.f;
		float vertical = 0.f;
		if (hasFocus)
		{
			POINT p;
			if (GetCursorPos(&p) && ScreenToClient(g_hWnd, &p))
			{
				g_freeCam->SetMousePos((float)p.x, (float)p.y);
			}

			const float speedMultiplier = IsKeyPressed(VK_SHIFT) ? 3.f : 1.f;
			if (IsKeyPressed('W')) forward += speedMultiplier;
			if (IsKeyPressed('S')) forward -= speedMultiplier;
			if (IsKeyPressed('A')) sideways -= speedMultiplier;
			if (IsKeyPressed('D')) sideways += speedMultiplier;
			if (IsKeyPressed('Q')) vertical -= speedMultiplier;
			if (IsKeyPressed('E')) vertical += speedMultiplier;
		}

		Level* level = g_scene->IsReady() ? g_scene->m_level : nullptr;
		g_freeCam->SetSpeed(forward, sideways, vertical);
		g_freeCam->Update(application.worldDeltaSeconds, level);
	}

	void Render()
	{
		auto uiSettings = g_renderSettings;
		uiSettings.directionalShadows = g_shadowDebugEnabled && g_gameCore->GetSettings().shadows;
		const auto presentation = g_gameCore->GetApplicationPresentation();
		const auto& tint = presentation.screenTint;
		g_renderer.SetVignette(nullptr, {tint.r,tint.g,tint.b,255});
		if (std::any_of(presentation.commands.begin(), presentation.commands.end(),
			[](const auto& command) {
			    const auto* map = std::get_if<Desperabis::UiMap>(&command);
			    return map && !map->overview;
			}))
		{
			g_applicationUi.UploadCollisionMap(*g_gameCore, g_renderer);
		}
		if (g_scene->IsReady() &&
			(presentation.page == Desperabis::MenuPage::Gameplay || presentation.page == Desperabis::MenuPage::Map))
		{
			const auto& objects = g_gameCore->GetWorldObjects();
			const bool wallMap = std::any_of(objects.begin() + 2, objects.end(), [](const auto& object)
			{
			    return object.health > 0 && object.collisionType == Desperabis::CollisionType::PictureMap;
			});
			if (wallMap || presentation.page == Desperabis::MenuPage::Map)
			{
			    g_applicationUi.UploadGeometryMap(*g_gameCore, g_renderer);
			    for (std::size_t slot = 2; slot < g_numObjectSlots; ++slot)
			    {
			        const auto& object = objects.at(slot);
			        const auto& instance = g_objectInst[slot];
			        if (object.health <= 0 || object.collisionType != Desperabis::CollisionType::PictureMap ||
			            !instance || !instance->GetRenderable()) { continue; }
			        const auto model = g_scene->m_level->GetLevelInfo().GetModelAnim(object.modelId - 30);
			        if (!model) { throw std::runtime_error("Wall-map model bank is unavailable."); }
			        g_applicationUi.ApplyMapMaterial(*instance, *model, g_renderer);
			    }
			}
		}
		g_renderer.ReInitialize(g_renderTargetView.Get(), g_depthStencilView.Get(), g_viewport);

		g_d3dContext->RSSetViewports(1, &g_viewport);
		ID3D11RenderTargetView* const targets[1] = { g_renderTargetView.Get() };
		g_d3dContext->OMSetRenderTargets(1, targets, g_depthStencilView.Get());

		Vector4 clearCol = { 0.05f, 0.06f, 0.08f, 1.f };
		if (presentation.page == Desperabis::MenuPage::Gameplay && g_scene->IsReady())
		{
			clearCol = g_scene->GetClearColor();
		}
		clearCol.x = powf(clearCol.x, g_renderSettings.gamma);
		clearCol.y = powf(clearCol.y, g_renderSettings.gamma);
		clearCol.z = powf(clearCol.z, g_renderSettings.gamma);
		g_d3dContext->ClearRenderTargetView(g_renderTargetView.Get(), &clearCol.x);
		g_d3dContext->ClearDepthStencilView(g_depthStencilView.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

		Renderer::Instance().SetCamera(g_camera);
		Renderer::Instance().SetCurrentTime(g_worldTime);
		g_renderer.SetWeaponDraw({});
		if (presentation.page == Desperabis::MenuPage::Gameplay && g_gameCore->IsBossFallPlaying())
		{
		    g_renderer.SetItemPreview(nullptr, false, {});
		    g_applicationUi.DrawBossFall(g_gameCore->GetBossFallView(), g_renderer, *g_scene->m_level,
		        g_gameCore->GetWorldRenderSettings(), g_profilingStats, g_viewport, g_d3dContext.Get(),
		        g_renderTargetView.Get(), g_depthStencilView.Get());
		    g_renderer.RenderVignette(g_profilingStats);
		    g_profilingStats.Update();
		    g_swapChain->Present(1, 0);
		    return;
		}
		if (presentation.page == Desperabis::MenuPage::Gameplay)
		{
            if (g_scene->IsReady())
            {
                ApplicationUi::SynchronizeSubmarineView(*g_gameCore, *g_scene, g_objectInst, !g_useFreeCam);
            }
			UpdateItemPreview();
			auto worldSettings = g_gameCore->GetWorldRenderSettings();
			if (g_scene->IsReady() && !g_useFreeCam)
			{
				if (const auto weapon = g_gameCore->GetWeaponView())
				{
					worldSettings.scissorRect = ApplicationUi::FoilRevealRect(*weapon, *g_scene->m_level, g_viewport);
					g_renderer.SetWeaponDraw([view = *weapon](const VisibilityResult& world, const RenderingSettings& settings, ProfilingStats& stats)
					{
						g_applicationUi.DrawWeapon(view, g_renderer, *g_scene->m_level, settings,
							stats, g_viewport, g_d3dContext.Get(), g_renderTargetView.Get(), g_depthStencilView.Get(), &world, g_scene.get());
					});
				}
			}
			Renderer::Instance().RenderScene(g_scene.get(), worldSettings, g_visSettings, &g_profilingStats);
			if (!presentation.commands.empty())
			{
				g_applicationUi.Draw(presentation, g_renderer, *g_scene->m_level, *g_promptFont, *g_hudAnimations,
					uiSettings, g_profilingStats, g_viewport, g_d3dContext.Get(),
					g_renderTargetView.Get(), g_depthStencilView.Get());
			}
		}
		else
		{
			g_renderer.SetItemPreview(nullptr, false, {});
			VisibilityResult elements;
			elements.m_mainCamera = g_camera.get();
			g_renderer.RenderSceneElements(elements, g_renderSettings, g_profilingStats);
			g_applicationUi.Draw(presentation, g_renderer, *g_scene->m_level, *g_promptFont, *g_hudAnimations,
				uiSettings, g_profilingStats, g_viewport, g_d3dContext.Get(),
				g_renderTargetView.Get(), g_depthStencilView.Get());
		}
		g_renderer.RenderVignette(g_profilingStats);
		g_profilingStats.Update();

		g_swapChain->Present(1, 0);
	}

	LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
	{
		switch (message)
		{
		case WM_CHAR:
			if (g_gameCore && (wParam == '\b' || wParam >= 32))
			{
				const wchar_t character = static_cast<wchar_t>(wParam);
				char native = 0;
				BOOL substituted = FALSE;
				if (WideCharToMultiByte(437, WC_NO_BEST_FIT_CHARS, &character, 1, &native, 1,
					nullptr, &substituted) == 1 && !substituted)
				{
					g_gameCore->QueueTextInput(std::string_view(&native, 1));
				}
				else { MessageBeep(MB_ICONWARNING); }
			}
			return 0;
		case WM_SIZE:
			if (g_d3dDevice != nullptr && wParam != SIZE_MINIMIZED && !g_changingDisplay)
			{
				CreateWindowSizeDependentResources();
				UpdateProjection();
			}
			return 0;
		case WM_SYSKEYDOWN:
		case WM_KEYDOWN:
#ifdef _DEBUG
			if (g_initialized && g_gameCore->GetMenuPage() == Desperabis::MenuPage::Gameplay &&
				IsShadowDebugKey(static_cast<UINT>(wParam)))
			{
				if (wParam == VK_F7 && (lParam & (1 << 30)) != 0) { return 0; }
				auto& sun = g_renderSettings.shadowSunDirection;
				float azimuth = std::atan2(sun.z, sun.x);
				float elevation = std::atan2(sun.y, std::sqrt(sun.x * sun.x + sun.z * sun.z));
				const float step = 5.f * Math::ToRad;
				if (wParam == VK_F3) { azimuth -= step; }
				if (wParam == VK_F4) { azimuth += step; }
				if (wParam == VK_F8) { elevation += step; }
				if (wParam == VK_F9) { elevation -= step; }
				elevation = std::clamp(elevation, step, 85.f * Math::ToRad);
				sun = {std::cos(azimuth) * std::cos(elevation), std::sin(elevation),
					std::sin(azimuth) * std::cos(elevation)};
				if (wParam == VK_F10) { g_renderSettings.shadowDarkness -= 0.05f; }
				if (wParam == VK_F11) { g_renderSettings.shadowDarkness += 0.05f; }
				g_renderSettings.shadowDarkness = std::clamp(g_renderSettings.shadowDarkness, 0.f, 1.f);
				if (wParam == VK_F7) { g_shadowDebugEnabled = !g_shadowDebugEnabled; }
				const auto message = std::string("Shadows ") + (g_gameCore->GetWorldRenderSettings().directionalShadows ? "on" : "off") +
					"; azimuth " + std::to_string(static_cast<int>(azimuth / Math::ToRad)) +
					"; elevation " + std::to_string(static_cast<int>(elevation / Math::ToRad)) +
					"; darkness " + std::to_string(static_cast<int>(g_renderSettings.shadowDarkness * 100.f + 0.5f)) + "%";
				g_gameCore->PromptUserMessage(message, 120);
				OutputDebugStringA((message + "\n").c_str());
				return 0;
			}
#endif
			if ((lParam & (1 << 30)) == 0)
			{
				auto key = static_cast<UINT>(wParam);
				if (key == VK_SHIFT) { key = MapVirtualKeyW((lParam >> 16) & 255, MAPVK_VSC_TO_VK_EX); }
				else if (key == VK_CONTROL) { key = (lParam & (1 << 24)) ? VK_RCONTROL : VK_LCONTROL; }
				else if (key == VK_MENU) { key = (lParam & (1 << 24)) ? VK_RMENU : VK_LMENU; }
				if (key < g_pressedKeyboardKeys.size()) { g_pressedKeyboardKeys[key] = true; }
			}
#ifdef _DEBUG
			if (wParam == 'F' && (lParam & (1 << 30)) == 0 && g_initialized &&
				g_gameCore->GetMenuPage() == Desperabis::MenuPage::Gameplay &&
				std::find(g_gameCore->GetSettings().keys.begin(), g_gameCore->GetSettings().keys.end(), 'F') ==
					g_gameCore->GetSettings().keys.end())
			{
				ToggleFreeCamera();
			}
			else if (wParam == 'N' && (lParam & (1 << 30)) == 0 && g_initialized &&
				g_gameCore->GetMenuPage() == Desperabis::MenuPage::Gameplay &&
				std::find(g_gameCore->GetSettings().keys.begin(), g_gameCore->GetSettings().keys.end(), 'N') ==
					g_gameCore->GetSettings().keys.end())
			{
				g_gameCore->DEBUG_noPlayerCollision = !g_gameCore->DEBUG_noPlayerCollision;
				g_gameCore->weaponAmounts[7] = 360;
				if (g_gameCore->DEBUG_noPlayerCollision) { g_gameCore->ApplyPlayerLifeDelta(0); }
				g_gameCore->PromptUserMessage(g_gameCore->DEBUG_noPlayerCollision ?
					"Player collision: off" : "Player collision: on", 90);
			}
#endif
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		default:
			return DefWindowProc(hWnd, message, wParam, lParam);
		}
	}
}

int APIENTRY wWinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int nCmdShow)
{
	Desperabis::Diagnostics::SetSink([](const char* message) { OutputDebugStringA(message); });
	WNDCLASSEXW wcex = {};
	wcex.cbSize = sizeof(WNDCLASSEX);
	wcex.style = CS_HREDRAW | CS_VREDRAW;
	wcex.lpfnWndProc = WndProc;
	wcex.hInstance = hInstance;
	wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wcex.lpszClassName = g_windowClass;
	RegisterClassExW(&wcex);

	const auto settingsFailure = [](const char* error)
	{
		ReportGameCoreError("settings load failed", error);
		const std::string message = std::string("Cannot load settings.json; using defaults.\n\n") + error;
		MessageBoxA(nullptr, message.c_str(), "Desperabis settings", MB_ICONWARNING);
	};
	try { g_displaySettings = ReadSettings(); }
	catch (const std::runtime_error& error) { settingsFailure(error.what()); }
	catch (const std::invalid_argument& error) { settingsFailure(error.what()); }
	const auto resolution = Desperabis::ScreenResolutions[g_displaySettings.resolution];
	RECT rect = { 0, 0, resolution.width, resolution.height };
	AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
	g_hWnd = CreateWindowW(g_windowClass, g_windowTitle, WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
		nullptr, nullptr, hInstance, nullptr);
	if (g_hWnd == nullptr)
	{
		return 1;
	}
	try { ChangeDisplaySettings(g_displaySettings); }
	catch (const std::runtime_error& error)
	{
		MessageBoxA(g_hWnd, error.what(), "Desperabis display initialization failed", MB_ICONERROR);
		DestroyWindow(g_hWnd);
		return 1;
	}

	ShowWindow(g_hWnd, nCmdShow);
	UpdateWindow(g_hWnd);

	if (!InitDX())
	{
		MessageBoxW(g_hWnd, L"Failed to create a D3D11 device.", g_windowTitle, MB_ICONERROR);
		return 1;
	}
	try
	{
		FORCE_WAIT(InitDesperabis());
	}
	catch (const std::exception& error)
	{
		MessageBoxA(g_hWnd, error.what(), "Desperabis initialization failed", MB_ICONERROR);
		return 1;
	}

	MSG msg = {};
	while (msg.message != WM_QUIT)
	{
		if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessage(&msg);
			continue;
		}

		if (g_initialized && (!IsIconic(g_hWnd) || g_gameCore->IsDisplayChangePending()))
		{
			try
			{
				Update();
				if (g_gameCore->GetMenuPage() == Desperabis::MenuPage::Quit) { DestroyWindow(g_hWnd); }
				else if (!IsIconic(g_hWnd)) { Render(); }
			}
			catch (const std::exception& error)
			{
				ReportGameCoreError("frame failed", error.what());
				MessageBoxA(g_hWnd, error.what(), "Desperabis frame failed", MB_ICONERROR);
				DestroyWindow(g_hWnd);
			}
		}
		else
		{
			WaitMessage();
		}
	}

	DeinitDesperabis();
	return (int)msg.wParam;
}
