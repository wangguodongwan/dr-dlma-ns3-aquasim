// SPDX-License-Identifier: GPL-2.0-only

#ifndef AQUA_SIM_MAC_DR_ALOHA_H
#define AQUA_SIM_MAC_DR_ALOHA_H

#include "aqua-sim-mac-dr-slotted.h"
#include "ns3/random-variable-stream.h"

namespace ns3
{
class AquaSimMacDrAloha : public AquaSimMacDrSlotted
{
  public:
    static TypeId GetTypeId();
    int64_t AssignStreams(int64_t stream) override;

  private:
    void StartSlot() override;
    double m_q{};
    Ptr<UniformRandomVariable> m_rng{CreateObject<UniformRandomVariable>()};
};
} // namespace ns3

#endif
