#include "pch.h"
#include "game_object.h"
#include "Asset/asset_ptr.h"
#include "rect_transform.h"
#include "canvas.h"
#include "renderer_2d.h"

namespace engine
{
void Renderer2D::OnAwake()
{
    const auto game_obj = GameObject();
    if (game_obj->GetComponent<RectTransform>() == nullptr)
        game_obj->AddComponent<RectTransform>();
}

void Renderer2D::OnEnabled()
{
    m_canvas_ = AssetPtr<Canvas>::FromManaged(GameObject()->GetComponentInParent<Canvas>());
    if (m_canvas_ != nullptr)
        m_canvas_->AddRenderer(shared_from_base<Renderer2D>());
}

void Renderer2D::OnDisabled()
{
    if (m_canvas_ != nullptr)
        m_canvas_->RemoveRenderer(shared_from_base<Renderer2D>());
}

void Renderer2D::SetCanvas(const std::shared_ptr<Canvas> &canvas)
{
    m_canvas_ = AssetPtr<Canvas>::FromManaged(canvas);
}

Rect Renderer2D::NormalizedRect() const
{
    if (m_canvas_ == nullptr)
    {
        return Rect{Vector2::Zero, Vector2::Zero};
    }

    // 画面の正規化座標は-1..1（幅2）なので、Canvasの半分のサイズで割る
    const auto canvas_size = m_canvas_->CanvasSize() * 0.5f;
    const auto rect_transform = GameObject()->GetComponent<RectTransform>();
    const auto rect = rect_transform->CalculateScreenRect();
    return Rect{rect.pos / canvas_size, rect.size / canvas_size};
}
}

CEREAL_REGISTER_TYPE(engine::Renderer2D)