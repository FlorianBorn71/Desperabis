#pragma once
#include <DesperabisCommon.h>
#include <Renderer/Renderer.h>
#include <DX11/DX11Decls.h>
#include <DX11/NativeTextureDX11.h>
#include <DX11/TextShaderDX11.h>
#include <functional>


inline void ThrowIfFailed(HRESULT hr)
{
    if (FAILED(hr))
    {
        // Set a breakpoint on this line to catch Win32 API errors.
        assert(false && "Operation failed");
    }
}

class RendererDX11 : public Renderer
{
public:
    RendererDX11() = default;
    ~RendererDX11() = default;

    FUTURE(void) Initialize(ID3D11Device3* device, ID3D11DeviceContext3* context, ID3D11RenderTargetView1* colorView, ID3D11DepthStencilView* dsView, const D3D11_VIEWPORT& viewport);
	void Deinitialize();
	void ReleaseWindowSizeDependentResources();
	void ReInitialize(ID3D11RenderTargetView1* colorView, ID3D11DepthStencilView* dsView, const D3D11_VIEWPORT& viewport);
    // Retained for one render; nullptr hides the preview. World depth is discarded after post-effects.
    void SetItemPreview(std::shared_ptr<const RenderableInstance> instance, bool isSprite, const D3D11_VIEWPORT& viewport);
    // One-shot camera-space presentation after world effects, before pickup preview and HUD text.
    void SetWeaponDraw(std::function<void(const VisibilityResult&, const RenderingSettings&, ProfilingStats&)> draw) { m_weaponDraw = std::move(draw); }
    // Final fullscreen RGB multiplication. The caller retains the texture; nullptr selects plain white.
    // White tint disables the pass, regardless of texture. Render after all scene and UI draws.
    void SetVignette(const Texture* texture, const Color4& tint) { m_vignetteTexture = texture; m_vignetteTint = tint; }
    void RenderVignette(ProfilingStats& stats);
    VisibilityResult::VisibleWaterLevel PrepareWeaponReflection(const VisibilityResult& world, float height,
        const RenderingSettings& settings, ProfilingStats& stats);

	virtual void RenderSceneElements(const VisibilityResult& elements, const RenderingSettings& renderSettings, ProfilingStats& stats) override final;

    virtual void CreateTexture(Texture& tex, TextureLoadingContext& data) override final;
    virtual void CloneTextureRuntime(Texture& tex, Texture& sourcetex) override final;
    std::shared_ptr<IGraphicsRuntimeObject> CreateModelBuffers(ModelConversionContext& data);
    virtual std::shared_ptr<IGraphicsRuntimeObject> CreateTextMeshBuffers(const TextMesh& textMesh) override final;
private:
    friend class RenderContextDX11;

    void RenderHudGeometry(const VisibilityResult& world, const RenderingSettings& settings, ProfilingStats& stats);
    virtual void ConfigureVisibility(IVisibilityContext& visContext) override final;
    void CreateAtlasDataCB(Texture& tex, NativeTextureObjectDX11& runtime);
#ifdef ENABLE_ADVANCED_RENDERING
    void CreateCoronaMesh();
    void CopyFrameBuffer();
    void RenderDirectionalShadowMap(const VisibilityResult& elements, const RenderingSettings& settings, ProfilingStats& stats);
    void SetDirectionalShadowSampling(bool enabled);
#endif

private:
    constexpr static const int MaxVisibleLights = 64;

    D3D11_VIEWPORT m_mainViewport = {};
    ComPtr<ID3D11Device3> m_d3dDevice;
    ComPtr<ID3D11DeviceContext3> m_d3dContext;
    ComPtr<ID3D11InputLayout> m_inputLayout;
    ComPtr<ID3D11Buffer> m_constantBufferGlobals;
    ComPtr<ID3D11Buffer> m_constantBufferInstance;
    ComPtr<ID3D11Buffer> m_constantBufferMaterial;
    ComPtr<ID3D11Buffer> m_constantBufferFlameAtlas;
#ifdef ENABLE_ADVANCED_RENDERING
    static constexpr UINT ShadowMapSize = 2048;
    struct ShadowShaderConstants
    {
        Matrix4Storage worldToShadow;
        Float4Storage parameters; // darkness, inverse map size, depth bias, unused
        Float4Storage sunDirection;
    };
    ShadowShaderConstants m_shadowConstants = {};
    float m_shadowDarkness = 0.f;
    bool m_shadowSamplingEnabled = false;
    ComPtr<ID3D11Texture2D> m_shadowTexture;
    ComPtr<ID3D11DepthStencilView> m_shadowDepthView;
    ComPtr<ID3D11ShaderResourceView> m_shadowResourceView;
    ComPtr<ID3D11Buffer> m_constantBufferShadow;
    ComPtr<ID3D11VertexShader> m_vertexShaderShadow;
    ComPtr<ID3D11PixelShader> m_pixelShaderShadow;
    ComPtr<ID3D11SamplerState> m_samplerStateShadow;
    ComPtr<ID3D11RasterizerState> m_shadowRasterizerState;
    struct WaterShaderConstants
    {
        Float4Storage ScreenToRTUV; // xy=1/rt size, z=scale u, w= ofs u (so that zw = -1,1 mirrors u coordinate)
        // normalmap:
        Float4Storage Uv1Scroll;
        Float4Storage Uv2Scroll;
    };
    WaterShaderConstants m_waterConstants;
    ComPtr<ID3D11Buffer> m_constantBufferLights;
    ComPtr<ID3D11Buffer> m_constantBufferWaterParams;
    ComPtr<ID3D11PixelShader> m_pixelShaderMirrorReceiver;
    ComPtr<ID3D11PixelShader> m_pixelShaderDistortedSphere;
    ComPtr<ID3D11VertexShader> m_vertexShaderMirrorReceiver;
    ComPtr<ID3D11PixelShader> m_pixelShaderCorona;
    ComPtr<ID3D11VertexShader> m_vertexShaderCorona;
    ComPtr<ID3D11GeometryShader> m_geometryShaderCorona;
    NativeTextureObjectDX11 m_mirrorNormalMap;
    std::shared_ptr<IGraphicsRuntimeObject> m_coronaMesh;
    ComPtr<ID3D11DepthStencilState> m_depthStateCorona;
    NativeTextureObjectDX11 m_coronaTexture;
    NativeTextureObjectDX11 m_coronaTextureFog;
    NativeTextureObjectDX11 m_frameBufferCopy;
#endif
	TextShaderDX11 m_textShader;
	ComPtr<ID3D11VertexShader> m_vertexShader;
	ComPtr<ID3D11PixelShader> m_pixelShader;
	ComPtr<ID3D11VertexShader> m_vertexShaderFlames;
	ComPtr<ID3D11PixelShader> m_pixelShaderFlames;
    ComPtr<ID3D11SamplerState> m_samplerStateWrap;
    ComPtr<ID3D11SamplerState> m_samplerStateClamp;
    ComPtr<ID3D11BlendState> m_blendState[(int)TransparencyMode::TransparencyModeCount];
    ComPtr<ID3D11DepthStencilState> m_depthState[(int)DepthWriteMode::DepthModeCount];
    ComPtr<ID3D11RasterizerState> m_waterRasterizerState;
    ComPtr<ID3D11RasterizerState> m_scissorRasterizerState;
    ComPtr<ID3D11BlendState> m_vignetteBlendState;
    const Texture* m_vignetteTexture = nullptr;
    Color4 m_vignetteTint = {255,255,255,255};
    std::shared_ptr<TextMesh> m_vignetteMesh;
    const Texture* m_vignetteMeshTexture = nullptr;
    Vector2 m_vignetteExtent = {};

    std::atomic_int32_t m_runtimeIdCounter = 0;
    bool m_isStereo = false;
    std::shared_ptr<const RenderableInstance> m_itemPreview;
    std::function<void(const VisibilityResult&, const RenderingSettings&, ProfilingStats&)> m_weaponDraw;
    bool m_itemPreviewIsSprite = false;
    D3D11_VIEWPORT m_itemPreviewViewport = {};
};
