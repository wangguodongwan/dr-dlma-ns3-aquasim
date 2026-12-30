// SPDX-License-Identifier: GPL-2.0-only

#ifndef DR_DLMA_HEADER_H
#define DR_DLMA_HEADER_H

#include "ns3/aqua-sim-header-mac.h"

namespace ns3
{
/// The first five bytes remain readable as a plain MacHeader by AquaSimPhy.
class DrDlmaHeader : public MacHeader
{
  public:
    enum PacketType : uint8_t
    {
        DATA = 1,
        ACK = 2
    };

    static TypeId GetTypeId();
    TypeId GetInstanceTypeId() const override;
    uint32_t GetSerializedSize() const override;
    void Serialize(Buffer::Iterator start) const override;
    uint32_t Deserialize(Buffer::Iterator start) override;
    void Print(std::ostream& os) const override;

    PacketType pktType{DATA};
    uint32_t srcNodeId{0};
    uint32_t ackTargetId{0}; ///< Meaningful only for ACK. Node zero is valid.
    uint64_t txSlotSeq{0};
};
} // namespace ns3

#endif
