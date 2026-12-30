// SPDX-License-Identifier: GPL-2.0-only

#include "aqua-sim-mac-dr-aloha.h"

#include "ns3/double.h"

namespace ns3
{
NS_OBJECT_ENSURE_REGISTERED(AquaSimMacDrAloha);

TypeId
AquaSimMacDrAloha::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimMacDrAloha")
            .SetParent<AquaSimMacDrSlotted>()
            .AddConstructor<AquaSimMacDrAloha>()
            .AddAttribute("Q", "Independent send probability per slot.", DoubleValue(0.1),
                          MakeDoubleAccessor(&AquaSimMacDrAloha::m_q),
                          MakeDoubleChecker<double>(0, 1));
    return tid;
}

void
AquaSimMacDrAloha::StartSlot()
{
    if (IsActive() && m_rng->GetValue() < m_q)
    {
        SendData();
    }
}

int64_t
AquaSimMacDrAloha::AssignStreams(int64_t stream)
{
    m_rng->SetStream(stream);
    return 1;
}
} // namespace ns3
