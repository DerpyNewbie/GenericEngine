#include "pch.h"

#include "mesh_renderer.h"
#include "game_object.h"
#include "gui.h"
#include "Rendering/gizmos.h"
#include "Rendering/crs_bridge.h"

namespace engine
{
bool MeshRenderer::m_draw_bounds_ = false;

void MeshRenderer::RecalculateBoundingBox()
{
    // Meshが未設定の時(PlayMode中のAddComponent直後など)は何もしない
    if (m_shared_mesh_.CastedLock() == nullptr)
        return;

    auto min_pos = Vector3(0, 0, 0);
    auto max_pos = Vector3(0, 0, 0);
    for (int i = 0; i < m_shared_mesh_->vertices.size(); ++i)
    {
        auto vertex = m_shared_mesh_->vertices[i];
        min_pos.x = std::min(min_pos.x, vertex.x);
        min_pos.y = std::min(min_pos.y, vertex.y);
        min_pos.z = std::min(min_pos.z, vertex.z);

        max_pos.x = std::max(max_pos.x, vertex.x);
        max_pos.y = std::max(max_pos.y, vertex.y);
        max_pos.z = std::max(max_pos.z, vertex.z);
    }

    DirectX::BoundingBox::CreateFromPoints(bounds, min_pos, max_pos);
}

void MeshRenderer::OnInspectorGui()
{
    ImGui::Checkbox("Draw Bounds", &m_draw_bounds_);

    if (ImGui::Checkbox("Enable Calling", &m_enable_calling_))
    {
        m_enable_calling_
            ? RecalculateBoundingBox()
            : DirectX::BoundingBox::CreateFromPoints(bounds, Vector3(-FLT_MAX,-FLT_MAX, -FLT_MAX), Vector3(FLT_MAX,FLT_MAX,FLT_MAX));
    }
    
    Renderer::OnInspectorGui();

    Gui::ExpandablePropertyField("Mesh", m_shared_mesh_);
    ImGui::Checkbox("Cast Shadow", &m_cast_shadow_);
    auto instance_count = static_cast<int>(m_instance_count_);
    if (ImGui::DragInt("Instance Count", &instance_count, 1.0f, 1, 65535))
        SetInstanceCount(static_cast<uint32_t>(std::max(instance_count, 1)));
    m_rendering_layer_.OnInspectorGui();

    if (ImGui::CollapsingHeader("Materials"))
    {
        ImGui::Indent();
        for (auto i = 0; i < shared_materials.size(); ++i)
        {
            if (ImGui::CollapsingHeader(("Material " + std::to_string(i)).c_str()))
            {
                ImGui::Indent();
                ImGui::PushID(i);
                Gui::ExpandablePropertyField("Material" + i, shared_materials[i]);
                ImGui::PopID();
                ImGui::Unindent();
            }
        }
        ImGui::Unindent();
    }
}

void MeshRenderer::OnAwake()
{
    m_enable_calling_
            ? RecalculateBoundingBox()
            : DirectX::BoundingBox::CreateFromPoints(bounds, Vector3(-FLT_MAX,-FLT_MAX, -FLT_MAX), Vector3(FLT_MAX,FLT_MAX,FLT_MAX));
}

void MeshRenderer::Render()
{
    const auto& world_matrix = GameObject()->Transform()->WorldMatrix();
    SubmitToRenderer(world_matrix, bounds);
}

void MeshRenderer::SubmitToRenderer(const Matrix& world, const DirectX::BoundingBox& local_bounds,
                                    const CRS::BufferHandle bone_buffer,
                                    const CRS::BufferHandle previous_bone_buffer)
{
    CrsBridge::SubmitMeshRenderer(m_crs_id_, m_shared_mesh_, shared_materials, world, local_bounds,
                                  bone_buffer, previous_bone_buffer, m_cast_shadow_, m_rendering_layer_.Masks(),
                                  m_instance_count_, m_instance_bounds_);
}

void MeshRenderer::OnVisibilityChanged(const bool visible)
{
    if (!visible)
        CrsBridge::RemoveMeshRenderer(m_crs_id_);
}

void MeshRenderer::SetSharedMesh(const AssetPtr<Mesh>& mesh)
{
    m_shared_mesh_ = mesh;
    m_enable_calling_
            ? RecalculateBoundingBox()
            : DirectX::BoundingBox::CreateFromPoints(bounds, Vector3(-FLT_MAX,-FLT_MAX, -FLT_MAX), Vector3(FLT_MAX,FLT_MAX,FLT_MAX));
}

void MeshRenderer::DrawBounds()
{
    const auto matrix = BoundsOrigin();
    Gizmos::DrawBounds(bounds, Gizmos::kDefaultColor, matrix);
}

Matrix MeshRenderer::BoundsOrigin()
{
    return GameObject()->Transform()->WorldMatrix();
}
}

CEREAL_REGISTER_TYPE(engine::MeshRenderer)
