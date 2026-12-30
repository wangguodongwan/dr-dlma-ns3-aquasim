// SPDX-License-Identifier: GPL-2.0-only

#include "aqua-sim-mac-dr-dlma.h"

#include "ns3/aqua-sim-rl-bridge.h"
#include "ns3/node.h"

namespace ns3
{
NS_OBJECT_ENSURE_REGISTERED(AquaSimMacDrDlma);

TypeId
AquaSimMacDrDlma::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimMacDrDlma")
            .SetParent<AquaSimMacDrSlotted>()
            .AddConstructor<AquaSimMacDrDlma>();
    return tid;
}

void
AquaSimMacDrDlma::DoInitialize()
{
    auto node = GetDevice()->GetNode();
    if (!node->GetObject<AquaSimRlBridge>())
    {
        auto bridge = CreateObject<AquaSimRlBridge>();
        node->AggregateObject(bridge);
    }
    AquaSimMacDrSlotted::DoInitialize();
}

void
AquaSimMacDrDlma::StartSlot()
{
    auto bridge = GetDevice()->GetNode()->GetObject<AquaSimRlBridge>();
    bridge->BeginStep(m_slotSeq, GetDevice()->GetEnergyModel());
    if (IsActive() && bridge->GetAction() == 1 && SendData())
    {
        bridge->RecordDataSent();
    }
}

void
AquaSimMacDrDlma::OnFrame(const DrDlmaHeader& header, double sinrDb)
{
    auto bridge = GetDevice()->GetNode()->GetObject<AquaSimRlBridge>();
    bridge->RecordReception(sinrDb);
    if (header.pktType == DrDlmaHeader::ACK)
    {
        bridge->RecordAck(header.ackTargetId);
    }
}
} // namespace ns3
