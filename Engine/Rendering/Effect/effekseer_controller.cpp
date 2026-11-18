#include "pch.h"
#include "effekseer_controller.h"

#include "effekseer_util.h"
#include "engine_time.h"
#include "Rendering/crs_bridge.h"
#include "CaboRenderingSystem/render_engine.h"
#include "CaboRenderingSystem/Pipeline/i_render_pass.h"
#include "CaboRenderingSystem/RHI/D3D12/d3d12_command_list.h"
#include "CaboRenderingSystem/RHI/D3D12/d3d12_render_device.h"

namespace
{
// ForwardパイプラインのシーンカラーとCameraの深度バッファのフォーマット
constexpr auto kSceneColorFormat = CRS::Format::R16G16B16A16_Float;
constexpr auto kSceneDepthFormat = CRS::Format::D32_Float;

DXGI_FORMAT ToDxgi(const CRS::Format format)
{
    switch (format)
    {
    case CRS::Format::R8G8B8A8_UNorm:
        return DXGI_FORMAT_R8G8B8A8_UNORM;
    case CRS::Format::R8G8B8A8_UNorm_sRGB:
        return DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    case CRS::Format::B8G8R8A8_UNorm:
        return DXGI_FORMAT_B8G8R8A8_UNORM;
    case CRS::Format::R16G16B16A16_Float:
        return DXGI_FORMAT_R16G16B16A16_FLOAT;
    case CRS::Format::R32G32B32A32_Float:
        return DXGI_FORMAT_R32G32B32A32_FLOAT;
    case CRS::Format::D32_Float:
        return DXGI_FORMAT_D32_FLOAT;
    default:
        return DXGI_FORMAT_UNKNOWN;
    }
}
}

/// <summary>
/// CRSのForwardパイプラインに追加する、Effekseerの描画パスです。
/// カメラのビュー（影とCompositeを除く）で、シーンを描き終えた後に実行されます。
/// </summary>
class EffekseerRenderPass final : public CRS::IRenderPass
{
public:
    CRS::PassTag GetTag() const override
    {
        return CRS::PassTag::Forward;
    }

    const char *GetName() const override
    {
        return "Effekseer";
    }

    bool UsesDrawList() const override
    {
        return false;
    }

    bool AcceptsView(const CRS::RenderView &view, const CRS::FrameSnapshot &) const override
    {
        return view.kind == CRS::RenderViewKind::Camera && !view.depth_only && view.color_target.IsValid() &&
               view.sample_count == 1;
    }

    void Execute(const CRS::PassContext &context) override
    {
        EffekseerController::RenderView(context.command_list, context.view);
    }
};

EffekseerController *EffekseerController::Instance()
{
    static EffekseerController instance;
    return &instance;
}

void EffekseerController::Init()
{
    const auto instance = Instance();
    auto &device = engine::CrsBridge::Device();

    instance->m_color_format_ = ToDxgi(kSceneColorFormat);
    instance->m_depth_format_ = ToDxgi(kSceneDepthFormat);

    const auto graphics_device = EffekseerRendererDX12::CreateGraphicsDevice(
        device.NativeDevice(), device.NativeQueue(), static_cast<int32_t>(CRS::kMaxFramesInFlight));
    instance->m_renderer_ = EffekseerRendererDX12::Create(graphics_device, &instance->m_color_format_, 1,
                                                          instance->m_depth_format_, false, kMaxSquareCount);
    if (instance->m_renderer_ == nullptr)
    {
        engine::Logger::Error<EffekseerController>("Failed to create the Effekseer renderer");
        return;
    }

    instance->m_memory_pool_ = EffekseerRenderer::CreateSingleFrameMemoryPool(instance->m_renderer_->GetGraphicsDevice());
    instance->m_effekseer_command_list_ = EffekseerRenderer::CreateCommandList(
        instance->m_renderer_->GetGraphicsDevice(), instance->m_memory_pool_);

    instance->m_manager_ = Effekseer::Manager::Create(kMaxInstanceCount);
    instance->m_manager_->SetSpriteRenderer(instance->m_renderer_->CreateSpriteRenderer());
    instance->m_manager_->SetRibbonRenderer(instance->m_renderer_->CreateRibbonRenderer());
    instance->m_manager_->SetRingRenderer(instance->m_renderer_->CreateRingRenderer());
    instance->m_manager_->SetTrackRenderer(instance->m_renderer_->CreateTrackRenderer());
    instance->m_manager_->SetModelRenderer(instance->m_renderer_->CreateModelRenderer());

    instance->m_manager_->SetTextureLoader(instance->m_renderer_->CreateTextureLoader());
    instance->m_manager_->SetModelLoader(instance->m_renderer_->CreateModelLoader());
    instance->m_manager_->SetMaterialLoader(instance->m_renderer_->CreateMaterialLoader());

    engine::CrsBridge::Crs().Pipeline().AddPass(std::make_unique<EffekseerRenderPass>());
}

void EffekseerController::Update()
{
    const auto instance = Instance();
    if (instance->m_manager_ == nullptr)
        return;

    // Effekseerは60fpsを1とした速さで進める
    const float update_speed = engine::Time::GetDeltaTime() * 60.0f;
    instance->m_manager_->Update(update_speed);
    instance->m_memory_pool_->NewFrame();
}

void EffekseerController::RenderView(CRS::ICommandList &command_list, const CRS::RenderView &view)
{
    const auto instance = Instance();
    if (instance->m_renderer_ == nullptr)
        return;

    if (view.color_format != kSceneColorFormat || (view.depth_target.IsValid() && view.depth_format !=
                                                    kSceneDepthFormat))
    {
        if (!instance->m_warned_format_mismatch_)
        {
            engine::Logger::Warn<EffekseerController>("Skipped drawing effects: the render target format does not match");
            instance->m_warned_format_mismatch_ = true;
        }
        return;
    }

    command_list.Transition(view.color_target, CRS::ResourceState::RenderTarget);
    if (view.depth_target.IsValid())
        command_list.Transition(view.depth_target, CRS::ResourceState::DepthWrite);

    CRS::RenderPassDesc pass;
    pass.color_targets[0] = view.color_target;
    pass.color_target_count = 1;
    pass.depth_target = view.depth_target;
    pass.depth_slice = view.depth_slice;
    command_list.BeginRenderPass(pass);
    command_list.SetViewport(view.viewport);
    command_list.SetScissor(view.scissor);

    const auto native_list = static_cast<ID3D12GraphicsCommandList *>(command_list.GetNativeCommandList());
    EffekseerRendererDX12::BeginCommandList(instance->m_effekseer_command_list_, native_list);
    instance->m_renderer_->SetCommandList(instance->m_effekseer_command_list_);

    const auto camera_matrix = EffekseerUtil::ToMatrix44(view.view);
    const auto projection_matrix = EffekseerUtil::ToMatrix44(view.projection);
    instance->m_renderer_->SetCameraMatrix(camera_matrix);
    instance->m_renderer_->SetProjectionMatrix(projection_matrix);

    // カメラのculling_maskに含まれるレイヤーのエフェクトだけを描く（UIだけを描くカメラには描かない）
    Effekseer::Manager::DrawParameter draw_parameter;
    Effekseer::Matrix44::Mul(draw_parameter.ViewProjectionMatrix, camera_matrix, projection_matrix);
    draw_parameter.CameraPosition = Effekseer::Vector3D(view.position.x, view.position.y, view.position.z);
    draw_parameter.CameraCullingMask = static_cast<int32_t>(view.culling_mask);

    instance->m_renderer_->BeginRendering();
    instance->m_manager_->Draw(draw_parameter);
    instance->m_renderer_->EndRendering();

    instance->m_renderer_->SetCommandList(nullptr);
    EffekseerRendererDX12::EndCommandList(instance->m_effekseer_command_list_);

    command_list.EndRenderPass();

    // Effekseerがルートシグネチャ・PSO・ディスクリプタヒープを変えたので、CRSに設定し直させる
    static_cast<CRS::D3D12CommandList &>(command_list).InvalidateState();
}

Effekseer::ManagerRef EffekseerController::Manager()
{
    return Instance()->m_manager_;
}
