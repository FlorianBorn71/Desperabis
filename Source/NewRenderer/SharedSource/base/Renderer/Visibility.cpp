#include "pch.h"
#include <Renderer/Visibility.h>
#include <Scene/Scene.h>
#include <Renderer/RenderableInstance.h>
#include <Renderer/Renderable.h>
#include <Renderer/Camera.h>
#include <Renderer/LightSource.h>
#include <Renderer/TextMesh.h>
#include <Asset/GridCellArray.h>
#include <cmath>
#include <stdexcept>



void VisibilityResult::Reset()
{
    m_mainCamera = nullptr;
    m_visibleInstances.Reset();
    m_foregroundInstances.Reset();
    m_visibleTextMeshInstances.clear();
#ifdef ENABLE_ADVANCED_RENDERING
    m_hasDirectionalShadow = false;
    m_shadowCasters.clear();
    m_visibileLights.clear();
    m_visibileCoronas.clear();
    m_visibleWater.clear();
    m_anyWaterVisible = false;
#endif
}

const Camera* VisibilityResult::GetMainCamera() const
{
    return m_mainCamera;
}

bool WaterLevelEquals(float l1, float l2)
{
    return fabsf(l1 - l2) < 10.f * DespToFloat;
}

#ifdef ENABLE_ADVANCED_RENDERING
VisibilityResult::VisibleWaterLevel& VisibilityResult::CreateWaterReceiver(bool useReflection, float waterHeight)
{
    for (VisibleWaterLevel& level : m_visibleWater)
    {
        if (level.m_useReflection != useReflection)
            continue;
        if (useReflection && !WaterLevelEquals(level.m_waterHeight, waterHeight))
            continue;
        return level;
    }
    VisibilityResult::VisibleWaterLevel& newInst = m_visibleWater.emplace_back();
    newInst.m_waterHeight = waterHeight;
    newInst.m_useReflection = useReflection;
    return newInst;
}
#endif

void VisibilityResult::VisibleInstances::Reset()
{
    m_visibleTransparencyTypes = TransparencyModeMask::None;
    m_skyInstances.clear();
    m_opaqueInstances.clear();
    m_transparentInstances.clear();
    m_burningInstances.clear();
}

void VisibilityResult::VisibleWaterLevel::Reset()
{
    m_visibleInstancesInMirror.Reset();
    m_waterReceiver.clear();
}

void IVisibilityContext::SortCollection(VisibilityResult::InstanceCollection& list)
{
    if (list.size() > 1)
    {
        // sort list from large hash to small hash
        std::sort(list.begin(), list.end(), [](const VisibilityResult::InstanceAndHash& instA, const VisibilityResult::InstanceAndHash& instB)-> bool
            {
                return instA.m_sortingHash > instB.m_sortingHash;
            });
    }
}


/// <summary>
/// DefaultVisibilityContext
/// </summary>

extern float g_debugValue;

void DefaultVisibilityContext::DetermineVisibleInstances(VisibilityResult& result, VisibilityResult::VisibleInstances& target, const Scene* scene, const Vector& cameraPos, const Frustum& camFrustum, const VisibilityTileGrid* grid, const VisibilitySettings& visSettings, bool collectWaterReceiver)
{
    const uint32_t filterMask = visSettings.filterMask;
    target.m_visibleTransparencyTypes = TransparencyModeMask::None;

    // instance visibility
    VisibilityResult::InstanceCollection& list_o(target.m_opaqueInstances);
    VisibilityResult::InstanceCollection& list_t(target.m_transparentInstances);
    VisibilityResult::InstanceCollection& list_s(target.m_skyInstances);

	auto AddBurningLight = [&](const RenderableInstance* inst, bool performLightVisibleTest)
	{
		if (result.m_visibileLights.size() < m_limits.MaxVisibleLights)
		{
			const BoundingVolume& bounds = inst->GetGlobalBounds();
			Vector center = bounds.GetCenter();
			float radius = bounds.GetSphereRadius() * 2.f;
			if (performLightVisibleTest && !camFrustum.IsSphereVisible(center, radius))
			{
				return;
			}
			Color4 col = { 255,160,50,255 };
			float f = inst->m_fireIntensity;
			float intensity = f * 2.f * (0.7f + 0.4f * sinf(f * 111.f) + 0.15f * sinf(f * 261.f) + 0.07f * cosf(f * 391.f));
			PackedLightSourceParams& lightEntry = result.m_visibileLights.emplace_back();
			lightEntry.SetLight(center.GetX(), center.GetY(), center.GetZ(), radius, col, intensity);
		}
	};


    auto AddInstanceToBuckets = [&](const RenderableInstance* inst, VisibilityResult::VisibleInstances& bucket)
    {
		bucket.m_visibleTransparencyTypes |= inst->GetUsedTransparencyMask();
		// sort into buckets
		if (inst->HasOpaqueMaterials())
		{
			VisibilityResult::InstanceAndHash& entry = bucket.m_opaqueInstances.emplace_back();
			entry.m_instance = inst;
			entry.m_sortingHash = inst->ComputeOpaqueSortingHash();
		}
		if (inst->HasTransparentMaterials())
		{
			VisibilityResult::InstanceAndHash& entry = bucket.m_transparentInstances.emplace_back();
			entry.m_instance = inst;
			entry.m_sortingHash = inst->ComputeTransparentSortingHash(cameraPos);
		}
		if (inst->HasSkyMaterials())
		{
			VisibilityResult::InstanceAndHash& entry = bucket.m_skyInstances.emplace_back();
			entry.m_instance = inst;
			entry.m_sortingHash = inst->ComputeSkySortingHash();
		}
		if (inst->m_fireIntensity > 0.f)
		{
            bucket.m_visibleTransparencyTypes |= TransparencyModeMask::AdditiveBit;
			VisibilityResult::InstanceAndHash& entry = bucket.m_burningInstances.emplace_back();
			entry.m_instance = inst;
			entry.m_sortingHash = inst->ComputeOpaqueSortingHash(); // since flames are all additively rendered, we can as well sort by renderstate
			// add a light source implicitly:
			AddBurningLight(inst, false); //  no need to test visibility since the object itself is visible
		}
#ifdef ENABLE_ADVANCED_RENDERING
		if (collectWaterReceiver && &bucket == &target && inst->HasWaterMaterials())
		{
            const auto& draws = inst->GetRenderable()->m_drawCalls;
            for (int drawIndex = 0; drawIndex < static_cast<int>(draws.size()); ++drawIndex)
            {
                bool useReflection;
                float waterHeight;
                if (!inst->RetrieveWaterProperties(useReflection, waterHeight, drawIndex)) { continue; }
                if (useReflection && cameraPos.GetY() < waterHeight) { useReflection = false; }
                VisibilityResult::VisibleWaterLevel& level = result.CreateWaterReceiver(useReflection, waterHeight);
                VisibilityResult::InstanceAndHash& entry = level.m_waterReceiver.emplace_back();
                entry.m_instance = inst;
                entry.m_sortingHash = inst->ComputeOpaqueSortingHash();
                entry.m_drawCallIndex = drawIndex;
            }
		}
#endif
    };

    const auto& instances = scene->GetRenderableInstances();
    for (const auto inst : instances)
    {
        if (!inst->IsValid() || !inst->GetVisible() || (inst->GetVisibilityFilterMask() & filterMask) == 0)
        {
            continue;
        }
        if (inst->m_foreground && !collectWaterReceiver) { continue; }
        auto& bucket = inst->m_foreground ? result.m_foregroundInstances : target;

        TransparencyModeMask transpMask = inst->GetUsedTransparencyMask();
        if (m_performFrustumClipping && (transpMask & TransparencyModeMask::AllSky) == TransparencyModeMask::None)
        {
            inst->UpdateGlobalBounds();
            const BoundingVolume& bounds = inst->GetGlobalBounds();
            if (grid && !inst->m_foreground && !grid->IsIslandVisible(bounds.m_visibilityIsland))
            {
                continue;
            }
            
            if ((grid != nullptr && !inst->m_foreground && !grid->IsVisible(bounds)) || !camFrustum.IsVolumeVisible(bounds))
            {
                if (inst->m_fireIntensity > 0.f) // even when not visible, fire light may need to be added
                {
                    AddBurningLight(inst.get(), true); // ...with visibility check
                }
                continue;
            }
        }

        // instance is visible...add itself and the sub instances (without further checks)

        if (inst->GetRenderable()->HasOwnDrawcalls() ||
            (inst->m_fireIntensity > 0.f && inst->GetRenderable()->m_numPositions > 0))
        {
            AddInstanceToBuckets(inst.get(), bucket);
        }
        inst->PrepareSubInstancesForRendering();

        // sub instances:
        for (const RenderableInstance& subInst : inst->m_subInstances)
        {
			AddInstanceToBuckets(&subInst, bucket);
        }
    }

    SortCollection(list_o);
    SortCollection(list_t);
    SortCollection(list_s);
    if (collectWaterReceiver)
    {
        SortCollection(result.m_foregroundInstances.m_opaqueInstances);
        SortCollection(result.m_foregroundInstances.m_transparentInstances);
        SortCollection(result.m_foregroundInstances.m_skyInstances);
    }
#ifdef ENABLE_ADVANCED_RENDERING
    if (collectWaterReceiver)
    {
        for (VisibilityResult::VisibleWaterLevel& level : result.m_visibleWater)
        {
            SortCollection(level.m_waterReceiver);
        }
    }
#endif
}

void DefaultVisibilityContext::ComputeResultFor(const Camera* camera, const Scene* scene, VisibilityResult& result, const RenderingSettings& renderSettings, const VisibilitySettings& visSettings, ProfilingStats& out_stats)
{
    result.Reset();
    result.m_scene = scene;
    result.m_mainCamera = camera;
    if (scene == nullptr || !scene->IsReady())
    {
        return;
    }

    if (m_performFrustumClipping)
    {
        camera->BuildFrustum(m_frustum);
    }

    const RenderingSettings& settings = renderSettings;

    double currentTime = scene->GetSceneTime();
    Vector cameraPos = camera->GetCameraPosition();

	const VisibilityTileGrid* grid = nullptr;
	
    if (settings.gridVisibility)
    {
        if (const GridCellArray* srcGrid = scene->GetGrid())
        {
            grid = &result.m_grid;
            result.m_grid.Initialize(*srcGrid);
            result.m_grid.Run(cameraPos, m_frustum, out_stats);
        }
    }

#ifdef ENABLE_ADVANCED_RENDERING
    if (settings.directionalShadows)
    {
        const auto& sun = settings.shadowSunDirection;
        const float lengthSquared = sun.x * sun.x + sun.y * sun.y + sun.z * sun.z;
        if (!std::isfinite(lengthSquared) || lengthSquared < 1e-8f ||
            !std::isfinite(settings.shadowRange) || settings.shadowRange <= 0.f ||
            !std::isfinite(settings.shadowDepthBias) || settings.shadowDepthBias < 0.f ||
            !std::isfinite(settings.shadowDarkness) || settings.shadowDarkness < 0.f || settings.shadowDarkness > 1.f)
        {
            throw std::invalid_argument("Directional shadows require a finite nonzero sun direction, positive range, nonnegative depth bias and darkness in [0,1].");
        }
        const auto direction = XMVector3Normalize(XMVectorSet(sun.x, sun.y, sun.z, 0));
        const float range = settings.shadowRange;
        const auto center = XMVectorSet(cameraPos.GetX(), cameraPos.GetY(), cameraPos.GetZ(), 1);
        const auto eye = XMVectorMultiplyAdd(direction, XMVectorReplicate(range * 2.f), center);
        const auto up = std::fabs(XMVectorGetY(direction)) > 0.95f ?
            XMVectorSet(0, 0, 1, 0) : XMVectorSet(0, 1, 0, 0);
        Matrix4 view, projection;
        view.m_matrix = XMMatrixLookAtRH(eye, center, up);
        projection.m_matrix = XMMatrixOrthographicRH(range * 2.f, range * 2.f, 0.f, range * 4.f);
        // Snap the light-space centre to texels so camera translation does not shimmer.
        const float texel = range * 2.f / 2048.f;
        view.m_matrix.r[3] = XMVectorSet(
            std::round(XMVectorGetX(view.m_matrix.r[3]) / texel) * texel,
            std::round(XMVectorGetY(view.m_matrix.r[3]) / texel) * texel,
            XMVectorGetZ(view.m_matrix.r[3]), 1.f);
        result.m_shadowCamera.SetViewMatrix(view);
        result.m_shadowCamera.SetProjectionMatrix(projection);
        Frustum shadowFrustum;
        result.m_shadowCamera.BuildFrustum(shadowFrustum);
        const auto addCaster = [&](const RenderableInstance& instance)
        {
            if (instance.IsValid() && instance.GetVisible() && !instance.m_foreground &&
                instance.m_renderOrder == RenderOrder::Normal && instance.HasOpaqueMaterials() &&
                instance.GetRenderable()->HasOwnDrawcalls() &&
                (instance.GetVisibilityFilterMask() & visSettings.filterMask) != 0)
            {
                result.m_shadowCasters.push_back({ &instance, instance.ComputeOpaqueSortingHash() });
            }
        };
        // Deliberately independent of the view frustum and indoor visibility grid.
        for (const auto& instance : scene->GetRenderableInstances())
        {
            if (!instance->IsValid() || !instance->GetVisible() || instance->m_foreground ||
                instance->m_renderOrder != RenderOrder::Normal ||
                (instance->GetVisibilityFilterMask() & visSettings.filterMask) == 0) { continue; }
            instance->UpdateGlobalBounds();
            if (!shadowFrustum.IsVolumeVisible(instance->GetGlobalBounds())) { continue; }
            addCaster(*instance);
            instance->PrepareSubInstancesForRendering();
            for (const auto& subInstance : instance->m_subInstances) { addCaster(subInstance); }
        }
        SortCollection(result.m_shadowCasters);
        result.m_hasDirectionalShadow = true;
    }

    // set lightmap:
    result.m_lightmap = scene->GetLightmap().get();

    if (settings.dynamicLights || settings.renderCoronas)
    {

        // light sources
        const std::vector<std::shared_ptr<LightSource>>& lights = scene->GetLightSources();
        for (auto& light : lights)
        {
            light->UpdateGlobalBounds();
            if (settings.dynamicLights
                && result.m_visibileLights.size() < m_limits.MaxVisibleLights
                && m_frustum.IsSphereVisible(light->GetPosition(), light->GetRadius())
                && ((grid == nullptr) || grid->IsVisible(light->GetGlobalBounds())) // for light sources we need to check full bounds
                )
            {
                PackedLightSourceParams& lightEntry = result.m_visibileLights.emplace_back();
                if (!light->FillLightParams(lightEntry))
                {
                    result.m_visibileLights.pop_back();
                }
            }

            float coronaRadius = light->GetEffectiveCoronaSize();
            if (settings.renderCoronas
                && coronaRadius > 0.f
                && result.m_visibileCoronas.size() < m_limits.MaxVisibleLights
                && m_frustum.IsSphereVisible(light->GetPosition(), coronaRadius)
                && ((grid == nullptr) || grid->IsPivotVisible(light->GetGlobalBounds())) // for coronas we need to check the actual tile at pivot
                )
            {
                PackedLightSourceParams& lightEntry = result.m_visibileCoronas.emplace_back();
                if (!light->FillCoronaParams(lightEntry))
                {
                    result.m_visibileCoronas.pop_back();
                }
            }
        }
    }
#endif
   
    // determine visible instances in normal view
    DetermineVisibleInstances(result, result.m_visibleInstances, scene, cameraPos, m_frustum, grid, visSettings, true);

    for (const std::shared_ptr<TextMeshInstance>& textInstance : scene->GetTextMeshInstances())
    {
        if (textInstance != nullptr && textInstance->GetVisible() && textInstance->GetMesh() != nullptr && textInstance->GetMesh()->IsValid())
        {
            result.m_visibleTextMeshInstances.push_back(textInstance.get());
        }
    }

#ifdef ENABLE_ADVANCED_RENDERING
    // water rendering
    result.m_anyWaterVisible = (result.m_visibleInstances.m_visibleTransparencyTypes & TransparencyModeMask::AllWaterReceiver) != TransparencyModeMask::None;
    for (VisibilityResult::VisibleWaterLevel& water : result.m_visibleWater)
    {
        Float4Storage& scroll1(water.m_scrollParams1);
        Float4Storage& scroll2(water.m_scrollParams2);
        float scale = 2.f * DespRelativeInvScaling;
        scroll1.x = scale;
        scroll1.y = scale * 1.7f;
        scroll2.x = scale * 1.31f;
        scroll2.y = scale * 1.91f;

        // scroll ofs:
        scroll1.z = (float)fmod(currentTime * 0.051, 1.0);
        scroll1.w = (float)fmod(currentTime * 0.0191, 1.0);
        scroll2.z = (float)fmod(currentTime * -0.0314, 1.0);
        scroll2.w = (float)fmod(currentTime * 0.04941, 1.0);

        if (water.m_useReflection)
        {
            water.m_mirrorCamera.CreateMirrored(*camera, water.m_waterHeight);
            water.m_mirrorCamera.BuildFrustum(m_mirrorFrustum);
            DetermineVisibleInstances(result, water.m_visibleInstancesInMirror, scene, water.m_mirrorCamera.GetCameraPosition(), m_mirrorFrustum, grid, visSettings, false);
        }
    }
#endif

    static float ambientTweak = 3.f;

    if (settings.fullbrightRendering)
    {
		result.m_ambientColor = { 1,1,1 };
		result.m_ambientNrmlContribution = 0.0f;
    }
    else
    {
        if ((result.m_visibleInstances.m_visibleTransparencyTypes & TransparencyModeMask::SkyOpaqueBit) != TransparencyModeMask::None)
        {
            // outdoor
            result.m_ambientColor = { 0.10f * ambientTweak, 0.14f * ambientTweak, 0.18f * ambientTweak };
            result.m_ambientNrmlContribution = 0.5f;
        }
        else
        {
            // indoor
            result.m_ambientColor = { 0.07f * ambientTweak, 0.06f * ambientTweak, 0.03f * ambientTweak };
            result.m_ambientNrmlContribution = 0.1f;
        }
    }
    if (settings.useFog)
    {
        scene->GetFogParams(result.m_fogColor, result.m_fogFalloff);
    }
    else
    {
        result.m_fogFalloff = 0.f;
    }
}
