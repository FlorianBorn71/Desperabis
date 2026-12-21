#include "pch.h"
#include <Asset/Model.h>
#include <Asset/AssetBase.h>
#include <Asset/ModelGeometry.h>

void Model::Read(AssetStream& s, ModelLoadingContext& context)
{
    m_numPositions = s.Read<uint16_t>();
    m_numPolygons = s.Read<uint16_t>();

    auto& vertices(context.m_vertexPos);
    m_vertexOfs = (int)vertices.size();
    vertices.resize(m_vertexOfs + m_numPositions);
    std::vector<VertexPositionI16> rawPositions(m_numPositions);
    const int r = 30;
    const int edge = 500;
    for (int i = 0; i < m_numPositions; i++)
    {
        auto& rawV = rawPositions[i];
        s.Read((char *)&rawV, sizeof(VertexPositionI16));

        // clamp ground tiles to edge to avoid overlap with z-fighting
        if (rawV.x >= (edge - r) && rawV.x <= (edge + r)) rawV.x = edge;
        if (rawV.x >= (-edge - r) && rawV.x <= (-edge + r)) rawV.x = -edge;
        if (rawV.z >= (edge - r) && rawV.z <= (edge + r)) rawV.z = edge;
        if (rawV.z >= (-edge - r) && rawV.z <= (-edge + r)) rawV.z = -edge;

        vertices[m_vertexOfs + i] = rawV;
    }
    const auto polygonStart = context.m_polygons.size();
    s.Read(context.m_polygons, m_numPolygons);
    const int heightTolerance = 20; // Two DOS units in mesh coordinates.
    for (auto polygon = polygonStart; polygon < context.m_polygons.size(); ++polygon)
    {
        const auto& quad = context.m_polygons[polygon];
        if (quad.GetPolyType() != PolygonType::TexturedQuad) { continue; }
        const int indices[]{quad.i0 - 1, quad.i1 - 1, quad.i2 - 1, quad.i3 - 1};
        AlignedBox bounds;
        for (const int index : indices)
        {
            const auto& position = rawPositions.at(index);
            bounds.Add(Vector(position.x, position.y, position.z));
        }
        if (bounds.m_min.GetX() != -edge || bounds.m_max.GetX() != edge ||
            bounds.m_min.GetZ() != -edge || bounds.m_max.GetZ() != edge ||
            bounds.m_max.GetY() - bounds.m_min.GetY() > heightTolerance ||
            bounds.m_min.GetY() < -heightTolerance || bounds.m_max.GetY() > heightTolerance) { continue; }
        // Only the ground quad is planarized; puddles and raised details retain their authored heights.
        for (const int index : indices)
        {
            vertices[m_vertexOfs + index].y = 0.f;
        }
    }
    m_sourcePositions.assign(vertices.begin() + m_vertexOfs, vertices.end());
}
