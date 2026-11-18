#include "pch.h"
#include "structured_buffer_data.h"

#include "gui.h"

namespace engine
{
StructuredBufferData::StructuredBufferData() : BufferDataBase(ShaderParameter())
{}

StructuredBufferData::StructuredBufferData(const ShaderParameter &shader_param) : BufferDataBase(shader_param)
{
    // total_sizeには、Shaderで宣言された1要素のバイト数が入っている
    if (shader_param.total_size > 0)
        SetStride(shader_param.total_size);
}

void StructuredBufferData::OnInspectorGui()
{
    int count = static_cast<int>(m_count_);
    if (Gui::PropertyField("Count", count))
        SetCount(static_cast<size_t>(count));
}

void StructuredBufferData::SetStride(const size_t stride)
{
    m_stride_ = stride;

    m_data_.resize(m_stride_ * m_count_);

    is_dirty = true;
    is_size_changed = true;
}

void StructuredBufferData::SetCount(const size_t count)
{
    m_count_ = count;

    m_data_.resize(m_stride_ * m_count_);

    is_dirty = true;
    is_size_changed = true;
}

void StructuredBufferData::SetData(const void *data)
{
    auto dst = m_data_.data();

    memcpy(dst, data, Size());

    is_dirty = true;
}

void *StructuredBufferData::Data()
{
    // 読み込んだデータが要素数より少ない場合(古いシーンなど)は、0で埋めて大きさを合わせる
    if (m_data_.size() < Size())
        m_data_.resize(Size());

    return m_data_.data();
}

size_t StructuredBufferData::Stride() const
{
    return m_stride_;
}

size_t StructuredBufferData::Count() const
{
    return m_count_;
}

size_t StructuredBufferData::Size() const
{
    return m_stride_ * m_count_;
}

kBufferType StructuredBufferData::BufferType()
{
    return kBufferType_StructuredBuffer;
}
}

CEREAL_REGISTER_TYPE(engine::StructuredBufferData)