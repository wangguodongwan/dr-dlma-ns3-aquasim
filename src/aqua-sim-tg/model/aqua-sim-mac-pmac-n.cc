/*
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation;
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 *
 * Date:2022.3.31
 * Author: haungfubingwen <hfbw9918@mails.jlu.edu.cn>
 */

#include "aqua-sim-mac-pmac-n.h"

#include "aqua-sim-pt-tag.h"
#include "aqua-sim-trailer.h"

#include "ns3/double.h"
#include "ns3/integer.h"
#include "ns3/log.h"
#include "ns3/packet.h"
#include "ns3/random-variable-stream.h"
#include "ns3/simulator.h"
#include "ns3/timer.h"

#include <algorithm>
#include <iostream>

namespace ns3
{

PmacnHeader::PmacnHeader()
{
}

PmacnHeader::~PmacnHeader()
{
}

TypeId
PmacnHeader::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::PmacnHeader").SetParent<MacHeader>().AddConstructor<PmacnHeader>();

    return tid;
}

void
PmacnHeader::SetPktType(uint8_t pktType)
{
    m_PktType = pktType;
}

void
PmacnHeader::SetPktId(uint8_t pktId)
{
    this->pktId = pktId;
}

void
PmacnHeader::Setackpo(uint8_t ackpo)
{
    this->ackpo = ackpo;
}

void
PmacnHeader::Setfirstbackflag(uint16_t firstbackflag)
{
    this->firstbackflag = firstbackflag;
}

int
PmacnHeader::GetPktType()
{
    return m_PktType;
}

uint8_t
PmacnHeader::GetPktId()
{
    return pktId;
}

uint8_t
PmacnHeader::Getackpo()
{
    return ackpo;
}

uint16_t
PmacnHeader::Getfirstbackflag()
{
    return firstbackflag;
}

uint32_t
PmacnHeader::GetSerializedSize() const
{
    return 1 + 1 + 1 + 2 + MacHeader::GetSerializedSize();
}

void
PmacnHeader::Serialize(Buffer::Iterator start) const
{
    MacHeader::Serialize(start);

    start.Next(MacHeader::GetSerializedSize());

    start.WriteU8(m_PktType);
    start.WriteU8(pktId);
    start.WriteU8(ackpo);
    start.WriteU16(firstbackflag);
}

uint32_t
PmacnHeader::Deserialize(Buffer::Iterator start)
{
    MacHeader::Deserialize(start);

    start.Next(MacHeader::GetSerializedSize());

    Buffer::Iterator i = start;

    m_PktType = i.ReadU8();
    pktId = i.ReadU8();
    ackpo = i.ReadU8();
    firstbackflag = i.ReadU16();

    return GetSerializedSize();
}

void
PmacnHeader::Print(std::ostream& os) const
{
    switch (m_PktType)
    {
    case DATA:
        os << "DATA";
        break;
    case ACK:
        os << "ACK";
        break;
    }
    os << "\n";
}

TypeId
PmacnHeader::GetInstanceTypeId() const
{
    return GetTypeId();
}

PmacnInitHeader::PmacnInitHeader()
{
}

PmacnInitHeader::~PmacnInitHeader()
{
}

TypeId
PmacnInitHeader::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::PmacnInitHeader").SetParent<Header>().AddConstructor<PmacnInitHeader>();
    return tid;
}

uint32_t
PmacnInitHeader::GetSerializedSize() const
{
    return 7 * 8;
}

void
PmacnInitHeader::Serialize(Buffer::Iterator start) const
{
    start.WriteU64(sendProbe);
    start.WriteU64(recvProbe);
    start.WriteU64(sendAckProbe);
    start.WriteU64(recvAckProbe);
    start.WriteU64(maxSlot);
    start.WriteU64(sendTimeAlignToStartTime);
    start.WriteU64(token);
}

uint32_t
PmacnInitHeader::Deserialize(Buffer::Iterator start)
{
    Buffer::Iterator i = start;
    sendProbe = i.ReadU64();
    recvProbe = i.ReadU64();
    sendAckProbe = i.ReadU64();
    recvAckProbe = i.ReadU64();
    maxSlot = i.ReadU64();
    sendTimeAlignToStartTime = i.ReadU64();
    token = i.ReadU64();

    return GetSerializedSize();
}

void
PmacnInitHeader::Print(std::ostream& os) const
{
    os << "\n";
}

TypeId
PmacnInitHeader::GetInstanceTypeId() const
{
    return GetTypeId();
}

NS_LOG_COMPONENT_DEFINE("AquaSimPmacn");
NS_OBJECT_ENSURE_REGISTERED(AquaSimPmacn);

AquaSimPmacn::AquaSimPmacn()
    : AquaSimMac(),
      PMACN_Status(WAIT_PROBE),
      m_AckOn(1),
      m_ack(0),
      m_maxDataPktSize(500),
      timeSlot(0),
      nextHopSlot(0),
      chainnums(1),
      chainlength(10),
      nextSendPktId(0),
      nextRecvPktId(0),
      nextSendupId(0),
      nextRecvupId(0),
      nextSenddownId(0),
      nextRecvdownId(0),
      nextSendleftId(0),
      nextRecvleftId(0),
      nextSendrightId(0),
      nextRecvrightId(0),
      begNode(1),
      endNode(10),
      sink(21),
      note(10)
{
    Time _delay = Seconds(100.0) - Simulator::Now();
    // Simulator::Schedule(_delay, &AquaSimPmacn::init, this);
    Simulator::Schedule(Seconds(1), &AquaSimPmacn::init, this);
    m_rand = CreateObject<UniformRandomVariable>(); // unuse
}

int
AquaSimPmacn::whichchain(Ptr<ns3::AquaSimNetDevice> m_device)
{
    return (int(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt()) - 1) / chainlength +
           1;
}

int
AquaSimPmacn::whichchainint(int m_device)
{
    return (m_device - 1) / chainlength + 1;
}

void
AquaSimPmacn::init()
{
    startTime = Simulator::Now();
    for (int i = 1; i <= chainnums; i++)
    {
        if (AquaSimPmacn::whichchain(m_device) == i)
        {
            if (i % 2 == 1)
            {
                token = (AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() -
                         (i - 1) * chainlength) %
                        4;
            }
            else
            {
                token = (AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() -
                         (i - 1) * chainlength + 2) %
                        4;
            }
        }
    }

    NS_LOG_DEBUG(AquaSimAddress::ConvertFrom(m_device->GetAddress()) << " mytoken:" << token);
    if (true)
    {
        PMACN_Status = PASSIVE;
        timeSlot = Seconds(5);
    }
    else
    {
        for (int i = 1; i < chainlength * chainnums; i = i + chainlength)
        {
            if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) == AquaSimAddress(i))
            {
                PMACN_Status = WAIT_ACK_PROBE;
                sendInitPacket(makeProbe());
            }
        }
        if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) == sink)
        {
            PMACN_Status = WAIT_MC_TIME_ALIGN;
        }
    }
}

void
AquaSimPmacn::retryInitPacket(Ptr<Packet> pkt)
{
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    // NS_LOG_DEBUG("start removeheader");
    pkt->RemoveHeader(pmacnHeader);
    // NS_LOG_DEBUG("end removeheader");
    pkt->RemoveHeader(pmacnInitHeader);

    switch (pmacnHeader.GetPktType())
    {
    case PmacnHeader::PROBE:
        pmacnInitHeader.sendProbe = Simulator::Now().GetInteger();
        break;
    case PmacnHeader::TIME_ALIGN:
        pmacnInitHeader.sendTimeAlignToStartTime =
            Simulator::Now().GetInteger() - startTime.GetInteger();
        break;
    case PmacnHeader::MC_PROBE:
        pmacnInitHeader.sendProbe = Simulator::Now().GetInteger();
        break;
    case PmacnHeader::MC_TIME_ALIGN:
        pmacnInitHeader.sendTimeAlignToStartTime =
            Simulator::Now().GetInteger() - startTime.GetInteger();
        break;
    default:
        break;
    }
    // std::cout<<Simulator::Now()<<std::endl;

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);

    sendInitPacket(pkt);
}

void
AquaSimPmacn::sendInitPacket(Ptr<Packet> pkt)
{
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;

    pkt->RemoveHeader(pmacnHeader);
    pkt->RemoveHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);

    NS_LOG_DEBUG("send init pkt  node:" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                                        << " pkttype:" << pmacnHeader.GetPktType());

    Ptr<Packet> pktCopy = pkt->Copy();
    // std::cout<<pktCopy<<"   "<<pkt<<std::endl;

    switch (m_device->GetTransmissionStatus())
    {
    case SLEEP:
        PowerOn();
        [[fallthrough]];
    case NIDLE:
        SendDown(pkt);
        break;
    default:
        break;
    }
    retryId = Simulator::Schedule(Seconds(20), &AquaSimPmacn::retryInitPacket, this, pktCopy);
    // retryId = Simulator::Schedule(Seconds(20), &AquaSimPmacn::retryInitPacket, this,
    // makeProbe());
}

void
AquaSimPmacn::sendInitAckPacket(Ptr<Packet> pkt)
{
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;

    pkt->RemoveHeader(pmacnHeader);
    pkt->RemoveHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);

    NS_LOG_DEBUG("send init ack pkt  node: " << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                                             << " pkttype:" << pmacnHeader.GetPktType());

    switch (m_device->GetTransmissionStatus())
    {
    case SLEEP:
        PowerOn();
        [[fallthrough]];
    case NIDLE:
        SendDown(pkt);
        break;
    default:
        break;
    }
}

bool
AquaSimPmacn::recvInitPacket(Ptr<Packet> pkt)
{
    PmacnHeader pmacnHeader;
    pkt->PeekHeader(pmacnHeader);

    NS_LOG_DEBUG("recv init pkt " << AquaSimAddress::ConvertFrom(m_device->GetAddress()) << " "
                                  << pmacnHeader.GetPktType());

    switch (pmacnHeader.GetPktType())
    {
    case PmacnHeader::PROBE:
        processProbe(pkt);
        break;
    case PmacnHeader::ACK_PROBE:
        processAckProbe(pkt);
        break;
    case PmacnHeader::TRIGGER:
        processTrigger(pkt);
        break;
    case PmacnHeader::ACK_TRIGGER:
        processAckTrigger(pkt);
        break;
    case PmacnHeader::TIME_ALIGN:
        processTimeAlign(pkt);
        break;
    case PmacnHeader::ACK_TIME_ALIGN:
        processAckTimeAlign(pkt);
        break;
    case PmacnHeader::MC_PROBE:
        processMcProbe(pkt);
        break;
    case PmacnHeader::ACK_MC_PROBE:
        processAckMcProbe(pkt);
        break;
    case PmacnHeader::MC_TRIGGER:
        processMcTrigger(pkt);
        break;
    case PmacnHeader::ACK_MC_TRIGGER:
        processAckMcTrigger(pkt);
        break;
    case PmacnHeader::MC_TIME_ALIGN:
        processMcTimeAlign(pkt);
        break;
    case PmacnHeader::ACK_MC_TIME_ALIGN:
        processAckMcTimeAlign(pkt);
        break;
    default:
        NS_LOG_WARN("MAC-PMAC-unknown init packet type");
    }

    return true;
}

void
AquaSimPmacn::processProbe(Ptr<Packet> pkt)
{
    PMACN_Status = WAIT_TRIGGER;

    sendInitAckPacket(makeAckProbe(pkt));
}

void
AquaSimPmacn::processMcProbe(Ptr<Packet> pkt)
{
    PMACN_Status = WAIT_MC_TRIGGER;
    sendInitAckPacket(makeAckMcProbe(pkt));
}

void
AquaSimPmacn::processAckProbe(Ptr<Packet> pkt)
{
    if (PMACN_Status != AquaSimPmacn::WAIT_ACK_PROBE)
    {
        return;
    }

    retryId.Cancel();
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    pkt->RemoveHeader(pmacnHeader);
    pkt->RemoveHeader(pmacnInitHeader);
    pmacnInitHeader.recvAckProbe = Simulator::Now().GetInteger();

    nextHopSlot = Time(((pmacnInitHeader.recvAckProbe - pmacnInitHeader.sendProbe) -
                        (pmacnInitHeader.sendAckProbe - pmacnInitHeader.recvProbe)) /
                       2);

    timeSlot = Time(std::max(timeSlot.GetInteger(), nextHopSlot.GetInteger()));

    NS_LOG_DEBUG("MAC-PMACN-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                              << " nextHopSlot " << nextHopSlot << " timeSlot " << timeSlot);

    pkt = 0;

    PMACN_Status = AquaSimPmacn::WAIT_ACK_TRIGGER;
    sendInitPacket(makeTrigger());
}

void
AquaSimPmacn::processAckMcProbe(Ptr<Packet> pkt)
{
    if (PMACN_Status != AquaSimPmacn::WAIT_ACK_MC_PROBE)
    {
        return;
    }

    retryId.Cancel();
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    pkt->RemoveHeader(pmacnHeader);
    pkt->RemoveHeader(pmacnInitHeader);
    pmacnInitHeader.recvAckProbe = Simulator::Now().GetInteger();

    nextHopSlot = Time(((pmacnInitHeader.recvAckProbe - pmacnInitHeader.sendProbe) -
                        (pmacnInitHeader.sendAckProbe - pmacnInitHeader.recvProbe)) /
                       2);

    timeSlot = Time(std::max(timeSlot.GetInteger(), nextHopSlot.GetInteger()));

    NS_LOG_DEBUG("MAC-PMACN-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                              << " nextHopSlot " << nextHopSlot << " timeSlot " << timeSlot);

    pkt = 0;

    PMACN_Status = AquaSimPmacn::WAIT_ACK_MC_TRIGGER;
    sendInitPacket(makeMcTrigger());
}

void
AquaSimPmacn::processTrigger(Ptr<Packet> pkt)
{
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    pkt->RemoveHeader(pmacnHeader);
    pkt->RemoveHeader(pmacnInitHeader);
    pkt = 0;
    timeSlot = Time(pmacnInitHeader.maxSlot) + Seconds(0.01);

    Ptr<Packet> ack = makeAckTrigger();
    Ptr<Packet> ackCopy = ack->Copy();
    sendInitAckPacket(ack);

    if (PMACN_Status == AquaSimPmacn::WAIT_TRIGGER)
    {
        if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) ==
            AquaSimAddress(AquaSimPmacn::whichchain(m_device) * chainlength))
        {
            if (AquaSimPmacn::whichchain(m_device) == 1)
            {
                PMACN_Status = AquaSimPmacn::WAIT_ACK_MC_PROBE;
                Simulator::Schedule(GetTxTime(ackCopy) + Seconds(0.5),
                                    &AquaSimPmacn::retryInitPacket,
                                    this,
                                    makeMcProbe());
            }
            else
            {
                PMACN_Status = AquaSimPmacn::WAIT_MC_PROBE;
            }
        }
        else
        {
            PMACN_Status = AquaSimPmacn::WAIT_ACK_PROBE;
            Simulator::Schedule(GetTxTime(ackCopy) + Seconds(0.5),
                                &AquaSimPmacn::retryInitPacket,
                                this,
                                makeProbe());
        }
    }
    ackCopy = 0;
}

void
AquaSimPmacn::processMcTrigger(Ptr<Packet> pkt)
{
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    pkt->RemoveHeader(pmacnHeader);
    pkt->RemoveHeader(pmacnInitHeader);
    pkt = 0;

    timeSlot = Time(pmacnInitHeader.maxSlot) + Seconds(0.01);
    Ptr<Packet> ack = makeAckMcTrigger();
    Ptr<Packet> ackCopy = ack->Copy();
    sendInitAckPacket(ack);

    if (PMACN_Status == AquaSimPmacn::WAIT_MC_TRIGGER)
    {
        if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) == endNode)
        {
            PMACN_Status = AquaSimPmacn::WAIT_ACK_MC_TIME_ALIGN;
            Simulator::Schedule(GetTxTime(ackCopy) + Seconds(0.5),
                                &AquaSimPmacn::retryInitPacket,
                                this,
                                makeMcTimeAlign());
        }
        else
        {
            PMACN_Status = AquaSimPmacn::WAIT_ACK_MC_PROBE;
            Simulator::Schedule(GetTxTime(ackCopy) + Seconds(0.5),
                                &AquaSimPmacn::retryInitPacket,
                                this,
                                makeMcProbe());
        }
    }
    ackCopy = 0;
}

void
AquaSimPmacn::processAckTrigger(Ptr<Packet> pkt)
{
    if (PMACN_Status != AquaSimPmacn::WAIT_ACK_TRIGGER)
    {
        return;
    }

    retryId.Cancel();
    PMACN_Status = WAIT_TIME_ALIGN;
    pkt = 0;
}

void
AquaSimPmacn::processAckMcTrigger(Ptr<Packet> pkt)
{
    if (PMACN_Status != AquaSimPmacn::WAIT_ACK_MC_TRIGGER)
    {
        return;
    }

    retryId.Cancel();
    PMACN_Status = WAIT_MC_TIME_ALIGN;
    pkt = 0;
}

void
AquaSimPmacn::processTimeAlign(Ptr<Packet> pkt)
{
    if (PMACN_Status == WAIT_PROBE)
    {
        return;
    }

    if (PMACN_Status == WAIT_ACK_TRIGGER)
    {
        retryId.Cancel();
    }

    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    pkt->RemoveHeader(pmacnHeader);
    pkt->RemoveHeader(pmacnInitHeader);

    if (PMACN_Status == AquaSimPmacn::WAIT_TIME_ALIGN)
    {
        timeSlot = Time(pmacnInitHeader.maxSlot);
        startTime = Simulator::Now() - nextHopSlot - Time(pmacnInitHeader.sendTimeAlignToStartTime);
        // std::cout<<"processTimeAlign"<<std::endl<<Simulator::Now() << " "<<nextHopSlot <<" "<<
        // pmacnInitHeader.sendTimeAlignToStartTime<<std::endl;

        NS_LOG_DEBUG("MAC-PMAC-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                                 << " timeSlot " << timeSlot << " startTime " << startTime);
        NS_LOG_DEBUG("End Time " << Simulator::Now().GetSeconds());
    }

    Ptr<Packet> ack = makeAckTimeAlign();
    Ptr<Packet> ackCopy = ack->Copy();
    sendInitAckPacket(ack);

    if (PMACN_Status != AquaSimPmacn::WAIT_TIME_ALIGN)
    {
        return;
    }
    for (int i = 1; i <= chainnums; i++)
    {
        if (AquaSimPmacn::whichchain(m_device) == i)
        {
            if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) ==
                AquaSimAddress(1 + (i - 1) * chainlength))
            {
                PMACN_Status = AquaSimPmacn::PASSIVE;
                SendDataPkt();
            }
            else
            {
                PMACN_Status = AquaSimPmacn::WAIT_ACK_TIME_ALIGN;
                Simulator::Schedule(GetTxTime(ackCopy) + Seconds(0.5),
                                    &AquaSimPmacn::retryInitPacket,
                                    this,
                                    makeTimeAlign());
            }
        }
    }
    ackCopy = 0;
}

void
AquaSimPmacn::processMcTimeAlign(Ptr<Packet> pkt)
{
    if (PMACN_Status == WAIT_MC_PROBE)
    {
        return;
    }

    if (PMACN_Status == WAIT_ACK_MC_TRIGGER)
    {
        retryId.Cancel();
    }

    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    pkt->RemoveHeader(pmacnHeader);
    pkt->RemoveHeader(pmacnInitHeader);

    if (PMACN_Status == AquaSimPmacn::WAIT_MC_TIME_ALIGN)
    {
        // std::cout<<"processMcTimeAlign"<<std::endl<<Simulator::Now() << " "<<nextHopSlot <<" "<<
        // pmacnInitHeader.sendTimeAlignToStartTime<<std::endl;

        timeSlot = Time(pmacnInitHeader.maxSlot);
        startTime = Simulator::Now() - nextHopSlot - Time(pmacnInitHeader.sendTimeAlignToStartTime);

        NS_LOG_DEBUG("MAC-PMAC-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                                 << " timeSlot " << timeSlot << " startTime " << startTime);
    }

    Ptr<Packet> ack = makeAckMcTimeAlign();
    Ptr<Packet> ackCopy = ack->Copy();
    sendInitAckPacket(ack);

    if (PMACN_Status != AquaSimPmacn::WAIT_MC_TIME_ALIGN)
    {
        return;
    }
    // 尾部节点时间同步之后进行单链的时间同步
    if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) == AquaSimAddress(chainlength))
    {
        PMACN_Status = AquaSimPmacn::WAIT_ACK_TIME_ALIGN;
        Simulator::Schedule(GetTxTime(ackCopy) + Seconds(0.5),
                            &AquaSimPmacn::retryInitPacket,
                            this,
                            makeTimeAlign());
    }
    else
    {
        PMACN_Status = AquaSimPmacn::WAIT_ACK_MC_TIME_ALIGN;
        Simulator::Schedule(GetTxTime(ackCopy) + Seconds(0.5),
                            &AquaSimPmacn::retryInitPacket,
                            this,
                            makeMcTimeAlign());
    }

    ackCopy = 0;
}

void
AquaSimPmacn::processAckTimeAlign(Ptr<Packet> pkt)
{
    if (PMACN_Status != WAIT_ACK_TIME_ALIGN)
    {
        return;
    }

    retryId.Cancel();
    pkt = 0;
    PMACN_Status = PASSIVE;
    SendDataPkt();
}

void
AquaSimPmacn::processAckMcTimeAlign(Ptr<Packet> pkt)
{
    if (PMACN_Status != WAIT_ACK_MC_TIME_ALIGN)
    {
        return;
    }
    // std::cout<<"node"<<AquaSimAddress::ConvertFrom(m_device->GetAddress())<<std::endl;
    retryId.Cancel();
    pkt = 0;
    if (AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() == sink)
    {
        PMACN_Status = AquaSimPmacn::PASSIVE;
        SendDataPkt();
    }
    else
    {
        PMACN_Status = AquaSimPmacn::WAIT_ACK_TIME_ALIGN;
        Simulator::Schedule(Seconds(20), &AquaSimPmacn::retryInitPacket, this, makeTimeAlign());
    }
}

Ptr<Packet>
AquaSimPmacn::makeProbe()
{
    Ptr<Packet> pkt = Create<Packet>(m_maxDataPktSize);
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;
    ast.SetBandId((AquaSimPmacn::whichchain(m_device) + 1) % 2);
    //  switch (AquaSimPmacn::whichchain(m_device))
    // {
    // case 1:
    //     ast.SetBandId(0);
    //     break;
    // case 2:
    //     ast.SetBandId(1);
    //     break;
    // default:
    //     ast.SetBandId(0);
    //     break;
    // }
    // ast.SetBandId(255);

    pmacnHeader.SetDA(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() + 1);
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetPktType(PmacnHeader::PROBE);
    ast.SetModeId(1);
    pmacnInitHeader.sendProbe = Simulator::Now().GetInteger();
    // std::cout<<int(pmacnHeader.GetDemuxPType())<<std::endl;

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);
    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeMcProbe()
{
    Ptr<Packet> pkt = Create<Packet>(m_maxDataPktSize);
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;
    // ast.SetBandId((AquaSimPmacn::w hichchain(m_device) + 1) % 2);

    pmacnHeader.SetDA(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() + chainlength);
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetPktType(PmacnHeader::MC_PROBE);
    ast.SetModeId(1);
    pmacnInitHeader.sendProbe = Simulator::Now().GetInteger();

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);
    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeAckProbe(Ptr<Packet> pkt)
{
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;

    pkt->RemoveHeader(pmacnHeader);
    pkt->RemoveHeader(pmacnInitHeader);
    pkt->RemoveTrailer(ast);
    ast.SetBandId((AquaSimPmacn::whichchain(m_device) + 1) % 2);

    pmacnInitHeader.recvProbe = Simulator::Now().GetInteger();
    pmacnHeader.SetPktType(PmacnHeader::ACK_PROBE);
    pmacnHeader.SetDA(pmacnHeader.GetSA());
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnInitHeader.sendAckProbe = Simulator::Now().GetInteger();

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);
    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeAckMcProbe(Ptr<Packet> pkt)
{
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;

    pkt->RemoveHeader(pmacnHeader);
    pkt->RemoveHeader(pmacnInitHeader);
    pkt->RemoveTrailer(ast);
    pmacnInitHeader.recvProbe = Simulator::Now().GetInteger();
    pmacnHeader.SetPktType(PmacnHeader::ACK_MC_PROBE);
    pmacnHeader.SetDA(pmacnHeader.GetSA());
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnInitHeader.sendAckProbe = Simulator::Now().GetInteger();

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);
    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeTrigger()
{
    Ptr<Packet> pkt = Create<Packet>();
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;
    ast.SetBandId((AquaSimPmacn::whichchain(m_device) + 1) % 2);
    pmacnHeader.SetDA(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() + 1);
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetPktType(PmacnHeader::TRIGGER);
    ast.SetModeId(1);
    pmacnInitHeader.maxSlot = timeSlot.GetInteger();

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);

    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeMcTrigger()
{
    Ptr<Packet> pkt = Create<Packet>();
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;

    pmacnHeader.SetDA(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() + chainlength);

    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetPktType(PmacnHeader::MC_TRIGGER);
    ast.SetModeId(1);
    pmacnInitHeader.maxSlot = timeSlot.GetInteger();

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);

    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeAckTrigger()
{
    Ptr<Packet> pkt = Create<Packet>();
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;
    ast.SetBandId((AquaSimPmacn::whichchain(m_device) + 1) % 2);

    pmacnHeader.SetDA(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() - 1);
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetPktType(PmacnHeader::ACK_TRIGGER);
    ast.SetModeId(1);

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);

    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeAckMcTrigger()
{
    Ptr<Packet> pkt = Create<Packet>();
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;

    pmacnHeader.SetDA(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() - chainlength);

    // switch (AquaSimPmacn::whichchain(m_device))
    // {
    // case 1:
    //     ast.SetBandId(0);
    //     break;
    // case 2:
    //     ast.SetBandId(1);
    //     break;
    // default:
    //     ast.SetBandId(0);
    //     break;
    // }
    ast.SetBandId((AquaSimPmacn::whichchain(m_device) + 1) % 2);
    // ast.SetBandId(255);
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetPktType(PmacnHeader::ACK_MC_TRIGGER);
    ast.SetModeId(1);

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);

    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeTimeAlign()
{
    Ptr<Packet> pkt = Create<Packet>(m_maxDataPktSize);
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;

    pmacnHeader.SetDA(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() - 1);
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetPktType(PmacnHeader::TIME_ALIGN);
    ast.SetModeId(1);
    ast.SetBandId((AquaSimPmacn::whichchain(m_device) + 1) % 2);

    pmacnInitHeader.maxSlot = timeSlot.GetInteger();
    pmacnInitHeader.sendTimeAlignToStartTime =
        Simulator::Now().GetInteger() - startTime.GetInteger();

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);
    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeMcTimeAlign()
{
    Ptr<Packet> pkt = Create<Packet>(m_maxDataPktSize);
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;
    ast.SetBandId((AquaSimPmacn::whichchain(m_device) + 1) % 2);
    if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) == note)
    {
        pmacnHeader.SetDA(sink);
    }
    else if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) == sink)
    {
        pmacnHeader.SetDA(note.GetAsInt() - chainlength);
    }
    else
    {
        pmacnHeader.SetDA(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() -
                          chainlength);
    }
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetPktType(PmacnHeader::MC_TIME_ALIGN);
    ast.SetModeId(1);

    if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) == endNode)
    {
        startTime = Simulator::Now();
        NS_LOG_DEBUG("MAC-PMAC-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                                 << " timeSlot " << timeSlot << " startTime " << startTime);
    }
    pmacnInitHeader.maxSlot = timeSlot.GetInteger();
    pmacnInitHeader.sendTimeAlignToStartTime =
        Simulator::Now().GetInteger() - startTime.GetInteger();

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);
    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeAckTimeAlign()
{
    Ptr<Packet> pkt = Create<Packet>();
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;
    ast.SetBandId((AquaSimPmacn::whichchain(m_device) + 1) % 2);

    pmacnHeader.SetDA(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() + 1);
    // std::cout<<pmacnHeader.GetDA()<<std::endl;
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetPktType(PmacnHeader::ACK_TIME_ALIGN);
    ast.SetModeId(1);

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);
    return pkt;
}

Ptr<Packet>
AquaSimPmacn::makeAckMcTimeAlign()
{
    Ptr<Packet> pkt = Create<Packet>();
    PmacnHeader pmacnHeader;
    PmacnInitHeader pmacnInitHeader;
    AquaSimTrailer ast;
    ast.SetBandId((AquaSimPmacn::whichchain(m_device) + 1) % 2);
    if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) == note.GetAsInt() - chainlength)
    {
        pmacnHeader.SetDA(sink);
    }
    else if (AquaSimAddress::ConvertFrom(m_device->GetAddress()) == sink)
    {
        pmacnHeader.SetDA(note);
    }
    else
    {
        pmacnHeader.SetDA(AquaSimAddress::ConvertFrom(m_device->GetAddress()).GetAsInt() +
                          chainlength);
    }

    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetPktType(PmacnHeader::ACK_MC_TIME_ALIGN);
    ast.SetModeId(1);

    pkt->AddHeader(pmacnInitHeader);
    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);
    return pkt;
}

AquaSimPmacn::~AquaSimPmacn()
{
}

TypeId
AquaSimPmacn::GetTypeId()
{
    static TypeId tid = TypeId("ns3::AquaSimPmacn")
                            .SetParent<AquaSimMac>()
                            .AddConstructor<AquaSimPmacn>()
                            .AddAttribute("AckOn",
                                          "If acknowledgement is on",
                                          IntegerValue(1),
                                          MakeIntegerAccessor(&AquaSimPmacn::m_AckOn),
                                          MakeIntegerChecker<int>());
    return tid;
}

int64_t
AquaSimPmacn::AssignStreams(int64_t stream)
{
    NS_LOG_FUNCTION(this << stream);
    m_rand->SetStream(stream);
    return 1;
}

/*===========================Send and Receive===========================*/

bool
AquaSimPmacn::TxProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(m_device->GetAddress() << pkt << Simulator::Now().GetSeconds());
    AquaSimTrailer ast;
    PmacnHeader pmacnHeader;
    pkt->PeekTrailer(ast);
    std::cout << ast.GetNextHop() << std::endl;

    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pmacnHeader.SetDA(ast.GetNextHop());
    pmacnHeader.Setfirstbackflag(0);

    AquaSimAddress recver = pmacnHeader.GetDA();
    AquaSimAddress sender = pmacnHeader.GetSA();
    // 记录发包方向
    if (whichchainint(int(recver.GetAsInt())) < whichchainint(int(sender.GetAsInt())))
    {
        sendp = 0; // up
    }
    else if (whichchainint(int(recver.GetAsInt())) > whichchainint(int(sender.GetAsInt())))
    {
        sendp = 1; // down
    }
    else if (int(recver.GetAsInt()) < int(sender.GetAsInt()))
    {
        sendp = 2; // left
    }
    else if (int(recver.GetAsInt()) > int(sender.GetAsInt()))
    {
        sendp = 3; // right
    }

    switch (sendp)
    {
    case 0:
        pmacnHeader.SetPktId(nextSendupId);
        nextSendupId = 1 - nextSendupId;
        break;
    case 1:
        pmacnHeader.SetPktId(nextSenddownId);
        nextSenddownId = 1 - nextSenddownId;
        break;
    case 2:
        pmacnHeader.SetPktId(nextSendleftId);
        nextSendleftId = 1 - nextSendleftId;
        break;
    case 3:
        pmacnHeader.SetPktId(nextSendrightId);
        nextSendrightId = 1 - nextSendrightId;
        break;
    default:
        break;
    }
    pmacnHeader.SetPktType((PmacnHeader::DATA));
    pmacnHeader.Setackpo(ackp);
    pkt->AddHeader(pmacnHeader);
    ackp = 0;
    PktQ_.push(pkt);
    std::cout << PMACN_Status << std::endl;
    if (PMACN_Status == PASSIVE)
    {
        SendDataPkt();
    }
    return true;
}

Time
AquaSimPmacn::makeTime()
{ // calculate next send time
    int num = (int)((Simulator::Now() - startTime).GetSeconds() / timeSlot.GetSeconds());
    int nowT = num % 4;
    int interval = (token - nowT + 4) % 4;
    if (interval == 0)
    {
        interval = 4;
    }
    Time t = interval * timeSlot + num * timeSlot + startTime - Simulator::Now();
    return t;
}

void
AquaSimPmacn::SendDataPkt()
{
    NS_LOG_FUNCTION(this);
    if (PMACN_Status == PASSIVE)
    {
        Ptr<Packet> pkt = 0;
        if (!PktQ_.empty())
        { // send data
            PMACN_Status = SEND_DATA;
            pkt = PktQ_.front()->Copy();
            Time t = makeTime();
            Simulator::Schedule(t, &AquaSimPmacn::SendPkt, this, pkt);
        }
        else if (m_ack == 1)
        { // explicit ack
            PMACN_Status = SEND_DATA;
            pkt = MakeACK();
            m_ack = 0;
            Time t = makeTime();
            Simulator::Schedule(Seconds(0), &AquaSimPmacn::SendPkt, this, pkt);
        }
    }
}

void
AquaSimPmacn::waitToPassive()
{
    PMACN_Status = PASSIVE;
    SendDataPkt();
}

void
AquaSimPmacn::SendPkt(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this);
    PmacnHeader pmacnHeader;
    pkt->RemoveHeader(pmacnHeader);
    pkt->AddHeader(pmacnHeader);
    std::cout << Simulator::Now().GetSeconds() << "s ";
    if (pmacnHeader.GetPktType() == PmacnHeader::ACK)
    {
        std::cout << "ACK";
    }
    std::cout << m_device->GetAddress();
    std::cout << "SendPkt to";
    std::cout << pmacnHeader.GetDA();
    std::cout << "in";
    std::cout << (int)((Simulator::Now() - startTime).GetSeconds() / timeSlot.GetSeconds());
    std::cout << std::endl;
    switch (m_device->GetTransmissionStatus())
    {
    case SLEEP:
        PowerOn();
        [[fallthrough]];
    case NIDLE: {
        if (pmacnHeader.GetPktType() <= PmacnHeader::DATA_ACK)
        { // data
            pkt->RemoveHeader(pmacnHeader);
            if (m_ack)
            { // judge implicit ack
                pmacnHeader.SetPktType(PmacnHeader::DATA_ACK);
                m_ack = 0;
            }
            pkt->AddHeader(pmacnHeader);
            if (m_AckOn)
            { /// m_AckOn标识是否需要ack, always is true
                PMACN_Status = WAIT_ACK;
            }
            else
            {
                if (!PktQ_.empty())
                {
                    PktQ_.front() = 0;
                    PktQ_.pop();
                }
                PMACN_Status = PASSIVE;
            }
        }
        if (pmacnHeader.GetPktType() >= PmacnHeader::DATA_ACK) // ack
        {
            m_ack = 0;
            if (PMACN_Status == SEND_DATA)
            {
                PMACN_Status = PASSIVE;
            }
        }
        AquaSimTrailer tri;
        pkt->RemoveTrailer(tri);
        tri.SetModeId(3);
        // tri.SetBandId(99);
        tri.SetBandId((AquaSimPmacn::whichchain(m_device) + 1) % 2);
        pkt->AddTrailer(tri);
        SendDown(pkt);
        Simulator::Schedule(3 * timeSlot, &AquaSimPmacn::waitToPassive, this);
        break;
    }
    default:
        break;
    }
}

bool
AquaSimPmacn::RecvProcess(Ptr<Packet> pkt)
{
    // NS_LOG_FUNCTION(m_device->GetAddress());
    PmacnHeader pmacnHeader;
    pkt->RemoveHeader(pmacnHeader);

    if (pmacnHeader.GetPktType() >= PmacnHeader::PROBE)
    {
        if (pmacnHeader.GetDA() == AquaSimAddress::ConvertFrom(m_device->GetAddress()))
        {
            pkt->AddHeader(pmacnHeader);
            recvInitPacket(pkt);
        }
        return true;
    }
    AquaSimAddress recver = pmacnHeader.GetDA();
    AquaSimAddress sender = pmacnHeader.GetSA();

    // 判断收到的包来自哪个方向
    if (whichchainint(int(recver.GetAsInt())) > whichchainint(int(sender.GetAsInt())))
    {
        recvp = 0; // up
    }
    else if (whichchainint(int(recver.GetAsInt())) < whichchainint(int(sender.GetAsInt())))
    {
        recvp = 1; // down
    }
    else if (int(recver.GetAsInt()) > int(sender.GetAsInt()))
    {
        recvp = 2; // left
    }
    else if (int(recver.GetAsInt()) < int(sender.GetAsInt()))
    {
        recvp = 3; // right
    }

    AquaSimAddress myAddr = AquaSimAddress::ConvertFrom(m_device->GetAddress());
    std::cout << Simulator::Now().GetSeconds() << "s ,me:" << myAddr.GetAsInt()
              << ",send:" << sender.GetAsInt() << ",recv:" << recver.GetAsInt() << " recv pkt type"
              << pmacnHeader.GetPktType() << "\n";
    std::cout << int(nextRecvPktId) << "    " << int(pmacnHeader.GetPktId()) << std::endl;

    if (pmacnHeader.GetPktType() >= PmacnHeader::DATA_ACK && PMACN_Status == WAIT_ACK)
    { /// 有ack
        std::cout << "ack:   " << int(pmacnHeader.Getackpo()) << std::endl;
        if ((pmacnHeader.GetPktType() == PmacnHeader::DATA_ACK && recver != myAddr) ||
            (pmacnHeader.GetPktType() == PmacnHeader::DATA_ACK && recver == myAddr &&
             pmacnHeader.Getfirstbackflag() == 1))
        {
            std::cout << "sendp" << int(sendp) << std::endl;
            // 对ack进行解析，根据之前发包的方向来判断是否是对自己数据包的确认
            switch (int(sendp))
            {
            case 0:
                if (int(int(pmacnHeader.Getackpo()) / 10) % 10 == 1)
                {
                    std::cout << "ackup" << std::endl;
                    if (!PktQ_.empty())
                    {
                        PktQ_.front() = 0;
                        PktQ_.pop();
                    }
                }
                break;
            case 1:
                if (int(pmacnHeader.Getackpo()) % 10 == 1)
                {
                    std::cout << "ackdown" << std::endl;
                    if (!PktQ_.empty())
                    {
                        PktQ_.front() = 0;
                        PktQ_.pop();
                    }
                }
                break;
            case 2:
                if (int(int(pmacnHeader.Getackpo()) / 1000) % 10 == 1)
                {
                    std::cout << "ackleft" << std::endl;
                    if (!PktQ_.empty())
                    {
                        PktQ_.front() = 0;
                        PktQ_.pop();
                    }
                }
                break;
            case 3:
                if (int(int(pmacnHeader.Getackpo()) / 100) % 10 == 1)
                {
                    std::cout << "ackright" << std::endl;
                    if (!PktQ_.empty())
                    {
                        PktQ_.front() = 0;
                        PktQ_.pop();
                    }
                }
                break;

            default:
                break;
            }
        }
        if (pmacnHeader.GetPktType() == PmacnHeader::ACK && recver == myAddr)
        {
            std::cout << "  ack  " << std::endl;
            if (!PktQ_.empty())
            {
                PktQ_.front() = 0;
                PktQ_.pop();
            }
        }
    }
    if (pmacnHeader.GetPktType() <= PmacnHeader::DATA_ACK)
    { /// 有数据
        if (recver == myAddr)
        {
            std::cout << "  data  " << std::endl;
            std::cout << "  recvp:  " << int(recvp) << std::endl;
            m_ack = 1;

            // int *PktQ_size;
            // PktQ_size = new int(PktQ_.size());

            // for (int i = 0; i < *PktQ_size; i++)
            // {
            //     Ptr<Packet> pkt1 = 0;
            //     pkt1 = PktQ_.front()->Copy();
            //     PmacnHeader pmacnHeader1;
            //     pkt1->RemoveHeader(pmacnHeader1);
            //     AquaSimAddress dst1 = pmacnHeader1.GetDA();
            //     std::cout << "GOBACK11111111111111111111111111   " << dst1 << "          " <<
            //     sender << std::endl; if (dst1 == sender && pmacnHeader1.GetPktType() <=
            //     PmacnHeader::DATA_ACK)
            //     {
            //         PktQ_.front() = 0;
            //         PktQ_.pop();
            //     }
            //     else
            //     {
            //         PktQ_.push(PktQ_.front());
            //         PktQ_.front() = 0;
            //         PktQ_.pop();
            //     }
            //     delete PktQ_size;
            //     pkt1 = 0;
            // }

            preNode = pmacnHeader.GetSA();
            // 通过标记位来判断该包是否为之前收到的包
            switch (int(recvp))
            {
            case 0:
                if (nextRecvupId == pmacnHeader.GetPktId())
                {
                    std::cout << "  sendup  " << std::endl;
                    ackp = ackp + 1;
                    auto cpkt = pkt->Copy();
                    nextRecvupId = 1 - nextRecvupId;
                    SendUp(cpkt);
                }
                break;
            case 1:
                if (nextRecvdownId == pmacnHeader.GetPktId())
                {
                    std::cout << "  sendup  " << std::endl;
                    ackp = ackp + 10;
                    auto cpkt = pkt->Copy();
                    nextRecvdownId = 1 - nextRecvdownId;
                    SendUp(cpkt);
                }
                break;
            case 2:
                if (nextRecvleftId == pmacnHeader.GetPktId())
                {
                    std::cout << "  sendup  " << std::endl;
                    ackp = ackp + 100;
                    auto cpkt = pkt->Copy();
                    nextRecvleftId = 1 - nextRecvleftId;
                    SendUp(cpkt);
                }
                break;
            case 3:
                if (nextRecvrightId == pmacnHeader.GetPktId())
                {
                    std::cout << "  sendup  " << std::endl;
                    ackp = ackp + 1000;
                    auto cpkt = pkt->Copy();
                    nextRecvrightId = 1 - nextRecvrightId;
                    SendUp(cpkt);
                }
                break;

            default:
                break;
            }
            Simulator::Schedule(Seconds(0.5), &AquaSimPmacn::SendDataPkt, this);
        }
        pkt = 0;
        return true;
    }
    return false;
}

Ptr<Packet>
AquaSimPmacn::MakeACK()
{
    NS_LOG_FUNCTION(this);
    // wouldn't it make more sense to just include aloha header SA instead of pkt for parameters?
    PmacnHeader pmacnHeader;
    AquaSimTrailer ast;

    Ptr<Packet> pkt = Create<Packet>();
    pmacnHeader.SetDA(preNode);
    pmacnHeader.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    // std::cout << AquaSimAddress::ConvertFrom(m_device->GetAddress()) << " " << preNode <<
    // std::endl;
    pmacnHeader.SetPktType(PmacnHeader::ACK);

    ast.SetModeId(1);

    pkt->AddHeader(pmacnHeader);
    pkt->AddTrailer(ast);
    return pkt;
}

uint32_t
AquaSimPmacn::getHeaderSize()
{
    PmacnHeader pmacnHeader;
    return pmacnHeader.GetSerializedSize();
}

void
AquaSimPmacn::DoDispose()
{
    NS_LOG_FUNCTION(this);
    while (!PktQ_.empty())
    {
        PktQ_.front() = 0;
        PktQ_.pop();
    }
    m_rand = 0;
    AquaSimMac::DoDispose();
}

} // namespace ns3
