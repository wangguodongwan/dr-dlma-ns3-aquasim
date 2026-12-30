// SPDX-License-Identifier: GPL-2.0-only

#ifndef AQUA_SIM_MAC_DR_SLOTTED_H
#define AQUA_SIM_MAC_DR_SLOTTED_H

#include "dr-dlma-header.h"

#include "ns3/aqua-sim-mac.h"
#include "ns3/event-id.h"

namespace ns3
{
/// Saturated slotted MAC. Use ns3::DrDlmaPhyCmn for native OFDM ready at t=0.
/// Before installing devices, configure ns3::AquaSimModulation::preTime (e.g. 0.05 s)
/// and select a payload for which the complete MAC frame fits the TxTime budget.
class AquaSimMacDrSlotted : public AquaSimMac
{
  public:
    static TypeId GetTypeId();
    void SetActive(bool active);
    bool IsActive() const;
    bool RecvProcess(Ptr<Packet> packet) final;
    bool TxProcess(Ptr<Packet>) final;
    int64_t AssignStreams(int64_t stream) override;
    uint32_t getHeaderSize() override;

  protected:
    void DoInitialize() override;
    void DoDispose() override;
    virtual void StartSlot() = 0;
    virtual void OnFrame(const DrDlmaHeader& header, double sinrDb);
    bool SendData();
    bool SendAck(uint32_t target);
    Time HalfSlot() const;
    uint64_t m_slotSeq{0};

  private:
    void Tick();
    void ResolveAp();
    bool Transmit(DrDlmaHeader::PacketType type, uint32_t target);
    void CheckTiming(Time duration);
    Time m_slotLen;
    Time m_start;
    bool m_active{true};
    uint8_t m_modeId{2};
    uint32_t m_dataBytes{};
    uint32_t m_ackBytes{};
    uint16_t m_apAddress{UINT16_MAX};
    uint32_t m_apId{UINT32_MAX};
    EventId m_tick;
};
} // namespace ns3

#endif
