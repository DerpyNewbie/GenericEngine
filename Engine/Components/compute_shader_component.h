#pragma once
#include "component.h"
#include "Asset/asset_ptr.h"
#include "Rendering/compute_material.h"
#include "Rendering/compute_shader.h"

namespace engine
{
/// <summary>
/// ComputeShaderをGameObjectから実行するComponentです。
/// </summary>
/// <remarks>
/// <para>Executeは実行を予約するだけで、実際の実行は次のフレームの描画の始め（CrsBridge::BeginFrameの直後）に、予約した順で行います。</para>
/// <para>バッファはMaterial::SetGlobalBuffer、定数はMaterialBlock（GetMaterial().Block()）かMaterial::SetGlobal〜で設定します。</para>
/// </remarks>
class ComputeShaderComponent : public Component
{
    // 保存用。読み込み後にm_material_へ渡す
    std::shared_ptr<MaterialBlock> m_material_block_;
    AssetPtr<ComputeShader> m_compute_shader_;
    uint32_t m_group_count_x_ = 1;
    uint32_t m_group_count_y_ = 1;
    uint32_t m_group_count_z_ = 1;

    bool m_enable_update_ = false;

    ComputeMaterial m_material_;

    /// <summary>
    /// m_compute_shader_とm_material_block_をm_material_に反映します。
    /// </summary>
    void SyncMaterial();
    /// <summary>
    /// 今のComputeShaderに合わせて、定数のMaterialBlockを作り直します。
    /// </summary>
    void CreateMaterialBlock();

public:
    void OnConstructed() override;
    void OnInspectorGui() override;
    void OnUpdate() override;

    /// <summary>
    /// 今のGroupCountで実行を予約します。実際の実行は次の描画の始めに行います。
    /// </summary>
    void Execute();

    void SetGroupCountX(const uint32_t group_count_x)
    {
        m_group_count_x_ = group_count_x;
    }
    void SetGroupCountY(const uint32_t group_count_y)
    {
        m_group_count_y_ = group_count_y;
    }
    void SetGroupCountZ(const uint32_t group_count_z)
    {
        m_group_count_z_ = group_count_z;
    }

    void SetGroupCount(uint32_t group_count_x, uint32_t group_count_y, uint32_t group_count_z);

    /// <summary>
    /// バッファを設定します（全体で共有するものはMaterial::SetGlobalBufferを使います）。
    /// </summary>
    bool SetBuffer(const std::string &name, CRS::BufferHandle buffer);

    /// <summary>
    /// 実行に使うComputeMaterialを取得します（定数の設定など）。
    /// </summary>
    ComputeMaterial &GetMaterial();
    /// <summary>
    /// 定数の値を持つMaterialBlockを取得します。
    /// </summary>
    std::shared_ptr<MaterialBlock> GetMaterialBlock();

    template <class Archive>
    void serialize(Archive &ar, const uint32_t version)
    {
        ar(
            cereal::base_class<Component>(this),
            CEREAL_NVP(m_compute_shader_),
            CEREAL_NVP(m_material_block_),
            CEREAL_NVP(m_group_count_x_),
            CEREAL_NVP(m_group_count_y_),
            CEREAL_NVP(m_group_count_z_)
        );

        if (version >= 2)
        {
            ar(CEREAL_NVP(m_enable_update_));
        }
    }
};
}

CEREAL_CLASS_VERSION(engine::ComputeShaderComponent, 2)
