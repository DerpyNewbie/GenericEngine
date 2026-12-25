#include "pch.h"
#include "gui.h"
#include "text_renderer.h"
#include "game_object.h"
#include "application.h"
#include "Components/camera_component.h"
#include "Rendering/crs_bridge.h"

using namespace DirectX;

namespace engine
{
void TextRenderer::OnInspectorGui()
{
    Renderer::OnInspectorGui();
    float pos[2];
    EngineUtil::ToFloat2(pos, position);
    if (ImGui::InputFloat2("position", pos))
    {
        position.x = pos[0];
        position.y = pos[1];
    }
    float col[4];
    EngineUtil::ToFloat4(col, color);
    if (ImGui::InputFloat4("color", col))
    {
        color.x = col[0];
        color.y = col[1];
        color.z = col[2];
        color.w = col[3];
    }

    Gui::PropertyField<FontData>("font data", font_data);
    char buf[256];
    strncpy_s(buf, sizeof(buf), string.c_str(), _TRUNCATE);
    buf[sizeof(buf) - 1] = '\0';

    if (ImGui::InputText("text", buf, sizeof(buf), 0))
    {
        string = buf;
    }
}

Vector2 TextRenderer::ScreenScale()
{
    // シーンの文字は、既定のWindow(1920x1080に枠の分を足した大きさ)のピクセル座標で配置されている
    constexpr float reference_width = 1936.0f;
    constexpr float reference_height = 1119.0f;
    return Vector2(static_cast<float>(Application::WindowWidth()) / reference_width,
                   static_cast<float>(Application::WindowHeight()) / reference_height);
}

void TextRenderer::Render()
{
    const auto screen_scale = ScreenScale();
    // originは文字列の中の基準点（UIButtonLabelは中央にする）。positionにoriginが来るように、scale倍して描く
    CrsBridge::AddUiText(font_data, position * screen_scale, string, color, origin,
                         scale * std::min(screen_scale.x, screen_scale.y));
}

Matrix TextRenderer::BoundsOrigin()
{
    const auto camera = CameraComponent::Main();
    const auto camera_pos = camera ? camera->GameObject()->Transform()->WorldMatrix() : Matrix::Identity;
    return camera_pos;
}
}

CEREAL_REGISTER_TYPE(engine::TextRenderer)