#include "pch.h"
#include "texture_cube_importer.h"

#include "serializer.h"
#include "Rendering/texture_cube.h"

namespace engine
{
std::vector<std::string> TextureCubeImporter::SupportedExtensions()
{
    return {".cubemap"};
}

bool TextureCubeImporter::IsCompatibleWith(const std::shared_ptr<Object> object)
{
    return std::dynamic_pointer_cast<TextureCube>(object) != nullptr;
}

void TextureCubeImporter::OnImport(AssetDescriptor *ctx)
{
    Serializer serializer;
    std::ifstream is(ctx->AssetPath());
    const auto tex_cube = serializer.Load<TextureCube>(is);
    if (tex_cube == nullptr)
    {
        ctx->LogImportError("Failed to load serialized object");
        return;
    }

    ctx->SetMainObject(tex_cube);
}

void TextureCubeImporter::OnExport(AssetDescriptor *ctx)
{
    const auto texture_cube = std::dynamic_pointer_cast<TextureCube>(ctx->MainObject());
    if (texture_cube == nullptr)
    {
        // ファイルを開く前に確認する（開くと中身が空になるため）
        ctx->LogImportError("This object cannot be exported with TextureCubeImporter");
        return;
    }

    // assertの中で呼ぶとReleaseでは保存されず、空のファイルだけが残る
    Serializer serializer;
    std::ofstream os(ctx->AssetPath());
    if (!serializer.Save<TextureCube>(os, texture_cube))
        ctx->LogImportError("Failed to save TextureCube");
}
}