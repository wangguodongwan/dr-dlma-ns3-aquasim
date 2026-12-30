// SPDX-License-Identifier: GPL-2.0-only

#include "aqua-sim-rl-bridge.h"

#include "ns3/abort.h"
#include "ns3/aqua-sim-energy-model.h"
#include "ns3/node.h"

namespace ns3
{
NS_OBJECT_ENSURE_REGISTERED(AquaSimRlBridge);

TypeId
AquaSimRlBridge::GetTypeId()
{
    static TypeId tid = TypeId("ns3::AquaSimRlBridge")
                            .SetParent<Object>()
                            .AddConstructor<AquaSimRlBridge>();
    return tid;
}

void
AquaSimRlBridge::SetAction(int action)
{
    NS_ABORT_MSG_IF(action != 0 && action != 1, "Expected action 0 or 1");
    m_action = action;
}

int
AquaSimRlBridge::GetAction() const
{
    return m_action;
}

void
AquaSimRlBridge::ResetStepStats()
{
    const auto seq = m_stats.slotSeq;
    m_stats = {};
    m_stats.slotSeq = seq;
    m_startJ = m_energy ? m_energy->GetEnergy() : 0;
}

void
AquaSimRlBridge::BeginStep(uint64_t slotSeq, Ptr<AquaSimEnergyModel> energy)
{
    if (m_energy)
    {
        m_previous = GetStepStats();
    }
    m_energy = energy;
    ResetStepStats();
    m_stats.slotSeq = slotSeq;
}

void
AquaSimRlBridge::RecordDataSent()
{
    m_stats.dataSent = true;
}

void
AquaSimRlBridge::RecordReception(double sinrDb)
{
    m_stats.lastSinrDb = sinrDb;
}

void
AquaSimRlBridge::RecordAck(uint32_t targetId)
{
    m_stats.ackReceived = true;
    m_stats.ackTargetId = targetId;
    m_stats.selfSuccess = targetId == GetObject<Node>()->GetId();
}

AquaSimRlBridge::StepStats
AquaSimRlBridge::GetStepStats() const
{
    auto stats = m_stats;
    if (m_energy)
    {
        stats.energyJ = m_startJ - m_energy->GetEnergy();
    }
    return stats;
}

std::optional<AquaSimRlBridge::StepStats>
AquaSimRlBridge::GetPreviousStepStats() const
{
    return m_previous;
}

void
AquaSimRlBridge::DoDispose()
{
    m_energy = nullptr;
    Object::DoDispose();
}
} // namespace ns3
