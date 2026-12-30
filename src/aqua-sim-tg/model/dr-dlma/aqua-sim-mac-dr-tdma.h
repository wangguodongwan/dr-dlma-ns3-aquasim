// SPDX-License-Identifier: GPL-2.0-only

#ifndef AQUA_SIM_MAC_DR_TDMA_H
#define AQUA_SIM_MAC_DR_TDMA_H

#include "aqua-sim-mac-dr-slotted.h"

namespace ns3
{
class AquaSimMacDrTdma : public AquaSimMacDrSlotted
{
  public:
    static TypeId GetTypeId();
    void SetSlotMask(uint32_t mask);

  private:
    void StartSlot() override;
    uint32_t m_frameLen{};
    uint32_t m_x{};
    uint32_t m_offset{};
    uint32_t m_slotMask{0};
};
} // namespace ns3

#endif
