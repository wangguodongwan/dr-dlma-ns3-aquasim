// SPDX-License-Identifier: GPL-2.0-only

#include "aqua-sim-mac-dr-ap.h"

#include "ns3/simulator.h"

namespace ns3
{
NS_OBJECT_ENSURE_REGISTERED(AquaSimMacDrAp);

TypeId
AquaSimMacDrAp::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimMacDrAp")
            .SetParent<AquaSimMacDrSlotted>()
            .AddConstructor<AquaSimMacDrAp>();
    return tid;
}

void
AquaSimMacDrAp::StartSlot()
{
    m_decoded = 0;
    if (!IsActive())
    {
        return;
    }
    m_feedback = Simulator::Schedule(HalfSlot(), &AquaSimMacDrAp::SendFeedback, this);
}

void
AquaSimMacDrAp::OnFrame(const DrDlmaHeader& header, double)
{
    if (header.pktType == DrDlmaHeader::DATA)
    {
        ++m_decoded;
        m_sender = header.srcNodeId;
    }
}

void
AquaSimMacDrAp::SendFeedback()
{
    if (m_decoded == 1)
    {
        SendAck(m_sender);
    }
}

void
AquaSimMacDrAp::DoDispose()
{
    m_feedback.Cancel();
    AquaSimMacDrSlotted::DoDispose();
}
} // namespace ns3
