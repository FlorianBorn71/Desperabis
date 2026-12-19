
#include <CommonDefines.h>


////////////////////////////////////////////////////////////////////////////////////////////////
// Constant buffers
////////////////////////////////////////////////////////////////////////////////////////////////

// A constant buffer that stores the three basic column-major matrices for composing geometry.
cbuffer GlobalsConstantBuffer : register(b0)
{
    matrix WorldViewMatLeftRight[2]; // world to view
    matrix ViewWorldMatLeftRight[2]; // view back to world
    matrix ProjMatLeftRight[2];
    matrix WorldViewProjMatLeftRight[2];
    float Gamma, InverseGamma, FogDistanceOffset, FogOnUnlit;
    float4 RenderTargetSize; // xy=size, zw=1/size
    float4 AmbientColor; // xyz = color, w = contribution of up-normal
    float4 FogParameter; // xyz = color, w = fog scale
    float4 LightmapScaleOfs; // worldpos->lm coord
    float4 CurrentTime; // x: abs time, y: time modulo 2 pi
    int NumVisibleLights; // number of entries in LightListConstantBuffer
    int NumVisibleCoronas; // not used here
    float SpecularAmount, SpecularExponent;
    float4 ViewportOriginAndTextureInvSize; // xy=pixel origin, zw=inverse full texture size
};

cbuffer InstanceConstantBuffer : register(b1)
{
    matrix ModelToWSMat;
    float UniformScale;
    int VertexOfs;  // vertex offset of primary model
    int VertexOfs2; // vertex offset of secondary model
    float BlendWeight; // blend factor between two models
    float4 ObjectTint; // Object tint color

#ifdef _DEBUG
    float DebugColorTint; // only in debug mode
    float inst_padding1, inst_padding2, inst_padding3;
#endif
};

cbuffer PositionConstantBuffer : register(b2)
{
    float4 positionBuffer[2]; // maximum number of vertices = 64k/sizeof(float4), alternatively use structured buffer
};

struct TextureAtlasEntry
{
    float4 textureAtlasData; // scale U/V, ofs UV
    float4 spriteCorners; // xy, zw
};

cbuffer TextureAtlasConstantBuffer : register(b3)
{
    TextureAtlasEntry TextureAtlas[16];
};

cbuffer MaterialConstantBuffer : register(b4)
{
    float Transparency; // for transparent objects the alpha modulo (0..1)
    float ApplyLighting; // 0 or 1, whether lighting should be applied
    float DepthOffset, AlphaCutoff;
};

struct PackedLightSourceParams
{
    float4 PositionAndRadius;
    float4 ColorAndSpecular; // RGB intensity; W: light specular amount or corona world-depth bias.
};

cbuffer LightListConstantBuffer : register(b5)
{
    PackedLightSourceParams Lights[16]; // can be more of course
}

cbuffer WaterShaderConstants : register(b6)
{
    float4 ScreenToRTUV; // xy=1/rt size, z=scale u, w= ofs u (so that zw = -1,1 mirrors u coordinate)
    float4 WaterUv1Scroll;
    float4 WaterUv2Scroll;
};

cbuffer ShadowShaderConstants : register(b7)
{
    matrix WorldToShadow;
    float4 ShadowParameters; // darkness, inverse map size, depth bias, unused
    float4 ShadowSunDirection;
};

// Per-vertex data used as input to the vertex shader.
struct VertexShaderInput
{
#ifdef ENABLE_ADVANCED_RENDERING
    float3 normal : NORMAL;
#endif
    float4 color : COLOR;
    uint4 positionIndexAndMode : TEXCOORD0;
    float2 uv0 : TEXCOORD1;
    float2 stretchParams : TEXCOORD2;
    float sortingDepthOffset : TEXCOORD3;
    uint instId  : SV_InstanceID;
};

// Per-pixel color data passed through the pixel shader.
struct PixelShaderInput
{
    float4 position : SV_POSITION;
    float4 color : COLOR0;
    float4 emissiveColor : COLOR1;
    float2 uv0 : TEXCOORD0;
    float4 worldPosition : TEXCOORD1; // w = fog coordinate

#ifdef ENABLE_ADVANCED_RENDERING
    float3 normal : TEXCOORD3;
    nointerpolation uint cameraId : TEXCOORD4;
#endif

    // The render target array index is set here in the vertex shader.
#ifdef IS_VERTEX_SHADER
    uint viewId  : SV_RenderTargetArrayIndex;
    float nearClipDistance : SV_ClipDistance0;
#endif
};

// texture
Texture2D baseTexture : register(t0);
Texture2D lightmap : register(t1);
Texture2D<float> directionalShadowMap : register(t3);
SamplerComparisonState shadowSampler : register(s2);
//Texture2D tex3 : register(t2);
SamplerState defaultSampler : register(s0);
SamplerState samplerRT : register(s1); // clamped


//#ifdef ENABLE_ADVANCED_RENDERING
struct PixelShaderInput_Mirror
{
    float4 position : SV_POSITION;
    float4 color : COLOR0;
    float4 scrollUV : TEXCOORD0; // 2 sets
    float fogCoord : TEXCOORD1;

    // The render target array index is set here in the vertex shader.
#ifdef IS_VERTEX_SHADER
    uint viewId  : SV_RenderTargetArrayIndex;
    float nearClipDistance : SV_ClipDistance0;
#endif
};

struct GeometryShaderInput_Corona
{
    float4 position : SV_POSITION;
    float4 color : COLOR0; // color and intensity
    float2 radiusAndFogWeight : TEXCOORD0;

    // The render target array index is set here in the vertex shader.
#if defined (IS_VERTEX_SHADER) || defined (IS_GEOMETRY_SHADER)
    uint viewId  : SV_RenderTargetArrayIndex;
#endif
};


struct PixelShaderInput_Corona
{
    float4 position : SV_POSITION;
    float4 color : COLOR0;
    float3 uv0 : TEXCOORD0; // z=fog lerp

    // The render target array index is set here in the vertex shader.
#ifdef IS_GEOMETRY_SHADER
    uint viewId  : SV_RenderTargetArrayIndex;
#endif
};

struct PixelShaderInput_Flames
{
    float4 position : SV_POSITION;
    float2 uv0 : TEXCOORD0;
    float intensity : TEXCOORD1;

    // The render target array index is set here in the vertex shader.
#if defined (IS_VERTEX_SHADER) || defined (IS_GEOMETRY_SHADER)
    uint viewId  : SV_RenderTargetArrayIndex;
#endif
#ifdef IS_VERTEX_SHADER
    float nearClipDistance : SV_ClipDistance0;
#endif
};


//#endif

////////////////////////////////////////////////////////////////////////////////////////////////
// Common functions
////////////////////////////////////////////////////////////////////////////////////////////////

float GetFogWeight(float fogCoord)
{
    return saturate(exp(FogParameter.w * (fogCoord - FogDistanceOffset)));
}

float3 ApplyFog(float3 currentColor, float fogCoord)
{
    float fogWeight = GetFogWeight(fogCoord);
    return lerp(FogParameter.xyz, currentColor, fogWeight);
}


////////////////////////////////////////////////////////////////////////////////////////////////
// Vertex shader
////////////////////////////////////////////////////////////////////////////////////////////////

#ifdef IS_VERTEX_SHADER

#define STRETCHMODE_None 0
#define STRETCHMODE_Sprite 1
#define STRETCHMODE_StretchedLine 2
#define STRETCHMODE_Flame 3

uint FlameHash(uint value)
{
    value ^= value >> 16;
    value *= 0x7feb352d;
    value ^= value >> 15;
    value *= 0x846ca68b;
    return value ^ (value >> 16);
}
#define STRETCHMODE_CameraBillboard 4


// Vertex shader for common geometry
PixelShaderInput vs_main(VertexShaderInput In)
{
    PixelShaderInput Out;

    // Note which view this vertex has been sent to. Used for matrix lookup.
    // Taking the modulo of the instance ID allows geometry instancing to be used
    // along with stereo instanced drawing; in that case, two copies of each 
    // instance would be drawn, one for left and one for right.
    int idx = In.instId % 2;

    matrix WorldViewMat = WorldViewMatLeftRight[idx];
    matrix ViewWorldMat = ViewWorldMatLeftRight[idx];
    matrix ProjMat = ProjMatLeftRight[idx];
    matrix WorldViewProjMat = WorldViewProjMatLeftRight[idx];

    int posIndex = In.positionIndexAndMode[0];
    int otherPosIndex = In.positionIndexAndMode[1];
    int stretchMode = In.positionIndexAndMode[2];
    uint atlasFrame = 0;
    float2 textureUV = In.uv0;

    // model position 1 and 2 (pos 2 is for stretched lines)
    float3 inPosition = positionBuffer[posIndex + VertexOfs].xyz;
    float3 inPosition2 = positionBuffer[otherPosIndex + VertexOfs].xyz;

    float3 wsNormal = float3(1,0,0);

    // animated
    if (VertexOfs2 >= 0)
    {
        float3 lerpPos = positionBuffer[posIndex + VertexOfs2].xyz;
        float3 lerpPos2 = positionBuffer[otherPosIndex + VertexOfs2].xyz;
        float weight = BlendWeight;
        if (weight < 0) // random weight per vertex
        {
            float random = CurrentTime.x * 50 + posIndex * 13;
            weight = (sin(random) * 0.5 + 0.5) * -weight;
        }
        inPosition += (lerpPos - inPosition) * weight;
        inPosition2 += (lerpPos2 - inPosition2) * weight;
    }

    float4 worldSpacePos = mul(float4(inPosition, 1), ModelToWSMat);
    float4 viewPos = mul(float4(worldSpacePos.xyz, 1), WorldViewMat);

    if (stretchMode == STRETCHMODE_None)
    {
#ifdef ENABLE_ADVANCED_RENDERING
        wsNormal = mul(float4(In.normal, 0), ModelToWSMat).xyz;
        //float ampl = sin(CurrentTime.y) * 0.1f;
        //worldSpacePos.xyz += wsNormal * ampl;
#endif
        Out.position = mul(float4(worldSpacePos.xyz, 1), WorldViewProjMat);
    }
    else if (stretchMode == STRETCHMODE_Sprite)
    {        
        float2 cornerSelect = float2(In.stretchParams.x, In.uv0.y); // uv.y is never flipped, for u we need the incomming stretch param
        float spriteScale = In.stretchParams.y * UniformScale;

        float2 spriteCorner = lerp(TextureAtlas[0].spriteCorners.xy, TextureAtlas[0].spriteCorners.zw, cornerSelect);
        float2 spriteOfs = spriteCorner * spriteScale;
        float3 up = mul(float4(0, -1, 0, 0), WorldViewMat).xyz;
        float3 right = normalize(cross(viewPos.xyz, up));
        //viewPos.xy -= spriteOfs;
        viewPos.xyz += up * spriteOfs.y + right * spriteOfs.x;
        worldSpacePos = mul(viewPos, ViewWorldMat);
        Out.position = mul(viewPos, ProjMat);

#ifdef ENABLE_ADVANCED_RENDERING
        const float roundness = -1.f;
        float4 viewNormal = float4(normalize(spriteOfs.xy), roundness, 0);
        wsNormal = normalize(mul(viewNormal, ViewWorldMat).xyz);
#endif
    }
    else if (stretchMode == STRETCHMODE_StretchedLine)
    {
        float4 otherPosWS = mul(float4(inPosition2, 1), ModelToWSMat);
        float4 otherPos = mul(float4(otherPosWS.xyz, 1), WorldViewMat);
        float3 diff = viewPos.xyz - otherPos.xyz;
        float3 up = normalize(cross(viewPos.xyz, diff));
        viewPos.xyz += up * In.stretchParams.x * UniformScale;

        worldSpacePos = mul(viewPos, ViewWorldMat);
        Out.position = mul(viewPos, ProjMat);

#ifdef ENABLE_ADVANCED_RENDERING
        const float roundness = -1.f;
        float4 viewNormal = float4(up.x, up.y, up.z + roundness, 0);
        wsNormal = normalize(mul(viewNormal, ViewWorldMat).xyz);
#endif
    }
    else if (stretchMode == STRETCHMODE_CameraBillboard)
    {
        // Fully screen aligned quad. Unlike STRETCHMODE_Sprite this does not use the world's up vector,
        // but the camera's up vector, so the quad stays fully visible in a top down view.
        // stretchParams directly holds the corner offset of the quad, relative to its center.
        float2 quadOfs = In.stretchParams.xy * UniformScale;
        const float3 up = float3(0, 1, 0); // view space up (matches the sprite convention)
        const float3 right = float3(1, 0, 0);
        viewPos.xyz += up * quadOfs.y + right * quadOfs.x;
        worldSpacePos = mul(viewPos, ViewWorldMat);
        Out.position = mul(viewPos, ProjMat);

#ifdef ENABLE_ADVANCED_RENDERING
        wsNormal = normalize(mul(float4(0, 0, 1, 0), ViewWorldMat).xyz);
#endif
    }
    else //if (stretchMode == STRETCHMODE_Flame)
    {
        float fireIntensity = Transparency;
        uint seed = FlameHash((uint)(posIndex + VertexOfs));
        uint step = (uint)floor(CurrentTime.x * 18.f + (seed & 255u) / 256.f);
        uint variant = (step + (seed >> 8)) & 3u;
        atlasFrame = variant & 1u;
        if ((variant & 2u) != 0) { textureUV.x = 1.f - textureUV.x; }

        float2 cornerSelect = float2(In.stretchParams.x, In.uv0.y); // uv.y is never flipped, for u we need the incomming stretch param
        float spriteScale = In.stretchParams.y * UniformScale;
        float randomSize = (FlameHash(seed ^ step) & 0xffffu) / 65535.f;
        spriteScale *= (0.5f + randomSize) * fireIntensity;
        float2 spriteCorner = lerp(TextureAtlas[atlasFrame].spriteCorners.xy, TextureAtlas[atlasFrame].spriteCorners.zw, cornerSelect);
        float2 spriteOfs = spriteCorner * spriteScale;
        float3 up = mul(float4(0, -1, 0, 0), WorldViewMat).xyz;
        float3 right = normalize(cross(viewPos.xyz, up));
        viewPos.xyz += up * spriteOfs.y + right * spriteOfs.x;
        viewPos.z += 0.01f;
        worldSpacePos = mul(viewPos, ViewWorldMat);
        Out.position = mul(viewPos, ProjMat);
    }


#ifdef ENABLE_ADVANCED_RENDERING
    Out.normal = wsNormal;
    Out.cameraId = idx;
#endif 

    // Clip against geometric near depth, not the biased/clamped depth-buffer value.
    Out.nearClipDistance = Out.position.z;
    float depthOffset = DepthOffset + In.sortingDepthOffset;
#ifdef SHADOW_PASS
    depthOffset = 0; // Presentation-only depth offsets must not move shadow casters.
#endif
    if (depthOffset != 0)
    {
        // Change only depth, preserving screen placement, fog and lighting coordinates.
        float4 depthPosition = mul(float4(viewPos.xy, viewPos.z + depthOffset, viewPos.w), ProjMat);
        float depth = depthPosition.w > 0 ? saturate(depthPosition.z / depthPosition.w) : 0;
        Out.position.z = depth * Out.position.w;
    }

    Out.color.rgb = In.color.rgb * ObjectTint.rgb;
    Out.color.a = ObjectTint.a * Transparency;

    Out.emissiveColor = float4(In.color.rgb * In.color.a, 0);

#ifdef _DEBUG
    if (DebugColorTint > 0.f)
    {
        Out.color = float4(0, 5, 0, 1);
    }
#endif
    Out.uv0 = textureUV * TextureAtlas[atlasFrame].textureAtlasData.xy + TextureAtlas[atlasFrame].textureAtlasData.zw;
    // Set the render target array index.
    Out.viewId = idx;
    Out.worldPosition.xyz = worldSpacePos.xyz;
    Out.worldPosition.w = viewPos.z; // fog coordinate
    return Out;
}


//#ifdef ENABLE_ADVANCED_RENDERING

// main vertex shader for all mirror receiver objects
PixelShaderInput_Mirror vs_main_receiver(VertexShaderInput In)
{
    PixelShaderInput_Mirror Out;
    PixelShaderInput Out1 = vs_main(In);

    Out.position = Out1.position;
    Out.nearClipDistance = Out1.nearClipDistance;
    Out.color = Out1.color;
    // In this case we want the vertex alpha in here:
    Out.color.a *= In.color.a;

    // spriteCorners used here for 2 pairs of scroll offset
    Out.scrollUV.xy = Out1.worldPosition.xz * WaterUv1Scroll.xy + WaterUv1Scroll.zw;
    Out.scrollUV.zw = Out1.worldPosition.zx * WaterUv2Scroll.xy + WaterUv2Scroll.zw;
    Out.fogCoord = Out1.worldPosition.w; // fog coordinate
    Out.viewId = Out1.viewId;

    return Out;
}

// main vertex shader for coronas
GeometryShaderInput_Corona vs_main_corona(VertexShaderInput In)
{
    GeometryShaderInput_Corona Out;

    // Note which view this vertex has been sent to. Used for matrix lookup.
    // Taking the modulo of the instance ID allows geometry instancing to be used
    // along with stereo instanced drawing; in that case, two copies of each 
    // instance would be drawn, one for left and one for right.
    int idx = In.instId % 2;
    // Set the render target array index.
    Out.viewId = idx;

    matrix WorldViewMat = WorldViewMatLeftRight[idx];
//    matrix ViewWorldMat = ViewWorldMatLeftRight[idx];
//    matrix ProjMat = ProjMatLeftRight[idx];
    matrix WorldViewProjMat = WorldViewProjMatLeftRight[idx];

    int lightIndex = In.positionIndexAndMode[0];

    float4 lightPos = Lights[lightIndex].PositionAndRadius;
    float4 lightColor = Lights[lightIndex].ColorAndSpecular;
    float4 worldPos = float4(lightPos.xyz, 1);
    float4 viewPos = mul(worldPos, WorldViewMat);
    float3 viewDir = normalize(viewPos.xyz) * 0.1;
    //viewPos.xyz -= viewDir; // move slightly towards camera
    float4 projPos = mul(worldPos, WorldViewProjMat);

    float3 screenPos = projPos.xyz / projPos.w;
    screenPos.x = screenPos.x * 0.5 + 0.5;
    screenPos.y = screenPos.y * -0.5 + 0.5;

    float coronaDepth = screenPos.z;
    if (lightColor.w > 0.f)
    {
        float4 depthTestPos = viewPos;
        depthTestPos.z = min(depthTestPos.z + lightColor.w, -0.001f);
        depthTestPos = mul(depthTestPos, ProjMatLeftRight[idx]);
        coronaDepth = depthTestPos.z / depthTestPos.w;
    }

    float accum = 0.f;
    const int pixelRad = 5;
    const int edge = 2 * pixelRad + 1;
    const float fraction = 1.0 / (edge * edge);
    for (int y = -pixelRad; y <= pixelRad; y++)
    {
        float vOfs = y * RenderTargetSize.w; // 1/height
        for (int x = -pixelRad; x <= pixelRad; x++)
        {
            float uOfs = x * RenderTargetSize.z; // 1/width
            float2 depthUV = ((screenPos.xy + float2(uOfs,vOfs)) * RenderTargetSize.xy +
                ViewportOriginAndTextureInvSize.xy) * ViewportOriginAndTextureInvSize.zw;
            float4 texCol = baseTexture.SampleLevel(defaultSampler, depthUV, 0);
            float depthDiff = (texCol.r > coronaDepth) ? fraction : 0.f;
            accum += depthDiff;
        }
    }
    //accum *= (1.0 - GetFogWeight(viewPos.z)); // fade in coronas with fog

    Out.position = viewPos;
    Out.color.rgb = lightColor.rgb;
    Out.color.a = accum; // intensity
    Out.radiusAndFogWeight.x = lightPos.w * projPos.w; // radius but always same screen size
    Out.radiusAndFogWeight.y = GetFogWeight(viewPos.z);
    return Out;
}

// vertex shader for burning objects
PixelShaderInput_Flames vs_main_flames(VertexShaderInput In)
{
    PixelShaderInput temp = vs_main(In);
    PixelShaderInput_Flames Out;
    Out.position = temp.position;
    Out.nearClipDistance = temp.nearClipDistance;
    Out.uv0.xy = temp.uv0.xy;
    Out.intensity = saturate(Transparency+0.5);
    Out.viewId = temp.viewId;
    return Out;
}


// #endif // ENABLE_ADVANCED_RENDERING

#endif // IS_VERTEX_SHADER


////////////////////////////////////////////////////////////////////////////////////////////////
// Pixel shader
////////////////////////////////////////////////////////////////////////////////////////////////

#ifdef IS_PIXEL_SHADER

#ifdef SHADOW_PASS
void ps_main_shadow(PixelShaderInput input)
{
    clip(baseTexture.Sample(defaultSampler, input.uv0).a - AlphaCutoff);
}
#endif

float3 DirectionalShadowFactor(float3 worldPosition, float3 worldNormal)
{
    if (ShadowParameters.x <= 0) { return 1; }
    float normalLengthSquared = dot(worldNormal, worldNormal);
    float3 normal = normalLengthSquared > 1e-12 ? worldNormal * rsqrt(normalLengthSquared) : 0;
    // Native normals point inward, so this is the cosine lobe facing away from the sun.
    float normalShadow = saturate(dot(normal, ShadowSunDirection.xyz));
    float3 shadowAttenuation = ShadowParameters.x * float3(1, 0.98, 0.95);
    float4 projected = mul(float4(worldPosition, 1), WorldToShadow);
    float3 position = projected.xyz / projected.w;
    float2 uv = position.xy * float2(0.5, -0.5) + 0.5;
    float3 dx = ddx(float3(uv, position.z));
    float3 dy = ddy(float3(uv, position.z));
    float determinant = dx.x * dy.y - dx.y * dy.x;
    float2 depthGradient = 0;
    if (abs(determinant) > 1e-12)
    {
        depthGradient = float2(dx.z * dy.y - dy.z * dx.y, dy.z * dx.x - dx.z * dy.x) / determinant;
    }
    // Compare each tap against the receiver plane instead of detaching the whole shadow with raster bias.
    float bias = ShadowParameters.z + dot(abs(depthGradient), float2(1, 1)) * ShadowParameters.y;
    if (any(uv <= 0) || any(uv >= 1) || position.z <= 0 || position.z >= 1)
    {
        return 1 - shadowAttenuation * normalShadow;
    }
    float visibility = 0;
    [unroll] for (int y = -1; y <= 1; ++y)
    {
        [unroll] for (int x = -1; x <= 1; ++x)
        {
            float2 offset = float2(x, y) * ShadowParameters.y;
            visibility += directionalShadowMap.SampleCmpLevelZero(shadowSampler,
                uv + offset, position.z + dot(depthGradient, offset) - bias);
        }
    }
    float edgeFade = saturate(min(min(uv.x, uv.y), min(1 - uv.x, 1 - uv.y)) * 20);
    return 1 - shadowAttenuation * max(normalShadow, edgeFade * (1 - visibility / 9));
}

#ifdef ENABLE_ADVANCED_RENDERING
float3 DynamicLightingColor(float3 worldPos, float3 worldNormal, float3 lightmapColor,
    float reflectivity, uint cameraId, out float3 specularColor)
{
    float ambient = 1.f - worldNormal.y * AmbientColor.w;
    float3 lightAccum = AmbientColor.xyz * ambient * lightmapColor;
    specularColor = 0;
    float3 viewDirection = 0;
    if (SpecularAmount > 0)
    {
        float3 cameraPos = mul(float4(0,0,0,1), ViewWorldMatLeftRight[cameraId]).xyz;
        // Native normals point inward; light and view directions both point toward the surface.
        float3 viewDelta = worldPos - cameraPos;
        viewDirection = dot(viewDelta, viewDelta) > 1e-12 ? normalize(viewDelta) : 0;
    }
    for (int i = 0; i < NumVisibleLights; i++)
    {
        float3 dist = worldPos - Lights[i].PositionAndRadius.xyz;
        float distance = length(dist);
        float3 L = distance > 1e-6 ? normalize(dist) : 0;
        float nDotL = saturate(dot(L, worldNormal));
        float atten = saturate(1.0 - distance / Lights[i].PositionAndRadius.w);

        lightAccum += Lights[i].ColorAndSpecular.xyz * (atten * nDotL);
        if (SpecularAmount > 0 && nDotL > 0 && Lights[i].ColorAndSpecular.w > 0)
        {
            float3 halfDirection = L + viewDirection;
            halfDirection = dot(halfDirection, halfDirection) > 1e-12 ? normalize(halfDirection) : 0;
            float highlight = pow(saturate(dot(worldNormal, halfDirection)), SpecularExponent);
            specularColor += Lights[i].ColorAndSpecular.xyz * (atten * highlight * SpecularAmount * Lights[i].ColorAndSpecular.w * reflectivity);
        }
    }
    return lightAccum;
}
#endif // ENABLE_ADVANCED_RENDERING


// main pixel shader for all types of geometry
float4 ps_main(PixelShaderInput input) : SV_TARGET
{
    float4 texCol = baseTexture.Sample(defaultSampler, input.uv0.xy);
    clip(texCol.a - AlphaCutoff);

    float4 finalColor = input.color * texCol + input.emissiveColor;

#ifdef USE_FOG
    if (ApplyLighting > 0.0f)
    {
#ifdef ENABLE_ADVANCED_RENDERING
        float2 lmCoord = input.worldPosition.xz * LightmapScaleOfs.xy + LightmapScaleOfs.zw;
        float3 lightmapColor = lightmap.Sample(defaultSampler, lmCoord).xyz;

        float3 normal = normalize(input.normal);
        float3 specularColor;
        float reflectivity = dot(texCol.rgb, texCol.rgb);
        float3 lightingColor = DynamicLightingColor(input.worldPosition.xyz, normal, lightmapColor,
            reflectivity, input.cameraId, specularColor);
        finalColor.xyz = finalColor.xyz * lightingColor + specularColor;
        //finalColor.xyz = DynamicLightingColor(input.worldPosition.xyz, input.normal, float3(0,0,0)) * 4;
#endif
    }
#ifdef ENABLE_ADVANCED_RENDERING
    if (ApplyLighting > 0.0f)
    {
        finalColor.xyz *= DirectionalShadowFactor(input.worldPosition.xyz, input.normal);
    }
#endif
    if (ApplyLighting > 0.0f || FogOnUnlit > 0.0f)
    {
        finalColor.xyz = ApplyFog(finalColor.xyz, input.worldPosition.w);
    }
#endif
    //finalColor.xyz = input.normal.xyz * 0.5 + 0.5;

    finalColor.xyz = pow(finalColor.xyz, Gamma);

    return finalColor;
}

//#ifdef ENABLE_ADVANCED_RENDERING

// main pixel shader for all mirror receiver objects
float4 ps_main_receiver(PixelShaderInput_Mirror input) : SV_TARGET
{
    float3 nrmlMap1 = lightmap.Sample(defaultSampler, input.scrollUV.xy).xyz;
    float3 nrmlMap2 = lightmap.Sample(defaultSampler, input.scrollUV.zw).xyz;
    float3 nrmlMap = (nrmlMap1 + nrmlMap2) - 1; // [-1..1] range
    //nrmlMap.z *= WaterDistortionStrength;
    nrmlMap = normalize(nrmlMap);
    nrmlMap.xy *= 0.030f; // pertubation amount
    nrmlMap.xy /= input.position.w; // perspective

    float2 rtUV = (input.position.xy - ViewportOriginAndTextureInvSize.xy) *
        ScreenToRTUV.xy + TextureAtlas[0].textureAtlasData.zw + nrmlMap.xy;
 //   float depthTex = tex3.Sample(samplerRT, rtUV).x;

    rtUV.x = rtUV.x * ScreenToRTUV.z + ScreenToRTUV.w; // mirror the u coordinate for mirrors, not refraction

    float4 finalColor = baseTexture.Sample(samplerRT, rtUV);
    finalColor.xyz *= input.color.xyz;
    // add a portion of the water color (glowing lava)
    finalColor.xyz += input.color.xyz * input.color.w;


//    finalColor.xyz = pow(finalColor.xyz, 1.5);

   // finalColor *= WaterTintColor;

    finalColor.xyz = ApplyFog(finalColor.xyz, input.fogCoord);
    finalColor.xyz = pow(finalColor.xyz, Gamma);

    return finalColor;
}

// main pixel shader for rendering coronas
float4 ps_main_corona(PixelShaderInput_Corona input) : SV_TARGET
{
    // lerp between corona texture and texture in fog
    float4 color1 = baseTexture.Sample(defaultSampler, input.uv0.xy);
    float4 color2 = lightmap.Sample(defaultSampler, input.uv0.xy) * 0.6f;
    float4 color = lerp(color2, color1, input.uv0.z);
    color *= input.color;
    return color;
}

// main pixel shader for all burning objects
float4 ps_main_flames(PixelShaderInput_Flames input) : SV_TARGET
{
    // lerp between corona texture and texture in fog
    float4 color = baseTexture.Sample(defaultSampler, input.uv0.xy);
    color.a *= input.intensity;
    return color;
}

// #endif // ENABLE_ADVANCED_RENDERING

#endif // IS_PIXEL_SHADER



#ifdef IS_GEOMETRY_SHADER

[maxvertexcount(4)]
void gs_main_corona(point GeometryShaderInput_Corona input[1], inout TriangleStream<PixelShaderInput_Corona> OutputStream)
{
    PixelShaderInput_Corona v;
    float4 centerViewPos = input[0].position;
    int idx = input[0].viewId;

    matrix ProjMat = ProjMatLeftRight[idx];
    float radius = input[0].radiusAndFogWeight.x; // corona size

    v.color = input[0].color;
    if (v.color.a < 0.001 || radius < 0.0001)
        return; // clip

    v.viewId = idx;
    float fogWeight = input[0].radiusAndFogWeight.y; // fog lerp
   // v.uv0.z = smoothstep(0, 1, fogWeight); // exaggerate effect
    v.uv0.z = saturate(fogWeight + 0.25f); // bias towards non-fogged corona texture
    float4 viewPos;

    // add 2 triangles:
    viewPos = centerViewPos;
    viewPos.xy += float2(-radius, radius);
    v.uv0.xy = float2(0, 1);
    v.position = mul(viewPos, ProjMat);
    OutputStream.Append(v);

    viewPos = centerViewPos;
    viewPos.xy += float2(radius, radius);
    v.uv0.xy = float2(1, 1);
    v.position = mul(viewPos, ProjMat);
    OutputStream.Append(v);

    viewPos = centerViewPos;
    viewPos.xy += float2(-radius, -radius);
    v.uv0.xy = float2(0, 0);
    v.position = mul(viewPos, ProjMat);
    OutputStream.Append(v);
    
    viewPos = centerViewPos;
    viewPos.xy += float2(radius, -radius);
    v.uv0.xy = float2(1, 0);
    v.position = mul(viewPos, ProjMat);
    OutputStream.Append(v);
}

#endif // IS_GEOMETRY_SHADER
