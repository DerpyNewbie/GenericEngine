#include "pch.h"

#include "texture2d.h"

#include <stb_image.h>

#include <assimp/texture.h>
#include <CaboRenderingSystem/RHI/D3D12/d3d12_render_device.h>

#include "gui.h"
#include "crs_bridge.h"
#include "Asset/asset_database.h"
#include "CaboRenderingSystem/render_engine.h"

#pragma comment(lib, "DirectXTex.lib")

using namespace DirectX;

namespace engine
{
constexpr std::array<std::string_view, 7> kWicFormats = {".png", ".jpg", ".jpeg", ".bmp", ".dds", ".gif", ".wdp"};

Texture2D::kImageFormat Texture2D::GetImageFormat(const path &file_path)
{
    {
        auto ext = file_path.extension().string();
        std::ranges::transform(ext, ext.begin(), tolower);
        if (std::ranges::find(kWicFormats, ext) != kWicFormats.end())
        {
            return kImageFormat::kWic;
        }

        if (ext == ".tga")
        {
            return kImageFormat::kTga;
        }

        return kImageFormat::kUnknown;
    }
}

void Texture2D::LoadFromAiTexture(aiTexture *ai_texture)
{
    unsigned char *pixels;
    int width = 0, height = 0, channels = 0;

    if (ai_texture->mHeight == 0)
    {
        pixels = stbi_load_from_memory(
            reinterpret_cast<const unsigned char *>(ai_texture->pcData),
            ai_texture->mWidth,
            &width,
            &height,
            &channels,
            4
        );
        m_tex_data_.reserve(width * height * sizeof(PackedVector::XMCOLOR));
    }
    else
    {
        width = ai_texture->mWidth;
        height = ai_texture->mHeight;
        pixels = reinterpret_cast<unsigned char *>(ai_texture->pcData);
    }
    m_width_ = width;
    m_height_ = height;
    m_format_ = DXGI_FORMAT_R8G8B8A8_UNORM;
    m_tex_data_.resize(width * height);
    memcpy(m_tex_data_.data(), pixels, width * height * sizeof(PackedVector::XMCOLOR));

    if (pixels)
    {
        stbi_image_free(pixels);
    }
}

bool Texture2D::ConvertToRgba8(ScratchImage &scratch, TexMetadata &metadata)
{
    const auto format = scratch.GetMetadata().format;
    if (format == DXGI_FORMAT_R8G8B8A8_UNORM || format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB)
    {
        metadata = scratch.GetMetadata();
        return true;
    }

    // sRGBかどうかを合わせて変換する(違うと値がガンマ変換されてしまう)
    const auto target = IsSRGB(format) ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
    ScratchImage converted;
    HRESULT hr;
    if (IsCompressed(format))
        hr = Decompress(*scratch.GetImage(0, 0, 0), target, converted);
    else
        hr = Convert(*scratch.GetImage(0, 0, 0), target, TEX_FILTER_DEFAULT, TEX_THRESHOLD_DEFAULT, converted);

    if (FAILED(hr))
        return false;

    scratch = std::move(converted);
    metadata = scratch.GetMetadata();
    return true;
}

void Texture2D::LoadMetadata(const path &file_path, TexMetadata &metadata, ScratchImage &scratch)
{
    const auto format = GetImageFormat(file_path);
    HRESULT hr;

    switch (format)
    {
    case kImageFormat::kWic: {
        ScratchImage temp_scratch;
        hr = LoadFromWICFile(file_path.c_str(), WIC_FLAGS_NONE, &metadata, temp_scratch);
        hr = FlipRotate(
            temp_scratch.GetImages(),
            temp_scratch.GetImageCount(),
            temp_scratch.GetMetadata(),
            TEX_FR_FLIP_VERTICAL,
            scratch
        );
        break;
    }
    case kImageFormat::kTga: {
        hr = LoadFromTGAFile(file_path.c_str(), &metadata, scratch);
        break;
    }
    default: {
        Logger::Error<Texture2D>("Unsupported image format");
    }
    }

    if (FAILED(hr))
    {
        Logger::Error<Texture2D>("Failed load texture");
    }
}

void Texture2D::CacheData()
{
    const auto asset_descriptor = AssetDatabase::GetAssetDescriptor(Guid());
    //internalだったらキャッシュできないよ
    if (asset_descriptor == nullptr)
        return;

    const auto path = asset_descriptor->AssetPath();

    TexMetadata metadata;
    ScratchImage scratch;

    LoadMetadata(path, metadata, scratch);
    m_width_ = static_cast<UINT>(metadata.width);
    m_height_ = static_cast<UINT>(metadata.height);
    m_format_ = metadata.format;
    m_mip_level_ = static_cast<UINT16>(metadata.mipLevels);
}

std::vector<PackedVector::XMCOLOR> Texture2D::GetPixels()
{
    const auto asset_descriptor = AssetDatabase::GetAssetDescriptor(Guid());
    //internalなテクスチャだったらそのまま返す
    if (asset_descriptor == nullptr)
        return m_tex_data_;

    const auto path = asset_descriptor->AssetPath();

    std::vector<PackedVector::XMCOLOR> result;
    TexMetadata metadata;
    ScratchImage scratch;

    LoadMetadata(path, metadata, scratch);

    // 下のループは1ピクセル4バイトのR,G,B,Aとして読むので、BGRAやグレースケールはここでそろえる
    if (scratch.GetImageCount() == 0 || !ConvertToRgba8(scratch, metadata))
    {
        Logger::Error<Texture2D>("Failed to convert texture to R8G8B8A8: %s", path.string().c_str());
        return m_tex_data_;
    }

    const auto img = scratch.GetImage(0, 0, 0);
    const uint8_t *src = img->pixels;
    const size_t pixel_count = img->width * img->height;

    m_width_ = static_cast<UINT>(metadata.width);
    m_height_ = static_cast<UINT>(metadata.height);
    m_format_ = metadata.format;
    // 読み込むのは先頭のミップだけ
    m_mip_level_ = 1;
    result.reserve(pixel_count);

    for (UINT i = 0; i < pixel_count; ++i)
    {
        const uint8_t r = src[i * 4 + 0];
        const uint8_t g = src[i * 4 + 1];
        const uint8_t b = src[i * 4 + 2];
        const uint8_t a = src[i * 4 + 3];

        PackedVector::XMCOLOR color;
        color.b = r;
        color.g = g;
        color.r = b;
        color.a = a;

        result.emplace_back(color);
    }

    return result;
}

uint32_t Texture2D::Width()
{
    if (m_width_ != 0)
        return m_width_;

    CacheData();
    return m_width_;
}

uint32_t Texture2D::Height()
{
    if (m_height_ != 0)
        return m_height_;

    CacheData();
    return m_height_;
}

uint16_t Texture2D::MipLevel()
{
    if (m_mip_level_ != UINT16_MAX)
        return m_mip_level_;

    CacheData();
    return m_mip_level_;
}

DXGI_FORMAT Texture2D::Format()
{
    if (m_format_ != DXGI_FORMAT_UNKNOWN)
        return m_format_;

    CacheData();
    return m_format_;
}

std::shared_ptr<CRS::Texture> Texture2D::CreateGpuTexture()
{
    const auto pixels = GetPixels();
    if (pixels.empty() || Width() == 0 || Height() == 0)
        return nullptr;

    CRS::TextureDesc desc;
    desc.width = Width();
    desc.height = Height();
    // sRGBの画像はsRGBのテクスチャで作り、サンプリング時にリニアへ変換させる（旧エンジンと同じ見た目にする）
    desc.format = IsSRGB(Format()) ? CRS::Format::R8G8B8A8_UNorm_sRGB : CRS::Format::R8G8B8A8_UNorm;
    desc.usage = CRS::TextureUsage::ShaderResource;
    desc.initial_data = pixels.data();
    desc.initial_row_pitch = desc.width * sizeof(PackedVector::XMCOLOR);
    desc.debug_name = Name();
    return std::make_shared<CRS::Texture>(CrsBridge::Crs().Device(), desc);
}

bool Texture2D::IsGpuTextureUpToDate() const
{
    return true;
}

CRS::TextureHandle Texture2D::GpuTexture()
{
    if (m_gpu_texture_ == nullptr || !m_gpu_texture_->IsValid() || !IsGpuTextureUpToDate())
        m_gpu_texture_ = CreateGpuTexture();

    return m_gpu_texture_ ? m_gpu_texture_->GetHandle() : CRS::TextureHandle{};
}

void Texture2D::ReleaseGpuTexture()
{
    m_gpu_texture_.reset();
}

void Texture2D::OnDestroy()
{
    ReleaseGpuTexture();
}

Texture2D::Texture2D(uint32_t width, uint32_t height, uint16_t mip_level, DXGI_FORMAT format) : m_width_(width),
    m_height_(height), m_mip_level_(mip_level), m_format_(format)
{}

void Texture2D::OnInspectorGui()
{
    ImGui::Text("Texture2D");
    ImGui::Text("Width: %d", m_width_);
    ImGui::Text("Height: %d", m_height_);
    ImGui::Text("Mip Level: %d", m_mip_level_);

    // このフレームだけ有効なSRVを置いて、ImGuiで表示する
    const auto gpu_texture = GpuTexture();
    const auto preview_handle = gpu_texture.IsValid()
                                    ? CrsBridge::Device().GetTransientSrv(gpu_texture)
                                    : D3D12_GPU_DESCRIPTOR_HANDLE{};

    if (preview_handle.ptr != 0)
    {
        const auto ratio = m_width_ > 0 ? static_cast<float>(m_height_) / static_cast<float>(m_width_) : 1.0f;
        const auto max_width = ImGui::CalcItemWidth();
        static float scale = 1.0f;
        ImGui::SliderFloat("Preview Scale", &scale, 0.1f, 1.0f);
        ImGui::Image(preview_handle.ptr, ImVec2(scale * max_width, scale * max_width * ratio));
    }
    else
    {
        ImGui::Text("Could not preview the texture.");
    }
}
}

CEREAL_REGISTER_TYPE(engine::Texture2D)
