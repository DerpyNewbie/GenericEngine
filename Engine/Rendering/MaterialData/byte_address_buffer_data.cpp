#include "pch.h"
#include "byte_address_buffer_data.h"

#include "gui.h"

engine::ByteAddressBufferData::ByteAddressBufferData(const ShaderParameter &shader_param) : BufferDataBase(shader_param)
{}

void engine::ByteAddressBufferData::OnInspectorGui()
{
    int elem_count = static_cast<int>(m_element_count_);
    if (Gui::PropertyField("Count", elem_count))
        SetCount(static_cast<size_t>(elem_count));
}

void engine::ByteAddressBufferData::SetCount(const size_t count)
{
    m_element_count_ = count;

    m_data_.resize(sizeof(uint8_t) * m_element_count_);

    is_dirty = true;
    is_size_changed = true;
}

void engine::ByteAddressBufferData::SetData(const void *data)
{
    auto dst = m_data_.data();

    memcpy(dst, data, m_element_count_ * sizeof(uint8_t));

    is_dirty = true;
}

void *engine::ByteAddressBufferData::Data()
{
    // 読み込んだデータが要素数より少ない場合(古いシーンなど)は、0で埋めて大きさを合わせる
    if (m_data_.size() < m_element_count_)
        m_data_.resize(m_element_count_);

    return m_data_.data();
}

size_t engine::ByteAddressBufferData::Count() const
{
    return m_element_count_;
}

engine::kBufferType engine::ByteAddressBufferData::BufferType()
{
    return kBufferType_ByteAddressBuffer;
}

CEREAL_REGISTER_TYPE(engine::ByteAddressBufferData)