#pragma once
#include "rendering_constants.h"
#include "Asset/asset_ptr.h"
#include "Components/component.h"
#include "texture_cube.h"

namespace engine
{
/// <summary>
/// SkyboxやShadowのCascadeなど、描画の設定を行うComponentです。
/// </summary>
class RenderingSettingsComponent final : public Component
{
    AssetPtr<TextureCube> m_skybox_cube_;
    std::array<float, RenderingConstants::kShadowCascadeCount> m_cascade_slices_ = {10.0f, 200.0f, 1000.0f};
    // 環境光。CaboRenderingSystemには color * intensity を渡す
    Color m_ambient_color_ = Color(1, 1, 1);
    float m_ambient_intensity_ = 0.25f;
    // 旧エンジンのEffectの描画順。CRSでは使わないが、古いシーンを読むために残している
    uint16_t m_effect_render_queue_ = 5500;

    /// <summary>
    /// Cascadeの区切りを編集するGuiを表示します。
    /// </summary>
    /// <returns>値が変更された場合 true</returns>
    bool ShadowCascadeInspector();

public:
    /// <summary>
    /// SkyboxのTextureとCascadeの区切りをInspectorに表示し、変更された場合は設定を適用します。
    /// </summary>
    void OnInspectorGui() override;
    /// <summary>
    /// 設定を適用します。
    /// </summary>
    void OnAwake() override;

    /// <summary>
    /// SkyboxのTextureとCascadeの区切りを、Skybox、Lighting、DirectionalLightに反映します。
    /// </summary>
    void ApplySettings() const;

    template <class Archive>
    void serialize(Archive &ar, const uint32_t version)
    {
        ar(
            cereal::base_class<Component>(this),
            CEREAL_NVP(m_skybox_cube_)
        );

        if (version >= 2)
            ar(CEREAL_NVP(m_effect_render_queue_));

        if (version >= 3)
            ar(CEREAL_NVP(m_cascade_slices_));

        if (version >= 4)
            ar(CEREAL_NVP(m_ambient_color_), CEREAL_NVP(m_ambient_intensity_));
    }
};
}

CEREAL_CLASS_VERSION(engine::RenderingSettingsComponent, 4)