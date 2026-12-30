/*
 * Copyright (c) 2021, 2026 Jilin University
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 *         SpinachAn <anbn22@mails.jlu.edu.cn>
 */

#include "aqua-sim-mac-aloha-pure.h"

#include "aqua-sim-trailer.h"

#include "ns3/log.h"
#include "ns3/nstime.h"
#include "ns3/packet.h"
#include "ns3/random-variable-stream.h"
#include "ns3/simulator.h"
#include "ns3/uinteger.h"

#include <algorithm>

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("AquaSimPAloha");
NS_OBJECT_ENSURE_REGISTERED(PAlohaHeader);
NS_OBJECT_ENSURE_REGISTERED(AquaSimPAloha);

PAlohaHeader::PAlohaHeader()
    : m_pktType(DATA),
      m_pktSeq(0)
{
}

PAlohaHeader::~PAlohaHeader()
{
}

TypeId
PAlohaHeader::GetTypeId()
{
    static TypeId tid = TypeId("ns3::PAlohaHeader")
                            .SetParent<MacHeader>()
                            .SetGroupName("aqua-sim")
                            .AddConstructor<PAlohaHeader>();
    return tid;
}

TypeId
PAlohaHeader::GetInstanceTypeId() const
{
    return GetTypeId();
}

void
PAlohaHeader::Print(std::ostream& os) const
{
    const MacHeader* macHeader = this;
    macHeader->Print(os);
    os << "ALOHA(type=" << (GetPktType() == DATA ? "DATA" : "ACK")
       << ", seq=" << static_cast<uint32_t>(GetPktSeq()) << ")";
}

uint32_t
PAlohaHeader::GetSerializedSize() const
{
    return MacHeader::GetSerializedSize() + 1;
}

void
PAlohaHeader::Serialize(Buffer::Iterator start) const
{
    MacHeader::Serialize(start);
    start.Next(MacHeader::GetSerializedSize());

    uint8_t combined = ((GetPktType() & 0x01) << 7) | (GetPktSeq() & 0x7F);
    start.WriteU8(combined);
}

uint32_t
PAlohaHeader::Deserialize(Buffer::Iterator start)
{
    MacHeader::Deserialize(start);
    start.Next(MacHeader::GetSerializedSize());

    uint8_t combined = start.ReadU8();
    SetPktType((combined >> 7) & 0x01);
    SetPktSeq(combined & 0x7F);
    return GetSerializedSize();
}

void
PAlohaHeader::SetPktType(uint8_t pktType)
{
    if (pktType > 1)
    {
        NS_LOG_WARN("Invalid packet type " << static_cast<uint32_t>(pktType)
                                           << ", should be 0 (DATA) or 1 (ACK)");
    }
    m_pktType = pktType & 0x01;
}

void
PAlohaHeader::SetPktSeq(uint8_t pktSeq)
{
    if (pktSeq > 127)
    {
        NS_LOG_WARN("Packet sequence number " << static_cast<uint32_t>(pktSeq)
                                              << " exceeds maximum of 127, will be truncated");
    }
    m_pktSeq = pktSeq & 0x7F;
}

uint8_t
PAlohaHeader::GetPktType() const
{
    return m_pktType;
}

uint8_t
PAlohaHeader::GetPktSeq() const
{
    return m_pktSeq;
}

TypeId
AquaSimPAloha::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimPAloha")
            .SetParent<AquaSimMac>()
            .AddConstructor<AquaSimPAloha>()
            .AddAttribute("MaxBackoff",
                          "Maximum random backoff before retransmission.",
                          TimeValue(Seconds(1.5)),
                          MakeTimeAccessor(&AquaSimPAloha::m_maxBackoff),
                          MakeTimeChecker(Seconds(0), Seconds(30)))
            .AddAttribute("MaxRetransmissions",
                          "Maximum number of unicast DATA retransmissions.",
                          UintegerValue(3),
                          MakeUintegerAccessor(&AquaSimPAloha::m_maxRetransmissions),
                          MakeUintegerChecker<uint32_t>())
            .AddAttribute("SeqCacheSize",
                          "Number of recent DATA sequence numbers remembered per sender.",
                          UintegerValue(10),
                          MakeUintegerAccessor(&AquaSimPAloha::m_seqCacheSize),
                          MakeUintegerChecker<uint32_t>(1));
    return tid;
}

AquaSimPAloha::AquaSimPAloha()
    : AquaSimMac(),
      m_rand(CreateObject<UniformRandomVariable>())
{
}

AquaSimPAloha::~AquaSimPAloha()
{
}

void
AquaSimPAloha::DoInitialize()
{
    NS_LOG_FUNCTION(this);
    m_maxPropDelay = GetDevice()->GetPhy()->GetTransRange() / 1500.0;
    AquaSimMac::DoInitialize();
}

int64_t
AquaSimPAloha::AssignStreams(int64_t stream)
{
    NS_LOG_FUNCTION(this << stream);
    m_rand->SetStream(stream);
    return 1;
}

bool
AquaSimPAloha::TxProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this << pkt);
    NS_ASSERT_MSG(pkt != nullptr, "TxProcess got a null packet");

    AquaSimTrailer ast;
    pkt->PeekTrailer(ast);

    PAlohaHeader alohaHeader;
    AquaSimAddress receiver = ast.GetNextHop();

    alohaHeader.SetSA(m_address);
    alohaHeader.SetDA(receiver);
    alohaHeader.SetPktType(PAlohaHeader::DATA);
    alohaHeader.SetPktSeq(receiver.IsBroadcast() ? 0 : AllocateSequenceNumber(receiver));

    pkt->AddHeader(alohaHeader);
    m_pktQue.push(pkt);
    NS_LOG_DEBUG("Aloha " << m_address << " enqueue DATA to " << receiver << " seq "
                          << static_cast<uint32_t>(alohaHeader.GetPktSeq())
                          << " q=" << m_pktQue.size());

    if (m_alohaStatus == PAlohaStatus::PASSIVE)
    {
        EnterPassiveAndTrySend();
    }

    return true;
}

bool
AquaSimPAloha::RecvProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this << pkt);

    NS_ASSERT_MSG(pkt != nullptr, "Received null packet");

    AquaSimTrailer ast;
    pkt->PeekTrailer(ast);

    PAlohaHeader alohaHeader;
    pkt->RemoveHeader(alohaHeader);

    const AquaSimAddress sender = alohaHeader.GetSA();
    const AquaSimAddress receiver = alohaHeader.GetDA();
    const AquaSimAddress myAddr = m_address;

    if (receiver != myAddr && receiver != AquaSimAddress::GetBroadcast())
    {
        NS_LOG_DEBUG("Aloha " << m_address << " drop pkt to " << receiver);
        pkt = 0;
        return true;
    }

    if (alohaHeader.GetPktType() == PAlohaHeader::ACK)
    {
        if (IsExpectedAck(sender, alohaHeader.GetPktSeq()))
        {
            NS_ASSERT_MSG(!m_pktQue.empty(), "ACK wait context requires a queued packet");
            NS_LOG_INFO("Aloha " << m_address << " rx ACK from " << sender << " seq "
                                 << static_cast<uint32_t>(alohaHeader.GetPktSeq()));
            m_backoffEvent.Cancel();
            ResetAckWait();
            m_retryCount = 0;
            m_pktQue.front() = 0;
            m_pktQue.pop();
            EnterPassiveAndTrySend();
        }
        else
        {
            NS_LOG_DEBUG("Aloha " << m_address << " ignore ACK from " << sender << " seq "
                                  << static_cast<uint32_t>(alohaHeader.GetPktSeq()));
        }

        pkt = 0;
        return true;
    }

    NS_ASSERT(alohaHeader.GetPktType() == PAlohaHeader::DATA);

    if (receiver == AquaSimAddress::GetBroadcast())
    {
        NS_LOG_INFO("Aloha " << m_address << " rx DATA bcast from " << sender);
        Simulator::Schedule(MilliSeconds(10), &AquaSimPAloha::SendUp, this, pkt->Copy());
        // SendUp(pkt->Copy());
        pkt = 0;
        return true;
    }

    const uint8_t seq = alohaHeader.GetPktSeq();
    const bool duplicate = IsDuplicatePacket(sender, seq);
    NS_LOG_INFO("Aloha " << m_address << " rx DATA from " << sender << " seq "
                         << static_cast<uint32_t>(seq));

    if (GetDevice()->GetTransmissionStatus() == NIDLE)
    {
        ReplyAck(sender, seq, ast);
    }
    else
    {
        NS_LOG_INFO("Aloha " << m_address << " skip ACK to " << sender << " seq "
                              << static_cast<uint32_t>(seq) << " busy");
    }

    if (!duplicate)
    {
        RememberPacket(sender, seq);
        Simulator::Schedule(MilliSeconds(10), &AquaSimPAloha::SendUp, this, pkt->Copy());
        // SendUp(pkt->Copy());
    }
    else
    {
        NS_LOG_DEBUG("Aloha " << m_address << " dup DATA from " << sender << " seq "
                              << static_cast<uint32_t>(seq));
    }

    pkt = 0;
    return true;
}

void
AquaSimPAloha::EnterPassiveAndTrySend()
{
    m_alohaStatus = PAlohaStatus::PASSIVE;
    NS_LOG_DEBUG("Aloha " << m_address << " enter PASSIVE");
    SendDataPacket();
}

void
AquaSimPAloha::HandlePassiveRetry()
{
    if (m_alohaStatus != PAlohaStatus::PASSIVE)
    {
        return;
    }

    NS_LOG_DEBUG("Aloha " << m_address << " passive retry");
    SendDataPacket();
}

void
AquaSimPAloha::SchedulePassiveRetry()
{
    NS_LOG_FUNCTION(this << m_address);
    if (m_alohaStatus != PAlohaStatus::PASSIVE || m_passiveRetryEvent.IsPending())
    {
        return;
    }

    NS_LOG_DEBUG("Aloha " << m_address << " schedule passive retry");
    m_passiveRetryEvent =
        Simulator::Schedule(GetPassiveRetryDelay(), &AquaSimPAloha::HandlePassiveRetry, this);
}

bool
AquaSimPAloha::SendDataPacket()
{
    // 此处状态如果不为PASSIVE，说明协议有问题，需检查协议实现逻辑
    if (m_alohaStatus != PAlohaStatus::PASSIVE)
    {
        NS_LOG_ERROR("Aloha " << m_address << " send outside PASSIVE");
    }
    NS_ASSERT(m_alohaStatus == PAlohaStatus::PASSIVE);

    if (m_pktQue.empty())
    {
        return false;
    }

    if (GetDevice()->GetTransmissionStatus() == SLEEP)
    {
        NS_LOG_DEBUG("Aloha " << m_address << " wake for DATA");
        PowerOn();
    }

    if (GetDevice()->GetTransmissionStatus() != NIDLE)
    {
        NS_LOG_DEBUG("Aloha " << m_address << " defer DATA busy");
        SchedulePassiveRetry();
        return false;
    }

    Ptr<Packet> pkt = m_pktQue.front()->Copy();
    PAlohaHeader alohaHeader;
    pkt->PeekHeader(alohaHeader);
    const Time dataTxTime = GetTxTime(pkt);
    const Time ackTimeout = alohaHeader.GetDA().IsBroadcast() ? Time(0) : GetAckTimeout(pkt);

    if (!SendDown(pkt))
    {
        NS_LOG_WARN("Aloha " << m_address << " DATA tx fail to " << alohaHeader.GetDA() << " seq "
                             << static_cast<uint32_t>(alohaHeader.GetPktSeq()));
        SchedulePassiveRetry();
        return false;
    }

    if (alohaHeader.GetDA().IsBroadcast())
    {
        NS_LOG_INFO("Aloha " << m_address << " tx DATA bcast");
        m_passiveRetryEvent.Cancel();
        m_pktQue.front() = 0;
        m_pktQue.pop();
        m_passiveRetryEvent =
            Simulator::Schedule(dataTxTime, &AquaSimPAloha::EnterPassiveAndTrySend, this);
        return true;
    }

    NS_LOG_INFO("Aloha " << m_address << " tx DATA to " << alohaHeader.GetDA() << " seq "
                         << static_cast<uint32_t>(alohaHeader.GetPktSeq()));
    m_alohaStatus = PAlohaStatus::WAITACK;
    m_waitAckDest = alohaHeader.GetDA();
    m_waitAckSeq = alohaHeader.GetPktSeq();
    NS_LOG_DEBUG("Aloha " << m_address << " wait ACK from " << alohaHeader.GetDA() << " seq "
                          << static_cast<uint32_t>(m_waitAckSeq)
                          << " t=" << ackTimeout.As(Time::S));
    m_ackTimeoutEvent = Simulator::Schedule(ackTimeout, &AquaSimPAloha::HandleAckTimeout, this);
    return true;
}

bool
AquaSimPAloha::ReplyAck(AquaSimAddress receiver, uint8_t seq, const AquaSimTrailer& receivedTrailer)
{
    if (GetDevice()->GetTransmissionStatus() == SLEEP)
    {
        NS_LOG_DEBUG("Aloha " << m_address << " wake for ACK");
        PowerOn();
    }

    if (GetDevice()->GetTransmissionStatus() != NIDLE)
    {
        NS_LOG_DEBUG("Aloha " << m_address << " ACK skip to " << receiver << " seq "
                              << static_cast<uint32_t>(seq) << " busy");
        return false;
    }

    if (!SendDown(MakeAck(receiver, seq, receivedTrailer)))
    {
        NS_LOG_WARN("Aloha " << m_address << " ACK tx fail to " << receiver << " seq "
                             << static_cast<uint32_t>(seq));
        return false;
    }

    NS_LOG_INFO("Aloha " << m_address << " tx ACK to " << receiver << " seq "
                         << static_cast<uint32_t>(seq));
    return true;
}

Ptr<Packet>
AquaSimPAloha::MakeAck(AquaSimAddress receiver, uint8_t seq, const AquaSimTrailer& receivedTrailer)
{
    Ptr<Packet> pkt = Create<Packet>();

    PAlohaHeader alohaHeader;
    alohaHeader.SetSA(m_address);
    alohaHeader.SetDA(receiver);
    alohaHeader.SetPktSeq(seq);
    alohaHeader.SetPktType(PAlohaHeader::ACK);

    AquaSimTrailer ast;
    ast.SetNextHop(receiver);
    ast.SetSAddr(m_address);
    ast.SetDAddr(receiver);
    ast.SetModeId(receivedTrailer.GetModeId());
    ast.SetBandId(receivedTrailer.GetBandId());
    ast.SetDemuxPType(MacHeader::UWPTYPE_OTHER);

    pkt->AddHeader(alohaHeader);
    pkt->AddTrailer(ast);
    return pkt;
}

void
AquaSimPAloha::HandleAckTimeout()
{
    if (m_alohaStatus != PAlohaStatus::WAITACK || m_pktQue.empty() || !m_waitAckDest.has_value())
    {
        NS_LOG_ERROR("Aloha " << m_address << " invalid ACK timeout state");
    }
    NS_ASSERT_MSG(m_alohaStatus == PAlohaStatus::WAITACK,
                  "ACK timeout should only occur in WAITACK state");
    NS_ASSERT_MSG(!m_pktQue.empty(), "WAITACK state requires a queued packet");
    NS_ASSERT_MSG(m_waitAckDest.has_value(), "WAITACK state requires a valid ACK destination");

    m_ackTimeoutEvent.Cancel();
    NS_LOG_DEBUG("Aloha " << m_address << " ACK timeout from " << m_waitAckDest.value() << " seq "
                          << static_cast<uint32_t>(m_waitAckSeq) << " retry " << (m_retryCount + 1)
                          << "/" << m_maxRetransmissions);

    if (m_retryCount < m_maxRetransmissions)
    {
        ++m_retryCount;
        StartBackoff();
        return;
    }

    m_retryCount = 0;
    NS_LOG_WARN("Aloha " << m_address << " drop DATA to " << m_waitAckDest.value() << " seq "
                         << static_cast<uint32_t>(m_waitAckSeq));
    ResetAckWait();
    m_pktQue.front() = 0;
    m_pktQue.pop();
    EnterPassiveAndTrySend();
}

void
AquaSimPAloha::HandleBackoffTimeout()
{
    if (m_alohaStatus != PAlohaStatus::BACKOFF)
    {
        return;
    }

    NS_LOG_DEBUG("Aloha " << m_address << " backoff done");
    ResetAckWait();
    EnterPassiveAndTrySend();
}

void
AquaSimPAloha::StartBackoff()
{
    m_alohaStatus = PAlohaStatus::BACKOFF;

    const double maxBackoff = m_maxBackoff.GetSeconds();
    const Time backoff = Seconds(m_rand->GetValue(0.0, maxBackoff));
    NS_LOG_DEBUG("Aloha " << m_address << " backoff " << backoff.As(Time::S) << " to "
                          << m_waitAckDest.value() << " seq "
                          << static_cast<uint32_t>(m_waitAckSeq));
    m_backoffEvent = Simulator::Schedule(backoff, &AquaSimPAloha::HandleBackoffTimeout, this);
}

void
AquaSimPAloha::ResetAckWait()
{
    m_ackTimeoutEvent.Cancel();
    m_waitAckDest.reset();
    m_waitAckSeq = 0;
}

uint8_t
AquaSimPAloha::AllocateSequenceNumber(AquaSimAddress receiver)
{
    auto it = m_nextPktSeq.find(receiver);
    if (it == m_nextPktSeq.end())
    {
        m_nextPktSeq[receiver] = 2;
        return 1;
    }

    const uint8_t seq = it->second;
    it->second = (seq >= 127) ? 1 : (seq + 1);
    return seq;
}

bool
AquaSimPAloha::IsExpectedAck(AquaSimAddress sender, uint8_t seq) const
{
    if (m_alohaStatus != PAlohaStatus::WAITACK && m_alohaStatus != PAlohaStatus::BACKOFF)
    {
        return false;
    }

    NS_ASSERT_MSG(m_waitAckDest.has_value(), "ACK wait context requires a valid ACK destination");
    return (sender == m_waitAckDest.value()) && (seq == m_waitAckSeq);
}

bool
AquaSimPAloha::IsDuplicatePacket(AquaSimAddress sender, uint8_t seq) const
{
    auto it = m_recentRxSeqs.find(sender);
    if (it == m_recentRxSeqs.end())
    {
        return false;
    }

    const auto& cache = it->second;
    return std::find(cache.begin(), cache.end(), seq) != cache.end();
}

void
AquaSimPAloha::RememberPacket(AquaSimAddress sender, uint8_t seq)
{
    SequenceCache& cache = m_recentRxSeqs[sender];
    cache.push_back(seq);

    while (cache.size() > m_seqCacheSize)
    {
        cache.pop_front();
    }
}

Time
AquaSimPAloha::GetAckTimeout(Ptr<Packet> pkt)
{
    const Time dataTxTime = GetTxTime(pkt);
    const Time ackTxTime = GetTxTime(getHeaderSize());
    return dataTxTime + ackTxTime + Seconds(2 * m_maxPropDelay) + GUARD;
}

Time
AquaSimPAloha::GetPassiveRetryDelay() const
{
    if (GUARD.IsStrictlyPositive())
    {
        return GUARD;
    }

    return MilliSeconds(1);
}

uint32_t
AquaSimPAloha::getHeaderSize()
{
    PAlohaHeader alohaHeader;
    return alohaHeader.GetSerializedSize();
}

void
AquaSimPAloha::DoDispose()
{
    NS_LOG_FUNCTION(this);

    m_ackTimeoutEvent.Cancel();
    m_backoffEvent.Cancel();
    m_passiveRetryEvent.Cancel();

    while (!m_pktQue.empty())
    {
        m_pktQue.front() = 0;
        m_pktQue.pop();
    }

    m_nextPktSeq.clear();
    m_recentRxSeqs.clear();
    m_rand = 0;

    AquaSimMac::DoDispose();
}

} // namespace ns3
