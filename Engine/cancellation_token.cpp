#include "pch.h"
#include "cancellation_token.h"


bool CancellationToken::IsCancellationRequested() const
{
    return m_state_ && m_state_->cancelled.load(std::memory_order_acquire);
}
