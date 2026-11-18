#pragma once
#include <Effekseer.h>
#include <ThirdParty/Effekseer/include/EffekseerRendererDX12.h>

namespace CRS
{
class ICommandList;
struct RenderView;
}

namespace engine
{
class Engine;
}

/// <summary>
/// EffekseerをCaboRenderingSystem(CRS)の上で動かします。
/// </summary>
/// <remarks>
/// <para>CRSのForwardパイプラインにパスを1つ追加し、各カメラのシーン（HDRのシーンカラー）を描き終えた後、トーンマップの前にエフェクトを描きます。</para>
/// <para>エフェクトの時間はフレームごとに1回（Update）進めます。</para>
/// </remarks>
class EffekseerController
{
    friend class engine::Engine;
    friend class EffekseerRenderPass;

    static constexpr int32_t kMaxInstanceCount = 2000;
    static constexpr int32_t kMaxSquareCount = 8000;

    Effekseer::RefPtr<EffekseerRenderer::SingleFrameMemoryPool> m_memory_pool_;
    Effekseer::RefPtr<EffekseerRenderer::CommandList> m_effekseer_command_list_;
    EffekseerRenderer::RendererRef m_renderer_;
    Effekseer::ManagerRef m_manager_;

    // m_renderer_を作った時の描画先のフォーマット。違うフォーマットのビューには描かない
    DXGI_FORMAT m_color_format_ = DXGI_FORMAT_UNKNOWN;
    DXGI_FORMAT m_depth_format_ = DXGI_FORMAT_UNKNOWN;
    bool m_warned_format_mismatch_ = false;

    static EffekseerController *Instance();
    /// <summary>
    /// Effekseerのレンダラーとマネージャーを作り、CRSのパイプラインに描画パスを追加します。CrsBridge::Initの後に呼びます。
    /// </summary>
    static void Init();
    /// <summary>
    /// エフェクトの時間を1フレーム分進めます。CrsBridge::BeginFrameの前に、フレームごとに1回呼びます。
    /// </summary>
    static void Update();
    /// <summary>
    /// ビューの描画先にエフェクトを描きます。CRSの描画パスから呼ばれます。
    /// </summary>
    static void RenderView(CRS::ICommandList &command_list, const CRS::RenderView &view);

public:
    static Effekseer::ManagerRef Manager();
};
