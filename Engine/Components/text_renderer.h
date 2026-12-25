#pragma once
#include "renderer.h"
#include "Asset/asset_ptr.h"
#include "Rendering/font_data.h"

namespace engine
{

/// <summary>
/// 文字列を描画するRendererです。
/// </summary>
class TextRenderer : public Renderer
{
public:
    Vector2 position;
    AssetPtr<FontData> font_data;
    std::string string;
    Color color;
    float rotation;
    Vector2 origin;
    float scale = 1.0f;
    uint16_t render_queue;

    void OnInspectorGui() override;
    /// <summary>
    /// positionとscaleの基準になる画面(既定のWindow)に対する、今のWindowの大きさの割合を返します。
    /// Windowのピクセル座標をpositionに設定するときは、この値で割ります。
    /// </summary>
    static Vector2 ScreenScale();

    /// <summary>
    /// 文字列を、Windowの大きさに合わせて拡大縮小し、CaboRenderingSystemのUIとして登録します。
    /// </summary>
    void Render() override;

    /// <summary>
    /// boundsの基準となるMatrixとして、現在描画中のCameraのWorldMatrixを返します。
    /// </summary>
    Matrix BoundsOrigin() override;

    template <class Archive>
    void serialize(Archive &ar, const uint32_t version)
    {
        ar(
            cereal::base_class<Renderer>(this),
            CEREAL_NVP(position),
            CEREAL_NVP(font_data),
            CEREAL_NVP(color),
            CEREAL_NVP(string)
        );

        if (version >= 2)
        {
            ar(
                CEREAL_NVP(rotation),
                CEREAL_NVP(origin),
                CEREAL_NVP(scale)
            );
        }

        if (version >= 3)
        {
            ar(
                CEREAL_NVP(render_queue)
            );
        }
    }
};
}

CEREAL_CLASS_VERSION(engine::TextRenderer, 3)