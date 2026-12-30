// SPDX-License-Identifier: GPL-2.0-only

#include "aqua-sim-mac-dr-slotted.h"

#include "aqua-sim-mac-dr-ap.h"

#include "ns3/abort.h"
#include "ns3/aqua-sim-channel.h"
#include "ns3/aqua-sim-modulation-ofdm.h"
#include "ns3/aqua-sim-phy-cmn.h"
#include "ns3/aqua-sim-propagation-simple.h"
#include "ns3/aqua-sim-trailer.h"
#include "ns3/boolean.h"
#include "ns3/mobility-model.h"
#include "ns3/node.h"
#include "ns3/pointer.h"
#include "ns3/simulator.h"
#include "ns3/uinteger.h"

namespace ns3
{
NS_OBJECT_ENSURE_REGISTERED(AquaSimMacDrSlotted);

// Stock OFDM defers init() until 10 ms. Prime the same built-in objects for
// slot zero. Their scheduled init() recomputes the same values at 10 ms.
// All modulation selection, TxTime, energy and packet processing stay in Cmn.
class DrDlmaPhyCmn : public AquaSimPhyCmn
{
  public:
    static TypeId GetTypeId()
    {
        static TypeId tid = TypeId("ns3::DrDlmaPhyCmn")
                                .SetParent<AquaSimPhyCmn>()
                                .AddConstructor<DrDlmaPhyCmn>();
        return tid;
    }

    DrDlmaPhyCmn()
    {
        for (const auto& [id, modulation] : modulations)
        {
            DynamicCast<AquaSimModulationOFDM>(modulation)->init();
        }
    }
};
NS_OBJECT_ENSURE_REGISTERED(DrDlmaPhyCmn);

TypeId
AquaSimMacDrSlotted::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimMacDrSlotted")
            .SetParent<AquaSimMac>()
            .AddAttribute("SlotLen", "Duration of one DATA/ACK slot.", TimeValue(Seconds(1)),
                          MakeTimeAccessor(&AquaSimMacDrSlotted::m_slotLen),
                          MakeTimeChecker(TimeStep(2)))
            .AddAttribute("DataBytes", "DATA payload in bytes, excluding MAC header.",
                          UintegerValue(48), MakeUintegerAccessor(&AquaSimMacDrSlotted::m_dataBytes),
                          MakeUintegerChecker<uint32_t>(0, 65535))
            .AddAttribute("AckBytes", "Optional ACK payload in bytes, excluding MAC header.",
                          UintegerValue(0), MakeUintegerAccessor(&AquaSimMacDrSlotted::m_ackBytes),
                          MakeUintegerChecker<uint32_t>(0, 65535))
            .AddAttribute("ModeId", "Built-in AquaSimPhyCmn OFDM mode (2 = QPSK).",
                          UintegerValue(2), MakeUintegerAccessor(&AquaSimMacDrSlotted::m_modeId),
                          MakeUintegerChecker<uint8_t>(1, 5))
            .AddAttribute("Active", "Allow transmission while keeping the receive clock running.",
                          BooleanValue(true), MakeBooleanAccessor(&AquaSimMacDrSlotted::SetActive,
                                                                 &AquaSimMacDrSlotted::IsActive),
                          MakeBooleanChecker())
            .AddAttribute("ApAddress", "AP AquaSim16 address. 65535 requests discovery.",
                          UintegerValue(UINT16_MAX),
                          MakeUintegerAccessor(&AquaSimMacDrSlotted::m_apAddress),
                          MakeUintegerChecker<uint16_t>())
            .AddAttribute("ApNodeId", "AP ns-3 node ID. UINT32_MAX requests discovery.",
                          UintegerValue(UINT32_MAX),
                          MakeUintegerAccessor(&AquaSimMacDrSlotted::m_apId),
                          MakeUintegerChecker<uint32_t>());
    return tid;
}

void
AquaSimMacDrSlotted::SetActive(bool active)
{
    m_active = active;
}

bool
AquaSimMacDrSlotted::IsActive() const
{
    return m_active;
}

void
AquaSimMacDrSlotted::ResolveAp()
{
    // Explicit coordinates also work when the AP is absent from this device list.
    if (m_apAddress != UINT16_MAX && m_apId != UINT32_MAX)
    {
        return;
    }

    auto channel = Phy()->GetChannel();
    Ptr<AquaSimNetDevice> match;
    for (size_t i = 0; i < channel->GetNDevices(); ++i)
    {
        auto dev = DynamicCast<AquaSimNetDevice>(channel->GetDevice(i));
        if (!dev || !DynamicCast<AquaSimMacDrAp>(dev->GetMac()) ||
            (m_apId != UINT32_MAX && dev->GetNode()->GetId() != m_apId) ||
            (m_apAddress != UINT16_MAX &&
             AquaSimAddress::ConvertFrom(dev->GetAddress()).GetAsInt() != m_apAddress))
        {
            continue;
        }
        NS_ABORT_MSG_IF(match, "Ambiguous AP. Configure ApAddress and ApNodeId");
        match = dev;
    }
    NS_ABORT_MSG_IF(!match, "No matching AP. Configure ApAddress and ApNodeId");
    m_apAddress = AquaSimAddress::ConvertFrom(match->GetAddress()).GetAsInt();
    m_apId = match->GetNode()->GetId();
}

void
AquaSimMacDrSlotted::DoInitialize()
{
    AquaSimMac::DoInitialize();
    NS_ABORT_MSG_IF(!DynamicCast<AquaSimPhyCmn>(Phy()) || !Phy()->EM(),
                    "DR-DLMA requires AquaSimPhyCmn and an energy model");
    PointerValue prop;
    Phy()->GetChannel()->GetAttribute("SetProp", prop);
    NS_ABORT_MSG_IF(!prop.Get<AquaSimSimplePropagation>(), "Select AquaSimSimplePropagation");
    NS_ABORT_MSG_IF(!GetDevice()->GetNode()->GetObject<MobilityModel>(), "Missing mobility model");
    ResolveAp();

    // Plain Cmn must wait for the deferred OFDM init before the first full slot.
    // The early-initializing variant can start on the current boundary, including t=0.
    const auto now = Simulator::Now();
    const auto ready = DynamicCast<DrDlmaPhyCmn>(Phy()) ? now : now + MilliSeconds(10);
    const auto ticks = m_slotLen.GetTimeStep();
    const auto remainder = ready.GetTimeStep() % ticks;
    m_tick = Simulator::Schedule(ready - now + TimeStep(remainder ? ticks - remainder : 0),
                                 &AquaSimMacDrSlotted::Tick, this);
}

void
AquaSimMacDrSlotted::CheckTiming(Time duration)
{
    // Underwater propagation may span many complete slots.
    NS_ABORT_MSG_IF(duration <= Seconds(0) || duration > MilliSeconds(150) || duration >= HalfSlot(),
                    "Invalid PHY TxTime " << duration << " for slot " << m_slotLen);
}

Time
AquaSimMacDrSlotted::HalfSlot() const
{
    return m_slotLen / 2;
}

void
AquaSimMacDrSlotted::Tick()
{
    m_start = Simulator::Now();
    m_slotSeq = m_start.GetTimeStep() / m_slotLen.GetTimeStep();
    StartSlot();
    m_tick = Simulator::Schedule(m_slotLen, &AquaSimMacDrSlotted::Tick, this);
}

bool
AquaSimMacDrSlotted::Transmit(DrDlmaHeader::PacketType type, uint32_t target)
{
    if (!m_active || GetDevice()->FailureStatus() || Phy()->EM()->GetEnergy() <= 0)
    {
        return false;
    }
    const bool ack = type == DrDlmaHeader::ACK;
    DrDlmaHeader header;
    header.SetSA(m_address);
    header.SetDA(ack ? AquaSimAddress::GetBroadcast() : AquaSimAddress(m_apAddress));
    header.SetDemuxPType(MacHeader::UWPTYPE_OTHER);
    header.pktType = type;
    header.srcNodeId = GetDevice()->GetNode()->GetId();
    header.ackTargetId = target;
    header.txSlotSeq = m_slotSeq;

    AquaSimTrailer trailer;
    trailer.SetSAddr(header.GetSA());
    trailer.SetDAddr(header.GetDA());
    trailer.SetNextHop(header.GetDA());
    trailer.SetModeId(m_modeId);
    trailer.SetBandId(0);
    trailer.SetSinr(0); // Replaced on reception by AquaSimSignalCache::SubmitPkt.
    trailer.SetRouteTxTime(Simulator::Now());

    auto packet = Create<Packet>(ack ? m_ackBytes : m_dataBytes);
    packet->AddHeader(header);
    packet->AddTrailer(trailer);
    CheckTiming(Phy()->calcTxTime(packet));
    return SendDown(packet);
}

bool
AquaSimMacDrSlotted::SendData()
{
    return Transmit(DrDlmaHeader::DATA, 0);
}

bool
AquaSimMacDrSlotted::SendAck(uint32_t target)
{
    return Transmit(DrDlmaHeader::ACK, target);
}

bool
AquaSimMacDrSlotted::RecvProcess(Ptr<Packet> packet)
{
    DrDlmaHeader header;
    AquaSimTrailer trailer;
    if (packet->GetSize() < getHeaderSize() + trailer.GetSerializedSize() ||
        !packet->PeekHeader(header) || !packet->PeekTrailer(trailer) ||
        trailer.GetModeId() != m_modeId || header.txSlotSeq > m_slotSeq ||
        header.GetSA() != trailer.GetSAddr() || header.GetDA() != trailer.GetDAddr() ||
        header.GetDemuxPType() != MacHeader::UWPTYPE_OTHER)
    {
        return false;
    }

    const Time elapsed = Simulator::Now() - m_start;
    if (header.pktType == DrDlmaHeader::DATA)
    {
        if (elapsed >= HalfSlot() || header.GetDA().GetAsInt() != m_apAddress || header.srcNodeId == m_apId)
        {
            return false;
        }
    }
    else if (elapsed < HalfSlot() || elapsed >= m_slotLen || header.srcNodeId != m_apId ||
             header.GetSA().GetAsInt() != m_apAddress || header.GetDA() != AquaSimAddress::GetBroadcast())
    {
        return false;
    }
    OnFrame(header, trailer.GetSinr());
    return true;
}

void
AquaSimMacDrSlotted::OnFrame(const DrDlmaHeader&, double)
{
    // Legacy stations do not adapt to feedback.
}

bool
AquaSimMacDrSlotted::TxProcess(Ptr<Packet>)
{
    // Saturated traffic is generated exclusively at slot boundaries.
    return false;
}

uint32_t
AquaSimMacDrSlotted::getHeaderSize()
{
    return DrDlmaHeader().GetSerializedSize();
}

int64_t
AquaSimMacDrSlotted::AssignStreams(int64_t)
{
    return 0;
}

void
AquaSimMacDrSlotted::DoDispose()
{
    m_tick.Cancel();
    AquaSimMac::DoDispose();
}
} // namespace ns3
