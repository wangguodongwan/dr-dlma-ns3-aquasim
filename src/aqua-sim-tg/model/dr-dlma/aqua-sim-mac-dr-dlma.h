// SPDX-License-Identifier: GPL-2.0-only

#ifndef AQUA_SIM_MAC_DR_DLMA_H
#define AQUA_SIM_MAC_DR_DLMA_H

#include "aqua-sim-mac-dr-slotted.h"

namespace ns3
{
class AquaSimMacDrDlma : public AquaSimMacDrSlotted
{
  public:
    static TypeId GetTypeId();

  private:
    void StartSlot() override;
    void DoInitialize() override;
    void OnFrame(const DrDlmaHeader& header, double sinrDb) override;
};
} // namespace ns3

#endif
