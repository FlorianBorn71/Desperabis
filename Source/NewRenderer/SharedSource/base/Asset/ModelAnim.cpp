#include "pch.h"
#include <Asset/ModelAnim.h>
#include <Renderer/Renderer.h>


ModelAnim::ModelAnim()
{
    for (int anim = 0; anim < 6; anim++)
        for (int frame = 0; frame < 5; frame++)
        {
            Model& m(m_model[anim][frame]);
            m.m_owner = this;
            m.m_animNr = anim;
            m.m_frameNr = frame;
        }
}

void ModelAnim::Read(AssetStream& s)
{
    static constexpr struct
    {
        std::wstring_view filename;
        int animation, frame; // One-based; frame zero selects the whole animation.
        float scale;
        float depthOffsetDos = 0.f;
        int primitive = -1;
    } depthBiasOverrides[]{
        {L"VEKT\\VEKT6.3DA", 1, 0, 0.f}, // Architectural floor/wall tiles, including both caves.
        {L"VEKT\\VEKT6.3DA", 2, 0, 0.f},
        {L"VEKT\\VEKT6.3DA", 3, 0, 0.f},
        {L"VEKT\\VEKT6.3DA", 4, 0, 0.f},
        {L"VEKT\\VEKT6.3DA", 5, 0, 0.f},
        {L"VEKT\\VEKT6.3DA", 6, 0, 0.f},
        {L"VEKT\\VEKT9.3DA", 3, 3, 0.f}, // Additional cave floor/ceiling tiles; other props retain their bias.
        {L"VEKT\\VEKT9.3DA", 3, 4, 0.f},
        {L"VEKT\\VEKT20.3DA", 1, 3, 0.5f, 0.f, 31}, // Recessed small windmill door only.
        {L"VEKT\\VEKT20.3DA", 1, 3, 0.5f, 0.f, 34}, // Door handle stays above its backing.
        {L"VEKT\\VEKT20.3DA", 1, 3, 0.5f, 0.f, 28}, // Door-cutout jambs, sill and lintel.
        {L"VEKT\\VEKT20.3DA", 1, 3, 0.5f, 0.f, 29},
        {L"VEKT\\VEKT20.3DA", 1, 3, 0.5f, 0.f, 30},
        {L"VEKT\\VEKT20.3DA", 1, 3, 0.5f, 0.f, 32},
        {L"VEKT\\VEKT20.3DA", 3, 4, 2.f, 0.f, 25}, // Recessed large windmill door only.
        {L"VEKT\\VEKT20.3DA", 3, 4, 2.f, 0.f, 26},
        {L"VEKT\\VEKT20.3DA", 3, 4, 2.f, 0.f, 21},
        {L"VEKT\\VEKT20.3DA", 3, 4, 2.f, 0.f, 22},
        {L"VEKT\\VEKT20.3DA", 3, 4, 2.f, 0.f, 23},
        {L"VEKT\\VEKT20.3DA", 3, 4, 2.f, 0.f, 24},
        {L"VEKT\\VEKT29.3DA", 2, 0, 0.02f}, // Priority 2/3 stones clear their coplanar paving.
        {L"VEKT\\VEKT30.3DA", 2, 2, 0.f}, // Table supporting the foil and code book.
        {L"VEKT\\VEKT57.3DA", 2, 2, 0.002f, 1.f}, // Clock hands clear the coplanar dial.
        {L"VEKT\\VEKT57.3DA", 2, 3, 0.002f, 1.f},
        {L"VEKT\\VEKT59.3DA", 1, 0, 0.f}, // Castle furniture stays at geometric depth.
        {L"VEKT\\VEKT59.3DA", 2, 0, 0.f},
        {L"VEKT\\VEKT59.3DA", 3, 0, 0.f},
        {L"VEKT\\VEKT60.3DA", 3, 2, 1.f}, // Recessed knothole.
        {L"VEKT\\VEKT66.3DA", 3, 1, 0.f}, // Machine casing and wreck stay at geometric depth.
        {L"VEKT\\VEKT66.3DA", 3, 2, 0.f},
        {L"VEKT\\VEKT66.3DA", 3, 3, 0.002f, 2.f}, // Entire pressure display, including priority-zero faces.
        {L"VEKT\\VEKT66.3DA", 3, 4, 0.f},
        {L"VEKT\\VEKT66.3DA", 3, 5, 0.f, 4.f}, // Pointer remains above the display.
        {L"VEKT\\VEKT68.3DA", 1, 0, 0.02f}, // Witch head's recessed mouth.
    };

    m_textureUsedMask = s.Read<uint16_t>();

    TextureLoadingContext textureData[16];
    for (int i = 0; i < 16; i++)
    {
        if ((m_textureUsedMask & (1 << i)) > 0)
        {
            Texture& t(m_ownTextures[i]);
            t.Read(s, textureData[i]);
        }
    }

    m_textureAtlas.CreateAsAtlas(m_ownTextures, textureData, 16);

    // load raw data:
    m_numAnims = s.Read<uint8_t>();
    m_numFrames = s.Read<uint8_t>();

    // Load and convert single models
    ModelLoadingContext context;

    // First step of the conversion
	ModelConversionContext conversion(context);
    for (int anim = 0; anim < m_numAnims; anim++)
    {
        for (int frame = 0; frame < m_numFrames; frame++)
        {
            Model& m(m_model[anim][frame]);
            float depthOffset = 0.f;
            for (const auto& override : depthBiasOverrides)
            {
                if (s.GetSourceFilename() == override.filename && anim + 1 == override.animation &&
                    (override.frame == 0 || frame + 1 == override.frame))
                {
                    if (override.primitive < 0) { m.m_sortingDepthBiasScale = override.scale; }
                    else { m.m_primitiveDepthBiases.push_back({override.primitive, override.scale}); }
                    depthOffset = override.depthOffsetDos * DespToFloat;
                }
            }
            m.m_positionOfs = (uint16_t)context.m_vertexPos.size();
            m.m_polygonOfs = (uint16_t)context.m_polygons.size();
			conversion.m_modelPositionOfs = m.m_positionOfs;
			conversion.m_numPositions = m.m_numPositions;

            m.Read(s, context);
            GeometryUtils::Convert(m, conversion);
            for (auto& draw : m.m_drawCalls)
            {
                if (draw.m_material.m_transparencyType != TransparencyMode::Water) { continue; }
                draw.m_material.m_depthOffset = 0.5f * DespToFloat;
                draw.m_material.ComputeHash();
            }
            if (s.GetSourceFilename() == L"VEKT\\VEKT71.3DA")
            {
                for (auto& draw : m.m_drawCalls)
                {
                    if (draw.m_material.m_textureSlot != 14) { continue; }
                    draw.m_material.m_distortedSphere = true;
                    draw.m_material.m_transparencyType = TransparencyMode::AlphaBlended;
                    draw.m_material.ComputeHash();
                }
            }
            if (depthOffset != 0.f)
            {
                for (auto& draw : m.m_drawCalls)
                {
                    draw.m_material.m_depthOffset = depthOffset;
                    draw.m_material.ComputeHash();
                }
            }
        }
    }

    // Second step of the conversion
    for (int anim = 0; anim < m_numAnims; anim++)
	{
		for (int frame = 0; frame < m_numFrames; frame++)
		{
			Model& m(m_model[anim][frame]);
 			conversion.m_modelPositionOfs = m.m_positionOfs;
			conversion.m_numPositions = m.m_numPositions;
            GeometryUtils::AddModelReferences(m, conversion);
        }
	}
    m_runtime = Renderer::Instance().CreateModelBuffers(conversion);
}

void ModelAnim::CreateRuntimes(Renderer& renderer)
{
    for (int i = 0; i < 16; i++)
    {
        m_ownTextures[i].CreateRuntimes(renderer);
    }

    // assign shared buffers:
    for (int anim = 0; anim < m_numAnims; anim++)
    {
        for (int frame = 0; frame < m_numFrames; frame++)
        {
            Model& m(m_model[anim][frame]);

            // share the runtime across all models
            m.m_runtime = m_runtime;

        }
    }
}