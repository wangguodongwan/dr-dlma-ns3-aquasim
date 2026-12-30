// SPDX-License-Identifier: GPL-2.0-only

#include "aqua-sim-mac-dr-tdma.h"

#include "ns3/abort.h"
#include "ns3/uinteger.h"

namespace ns3
{
NS_OBJECT_ENSURE_REGISTERED(AquaSimMacDrTdma);

TypeId
AquaSimMacDrTdma::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimMacDrTdma")
            .SetParent<AquaSimMacDrSlotted>()
            .AddConstructor<AquaSimMacDrTdma>()
            .AddAttribute("FrameLen", "Number of slots in each frame.", UintegerValue(10),
                          MakeUintegerAccessor(&AquaSimMacDrTdma::m_frameLen),
                          MakeUintegerChecker<uint32_t>(1))
            .AddAttribute("X", "Number of consecutive occupied slots.", UintegerValue(1),
                          MakeUintegerAccessor(&AquaSimMacDrTdma::m_x),
                          MakeUintegerChecker<uint32_t>())
            .AddAttribute("Offset", "First occupied slot, zero-based, wrapping at FrameLen.",
                          UintegerValue(0), MakeUintegerAccessor(&AquaSimMacDrTdma::m_offset),
                          MakeUintegerChecker<uint32_t>())
            .AddAttribute("SlotMask", "Bit i selects frame slot i. Zero restores X and Offset.",
                          UintegerValue(0), MakeUintegerAccessor(&AquaSimMacDrTdma::m_slotMask),
                          MakeUintegerChecker<uint32_t>());
    return tid;
}

void
AquaSimMacDrTdma::SetSlotMask(uint32_t mask)
{
    m_slotMask = mask;
}

void
AquaSimMacDrTdma::StartSlot()
{
    if (m_slotMask != 0)
    {
        const auto index = m_slotSeq % m_frameLen;
        if (index < 32 && (m_slotMask & (uint32_t{1} << index)))
        {
            SendData();
        }
        return;
    }
    NS_ABORT_MSG_IF(m_x > m_frameLen || m_offset >= m_frameLen, "Invalid TDMA X or Offset");
    const uint64_t phase = (m_slotSeq % m_frameLen + m_frameLen - m_offset) % m_frameLen;
    if (phase < m_x)
    {
        SendData();
    }
}
} // namespace ns3
