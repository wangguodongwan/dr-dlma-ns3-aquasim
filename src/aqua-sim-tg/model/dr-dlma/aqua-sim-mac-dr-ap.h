// SPDX-License-Identifier: GPL-2.0-only

#ifndef AQUA_SIM_MAC_DR_AP_H
#define AQUA_SIM_MAC_DR_AP_H

#include "aqua-sim-mac-dr-slotted.h"

namespace ns3
{
class AquaSimMacDrAp : public AquaSimMacDrSlotted
{
  public:
    static TypeId GetTypeId();

  private:
    void StartSlot() override;
    void OnFrame(const DrDlmaHeader& header, double sinrDb) override;
    void SendFeedback();
    void DoDispose() override;
    EventId m_feedback;
    uint32_t m_decoded{0};
    uint32_t m_sender{0};
};
} // namespace ns3

#endif
