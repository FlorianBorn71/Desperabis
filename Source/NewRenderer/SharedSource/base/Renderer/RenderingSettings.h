#pragma once
#include <DesperabisCommon.h>
#include <Asset/ModelGeometry.h>
#include <optional>

struct FogParameters
{
	Vector3 color = {0,0,0};
	float falloff = 0.f;
	float distanceOffset = 0.f;
	bool affectUnlit = false;
};

// Render-target pixels, measured from the top left; right/bottom are exclusive.
struct ScissorRect
{
	int left, top, right, bottom;
};

/// <summary>
/// Tweakables that control how a scene is rendered.
/// The application owns the instances and passes them into the renderer,
/// so different views (e.g. main view and map view) can use different settings.
/// </summary>
struct RenderingSettings
{
public:
	bool useFog = true;
	bool fullbrightRendering = false;
	bool dynamicLights = true;
	bool directionalShadows = false;
	// World-space direction toward the sun, not the direction its rays travel.
	Vector3 shadowSunDirection = { 1.f, 1.f, 1.f };
	float shadowDarkness = 0.5f;
	float shadowDepthBias = 0.00002f;
	float shadowRange = 1500.f * DespToFloat;
	float specularAmount = 2.f;
	float specularExponent = 16.f;
	bool renderCoronas = true;
	bool gridVisibility = true;
	float gamma = 1.0f;
	std::optional<FogParameters> fogOverride;
	bool renderSky = true;
	std::optional<Vector4> clearColorOverride;
	// Scissored instances are hidden unless a reveal rectangle is supplied.
	std::optional<ScissorRect> scissorRect;

	/// Needs to be called before anything is loaded
	static void SetRelativeGeometryScaling(float scale);
};
