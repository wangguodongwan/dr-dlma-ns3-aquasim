// SPDX-License-Identifier: GPL-2.0-only

#include "dr-dlma-header.h"

namespace ns3
{
NS_OBJECT_ENSURE_REGISTERED(DrDlmaHeader);

TypeId
DrDlmaHeader::GetTypeId()
{
    static TypeId tid = TypeId("ns3::DrDlmaHeader")
                            .SetParent<MacHeader>()
                            .AddConstructor<DrDlmaHeader>();
    return tid;
}

TypeId
DrDlmaHeader::GetInstanceTypeId() const
{
    return GetTypeId();
}

uint32_t
DrDlmaHeader::GetSerializedSize() const
{
    return MacHeader::GetSerializedSize() + 1 + 4 + 4 + 8;
}

void
DrDlmaHeader::Serialize(Buffer::Iterator i) const
{
    MacHeader::Serialize(i);
    i.Next(MacHeader::GetSerializedSize());
    i.WriteU8(pktType);
    i.WriteHtonU32(srcNodeId);
    i.WriteHtonU32(ackTargetId);
    i.WriteHtonU64(txSlotSeq);
}

uint32_t
DrDlmaHeader::Deserialize(Buffer::Iterator i)
{
    if (i.GetRemainingSize() < GetSerializedSize())
    {
        return 0;
    }
    MacHeader::Deserialize(i);
    i.Next(MacHeader::GetSerializedSize());
    auto type = i.ReadU8();
    if (type != DATA && type != ACK)
    {
        return 0;
    }
    pktType = static_cast<PacketType>(type);
    srcNodeId = i.ReadNtohU32();
    ackTargetId = i.ReadNtohU32();
    txSlotSeq = i.ReadNtohU64();
    return GetSerializedSize();
}

void
DrDlmaHeader::Print(std::ostream& os) const
{
    os << (pktType == DATA ? "DATA" : "ACK") << " src=" << srcNodeId << " slot=" << txSlotSeq;
    if (pktType == ACK)
    {
        os << " target=" << ackTargetId;
    }
}
} // namespace ns3
