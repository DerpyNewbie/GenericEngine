#include "pch.h"
#include "procedural_renderer.h"

#include "gui.h"

namespace engine
{
void ProceduralRenderer::OnConstructed()
{
    shared_materials.emplace_back(AssetPtr<Material>::FromInstance(Instantiate<Material>()));
}

void ProceduralRenderer::OnInspectorGui()
{
    ImGui::TextWrapped("CaboRenderingSystemでは未対応のため、描画されません。");

    int vertex_count = static_cast<int>(m_vertex_count_);
    if (Gui::PropertyField("Vertex Count", vertex_count))
    {
        m_vertex_count_ = vertex_count;
    }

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

Matrix ProceduralRenderer::BoundsOrigin()
{
    return GameObject()->Transform()->WorldMatrix();
}

void ProceduralRenderer::Render()
{
    // 頂点バッファを使わずに頂点数だけで描く方法が、CaboRenderingSystemにはまだ無い。
    // このComponentを含むシーンを読み込めるように、型と保存データだけ残している
}
}

CEREAL_REGISTER_TYPE(engine::ProceduralRenderer)
