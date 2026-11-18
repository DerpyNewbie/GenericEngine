#include "pch.h"
#include "compute_shader_component.h"

#include "gui.h"
#include "Rendering/crs_bridge.h"

namespace engine
{
namespace
{
/// <summary>
/// 予約された実行です。予約した時点のGroupCountで実行します。
/// </summary>
struct PendingDispatch
{
    std::weak_ptr<ComputeShaderComponent> component;
    uint32_t group_count_x;
    uint32_t group_count_y;
    uint32_t group_count_z;
};

std::vector<PendingDispatch> g_pending_dispatches;
bool g_is_flush_registered = false;

/// <summary>
/// 予約された実行を、予約した順にすべて行います。CrsBridge::BeginFrameの直後に呼ばれます。
/// </summary>
void FlushPendingDispatches()
{
    // 実行中に予約が増えても次のフレームに回す
    const auto dispatches = std::move(g_pending_dispatches);
    g_pending_dispatches.clear();

    for (const auto &dispatch : dispatches)
    {
        const auto component = dispatch.component.lock();
        if (component == nullptr)
            continue;

        component->GetMaterial().Dispatch(dispatch.group_count_x, dispatch.group_count_y, dispatch.group_count_z);
    }
}
}

void ComputeShaderComponent::SyncMaterial()
{
    if (m_material_block_ == nullptr)
        m_material_block_ = std::make_shared<MaterialBlock>();

    if (m_material_.Block() != m_material_block_)
        m_material_.SetBlock(m_material_block_);

    if (m_material_.Shader() != m_compute_shader_)
        m_material_.SetShader(m_compute_shader_);
}

void ComputeShaderComponent::Execute()
{
    if (!g_is_flush_registered)
    {
        CrsBridge::on_frame_begin.AddListener(FlushPendingDispatches);
        g_is_flush_registered = true;
    }

    SyncMaterial();
    if (m_compute_shader_.CastedLock() == nullptr)
        return;

    g_pending_dispatches.push_back({
        shared_from_base<ComputeShaderComponent>(), m_group_count_x_, m_group_count_y_, m_group_count_z_
    });
}

void ComputeShaderComponent::CreateMaterialBlock()
{
    m_material_block_ = std::make_shared<MaterialBlock>();
    m_material_.SetShader({});
    SyncMaterial();
}

void ComputeShaderComponent::OnConstructed()
{
    m_material_block_ = std::make_shared<MaterialBlock>();
}

void ComputeShaderComponent::OnInspectorGui()
{
    int group_count_x = static_cast<int>(m_group_count_x_);
    int group_count_y = static_cast<int>(m_group_count_y_);
    int group_count_z = static_cast<int>(m_group_count_z_);

    if (Gui::PropertyField("GroupCount X", group_count_x))
        m_group_count_x_ = group_count_x;
    if (Gui::PropertyField("GroupCount Y", group_count_y))
        m_group_count_y_ = group_count_y;
    if (Gui::PropertyField("GroupCount Z", group_count_z))
        m_group_count_z_ = group_count_z;

    if (Gui::PropertyField("ComputeShader", m_compute_shader_))
        SyncMaterial();

    m_material_.OnInspectorGui();

    if (ImGui::Button("Reconstruct Material Block"))
        CreateMaterialBlock();

    if (m_compute_shader_.CastedLock() == nullptr)
        return;

    ImGui::Checkbox("Enable Update", &m_enable_update_);

    if (ImGui::Button("Execute"))
        Execute();
}

void ComputeShaderComponent::OnUpdate()
{
    if (m_enable_update_)
        Execute();
}

void ComputeShaderComponent::SetGroupCount(const uint32_t group_count_x, const uint32_t group_count_y,
                                           const uint32_t group_count_z)
{
    m_group_count_x_ = group_count_x;
    m_group_count_y_ = group_count_y;
    m_group_count_z_ = group_count_z;
}

bool ComputeShaderComponent::SetBuffer(const std::string &name, const CRS::BufferHandle buffer)
{
    SyncMaterial();
    return m_material_.SetBuffer(name, buffer);
}

ComputeMaterial &ComputeShaderComponent::GetMaterial()
{
    SyncMaterial();
    return m_material_;
}

std::shared_ptr<MaterialBlock> ComputeShaderComponent::GetMaterialBlock()
{
    SyncMaterial();
    return m_material_block_;
}
}

CEREAL_REGISTER_TYPE(engine::ComputeShaderComponent)
