#pragma once
#include "component.h"
#include "renderer.h"
#include "Rendering/material.h"
#include "Rendering/mesh.h"
#include "CaboRenderingSystem/Scene/mesh_renderer_data_store.h"

namespace engine
{
/// <summary>
/// Meshを描画するRendererです。描画データはCaboRenderingSystemに登録します。
/// </summary>
class MeshRenderer : public Renderer
{
    /// <summary>
    /// boundsの基準となるMatrixとして、自身のWorldMatrixを返します。
    /// </summary>
    Matrix BoundsOrigin() override;

protected:
    static bool m_draw_bounds_;

    AssetPtr<Mesh> m_shared_mesh_;
    // 影を落とすかどうか（Skyboxなど、影を落としたくないMeshではfalseにする）
    bool m_cast_shadow_ = true;
    // 1回の描画で描くインスタンスの数
    uint32_t m_instance_count_ = 1;
    // インスタンスごとの包む球。有効なら、見えるインスタンスだけをGPUで選んで描く（実行時に設定するので保存しない）
    CRS::BufferHandle m_instance_bounds_;
    // カリングを行うかどうか
    bool m_enable_calling_ = true;

    // CaboRenderingSystemに登録した描画データのID
    CRS::MeshRendererId m_crs_id_;

    /// <summary>
    /// 非表示になった時に、CaboRenderingSystemから描画データを取り除きます。
    /// </summary>
    void OnVisibilityChanged(bool visible) override;
    /// <summary>
    /// Meshの描画データをCaboRenderingSystemに登録 / 更新します。
    /// </summary>
    /// <param name="world">WorldMatrix</param>
    /// <param name="local_bounds">worldを基準としたbounds</param>
    void SubmitToRenderer(const Matrix &world, const DirectX::BoundingBox &local_bounds,
                          CRS::BufferHandle bone_buffer = {}, CRS::BufferHandle previous_bone_buffer = {});

    /// <summary>
    /// boundsをGizmosで描画します。
    /// </summary>
    void DrawBounds();
    /// <summary>
    /// Meshの頂点からboundsを計算し直します。
    /// </summary>
    void RecalculateBoundingBox();

public:

    bool buffer_creation_failed = false;

    void OnInspectorGui() override;
    void OnAwake() override;
    /// <summary>
    /// Meshの描画データをCaboRenderingSystemに登録 / 更新します。
    /// </summary>
    void Render() override;

    /// <summary>
    /// 描画するMeshを設定し、boundsを計算し直します。
    /// </summary>
    /// <param name="mesh">描画するMesh</param>
    void SetSharedMesh(const AssetPtr<Mesh> &mesh);

    /// <summary>
    /// 描画するMeshを取得します。
    /// </summary>
    AssetPtr<Mesh> GetSharedMesh()
    {
        return m_shared_mesh_;
    }

    /// <summary>
    /// 1回の描画で描くインスタンスの数を設定します。1より小さい値は1にします。
    /// </summary>
    void SetInstanceCount(const uint32_t count)
    {
        m_instance_count_ = std::max(count, 1u);
    }

    /// <summary>
    /// 1回の描画で描くインスタンスの数を取得します。
    /// </summary>
    uint32_t GetInstanceCount() const
    {
        return m_instance_count_;
    }

    /// <summary>
    /// インスタンスごとの包む球を設定し、見えるインスタンスだけをGPUで選んで描くようにします。シーンには保存されません。
    /// 使うMaterialのShaderは、SV_InstanceIDをResolveInstanceId（crs_common.hlsli）で元の番号に戻す必要があります。
    /// </summary>
    /// <param name="bounds">StructuredBuffer&lt;float4&gt;（xyz: ワールド座標の中心, w: 半径。負なら描かない）。
    /// 無効なハンドルなら、全インスタンスを描きます</param>
    void SetInstanceBounds(const CRS::BufferHandle bounds)
    {
        m_instance_bounds_ = bounds;
    }

    template <class Archive>
    void serialize(Archive &ar, const uint32_t version)
    {
        ar(
            cereal::base_class<Renderer>(this),
            CEREAL_NVP(m_shared_mesh_)
        );

        if (version >= 4)
            ar(CEREAL_NVP(m_cast_shadow_));

        if (version >= 7)
            ar(CEREAL_NVP(m_instance_count_));

        if (version >= 8)
            ar(CEREAL_NVP(m_enable_calling_));
    }
};
}

CEREAL_CLASS_VERSION(engine::MeshRenderer, 8)
