#pragma once

/// <summary>
/// 描画に関する定数です。
/// </summary>
namespace engine::RenderingConstants
{
static constexpr int kShadowCascadeCount = 3;
static constexpr int kMaxLightCount = 10;
static constexpr Vector2 kShadowMapSize = {4096, 4096};
static constexpr UINT kMaxShadowMapCount = 10;
}