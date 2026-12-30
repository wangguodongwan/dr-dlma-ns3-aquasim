/*
 * aqua-sim-mac-sfama.cc
 *
 *  Created on: Sep 16, 2021
 *  Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 */

#include "aqua-sim-mac-sfama.h"

#include "aqua-sim-header-mac.h"
#include "aqua-sim-header.h"
#include "aqua-sim-pt-tag.h"
#include "aqua-sim-trailer.h"

#include "ns3/double.h"
#include "ns3/integer.h"
#include "ns3/log.h"
#include "ns3/simulator.h"

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("AquaSimSFama");
NS_OBJECT_ENSURE_REGISTERED(AquaSimSFama);

/*expire functions and handle functions*/
void
AquaSimSFama_Wait_Send_Timer::expire()
{
    m_mac->WaitSendTimerProcess(m_pkt);
    m_pkt = NULL;
}

void
AquaSimSFama_Wait_Reply_Timer::expire()
{
    m_mac->WaitReplyTimerProcess();
}

void
AquaSimSFama_Backoff_Timer::expire()
{
    m_mac->BackoffTimerProcess();
}

void
AquaSimSFama_DataSend_Timer::expire()
{
    m_mac->DataSendTimerProcess();
}

void
AquaSimSFama_Wait_Data_Timer::expire()
{
    m_mac->waitDataTimerProcess(backoffTime);
}

std::vector<std::string> AquaSimSFama::statusName = {"IDLE_WAIT",
                                                     "WAIT_SEND_RTS",
                                                     "WAIT_SEND_CTS",
                                                     "WAIT_RECV_CTS",
                                                     "WAIT_SEND_DATA",
                                                     "WAIT_RECV_DATA",
                                                     "WAIT_SEND_ACK",
                                                     "WAIT_RECV_ACK",
                                                     "BACKOFF"};

AquaSimSFama::AquaSimSFama()
    : m_status(IDLE_WAIT),
      guardTime(0.01),
      slotLen(0),
      m_maxBackoffSlots(4),
      maxBurst(2),
      waitSendTimer(this),
      waitReplyTimer(this),
      backoffTimer(this),
      dataSendTimer(this),
      waitDataTimer(this)
{
    NS_LOG_FUNCTION(this);
    m_rand = CreateObject<UniformRandomVariable>();
    rtsCtsDataWaitSlotNum = 1;

    initTimer();
    Simulator::Schedule(Seconds(0.05), &AquaSimSFama::initSlotLen, this);
}

void
AquaSimSFama::initTimer()
{
    waitSendTimer.SetFunction(&AquaSimSFama_Wait_Send_Timer::expire, &waitSendTimer);

    waitReplyTimer.SetFunction(&AquaSimSFama_Wait_Reply_Timer::expire, &waitReplyTimer);

    backoffTimer.SetFunction(&AquaSimSFama_Backoff_Timer::expire, &backoffTimer);

    dataSendTimer.SetFunction(&AquaSimSFama_DataSend_Timer::expire, &dataSendTimer);

    waitDataTimer.SetFunction(&AquaSimSFama_Wait_Data_Timer::expire, &waitDataTimer);
}

void
AquaSimSFama::initSlotLen()
{
    NS_LOG_FUNCTION(AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt());
    AssignStreams(AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt());
    m_maxPropDelay = Phy()->GetTransRange() / 1500.0;
    double txTime = GetTxTime(getHeaderSize(), 1).ToDouble(Time::S);
    slotLen = guardTime + m_maxPropDelay + txTime;

    NS_LOG_DEBUG("SFAMA-slot len is " << slotLen << " max propagation is " << m_maxPropDelay
                                      << " tx time is " << txTime);
}

AquaSimSFama::~AquaSimSFama()
{
}

TypeId
AquaSimSFama::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimSFama").SetParent<AquaSimMac>().AddConstructor<AquaSimSFama>();
    return tid;
}

int64_t
AquaSimSFama::AssignStreams(int64_t stream)
{
    NS_LOG_FUNCTION(this << stream);
    m_rand->SetStream(stream);
    return 1;
}

bool
AquaSimSFama::RecvProcess(Ptr<Packet> p)
{
    SFamaHeader SFamaH;
    p->PeekHeader(SFamaH);

    NS_LOG_DEBUG("SFAMA-" << AquaSimAddress::ConvertFrom(m_device->GetAddress()) << " recv "
                          << SFamaHeader::pktTypeName[SFamaH.getPktType()]
                          << " dest: " << SFamaH.GetDA() << " in " << statusName[GetStatus()]
                          << Simulator::Now().GetSeconds());

    switch (SFamaH.getPktType())
    {
    case SFamaHeader::RTS:
        ProcessRTS(p);
        break;
    case SFamaHeader::CTS:
        ProcessCTS(p);
        break;
    case SFamaHeader::DATA:
        ProcessDATA(p);
        break;
    case SFamaHeader::ACK:
        ProcessACK(p);
        break;
    default:
        NS_LOG_WARN("SFAMA-RecvProcess: unknown packet type.");
        break;
    }
    p = 0;
    return true;
}

bool
AquaSimSFama::TxProcess(Ptr<Packet> pkt)
{
    FillDATA(pkt);
    cachedPktQ.push(pkt);
    PrepareSendingDATA();
    return true;
}

void
AquaSimSFama::FillDATA(Ptr<Packet> pkt)
{
    AquaSimTrailer ast;
    SFamaHeader SFamaH;
    pkt->PeekTrailer(ast);

    SFamaH.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    SFamaH.SetDA(ast.GetNextHop());

    SFamaH.setPktType(SFamaHeader::DATA);

    pkt->AddHeader(SFamaH);
}

/**
 * Calculate residual time to next Coming Slot
 */
double
AquaSimSFama::GetTime2ComingSlot(double t)
{
    double numElapseSlot = t / slotLen;
    double res = slotLen * (std::ceil(numElapseSlot)) - t;
    if (res < 0)
    {
        res = 0;
    }

    return res;
}

/**
 * Make RTS control packet
 */
Ptr<Packet>
AquaSimSFama::MakeRTS(AquaSimAddress recver, int slotNum)
{
    NS_LOG_DEBUG("SFAMA-" << AquaSimAddress::ConvertFrom(GetAddress()) << " make RTS, slotNum is "
                          << slotNum);
    Ptr<Packet> pkt = makePkt(recver, SFamaHeader::RTS);

    SFamaHeader SFamaH;
    pkt->RemoveHeader(SFamaH);
    SFamaH.setSlotNum(slotNum);
    pkt->AddHeader(SFamaH);

    return pkt;
}

/**
 * Make CTS control packet
 */
Ptr<Packet>
AquaSimSFama::MakeCTS(AquaSimAddress rtsSender, int slotNum)
{
    NS_LOG_DEBUG("SFAMA-" << AquaSimAddress::ConvertFrom(GetAddress()) << " make CTS, slotNum is "
                          << slotNum);

    Ptr<Packet> pkt = makePkt(rtsSender, SFamaHeader::CTS);

    SFamaHeader SFamaH;
    pkt->RemoveHeader(SFamaH);
    SFamaH.setSlotNum(slotNum);
    pkt->AddHeader(SFamaH);

    return pkt;
}

/**
 * Make ACK control packet
 */
Ptr<Packet>
AquaSimSFama::MakeACK(AquaSimAddress dataSender)
{
    Ptr<Packet> pkt = makePkt(dataSender, SFamaHeader::ACK);
    return pkt;
}

Ptr<Packet>
AquaSimSFama::makePkt(AquaSimAddress destAddress, uint8_t pktType)
{
    Ptr<Packet> pkt = Create<Packet>();
    AquaSimTrailer ast;
    SFamaHeader SFamaH;

    ast.SetModeId(1);

    SFamaH.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    SFamaH.SetDA(destAddress);
    SFamaH.setPktType(pktType);

    pkt->AddHeader(SFamaH);
    pkt->AddTrailer(ast);
    return pkt;
}

void
AquaSimSFama::ProcessRTS(Ptr<Packet> pkt)
{
    SFamaHeader SFamaH;

    pkt->PeekHeader(SFamaH);

    double time2comingslot = GetTime2ComingSlot(Simulator::Now().ToDouble(Time::S));

    if (SFamaH.GetDA() == AquaSimAddress::ConvertFrom(m_device->GetAddress()))
    {
        if ((GetStatus() == IDLE_WAIT || GetStatus() == WAIT_SEND_RTS))
        {
            StopTimers();
            SetStatus(WAIT_SEND_CTS);
            waitSendTimer.m_pkt = MakeCTS(SFamaH.GetSA(), SFamaH.getSlotNum());
            waitSendTimer.Schedule(Seconds(time2comingslot));
        }
        else
        {
            NS_LOG_WARN("SFAMA-" << AquaSimAddress::ConvertFrom(GetAddress())
                                 << " received rts but unable to process at "
                                 << statusName[GetStatus()]);
            return;
        }

        waitDataTimer.backoffTime = -1;
        double time = time2comingslot + SFamaH.getSlotNum() * slotLen;
        waitDataTimer.Schedule(Seconds(time));
    }
    else if (GetStatus() != WAIT_RECV_CTS && GetStatus() != WAIT_RECV_ACK)
    {
        waitDataTimer.backoffTime = slotLen * (SFamaH.getSlotNum() - 2) + guardTime;
        DoBackoff(time2comingslot + slotLen * 2);
        if (waitDataTimer.IsRunning())
        {
            return;
        }
        waitDataTimer.Schedule(Seconds(time2comingslot + slotLen * 2 - guardTime));
    }
}

void
AquaSimSFama::ProcessCTS(Ptr<Packet> pkt)
{
    SFamaHeader SFamaH;
    pkt->PeekHeader(SFamaH);

    double time2comingslot = GetTime2ComingSlot(Simulator::Now().ToDouble(Time::S));

    if (SFamaH.GetDA() == AquaSimAddress::ConvertFrom(m_device->GetAddress()) &&
        GetStatus() == WAIT_RECV_CTS)
    {
        StopTimers();
        SetStatus(WAIT_SEND_DATA);

        dataSendTimer.Schedule(Seconds(time2comingslot));
    }
    else
    {
        double backoffTime = time2comingslot + slotLen * (SFamaH.getSlotNum() - 1);

        DoBackoff(backoffTime);
    }
}

void
AquaSimSFama::ProcessDATA(Ptr<Packet> pkt)
{
    SFamaHeader SFamaH;
    pkt->RemoveHeader(SFamaH);

    if (SFamaH.GetDA() == AquaSimAddress::ConvertFrom(m_device->GetAddress()) &&
        GetStatus() == WAIT_RECV_DATA)
    {
        StopTimers();
        SetStatus(WAIT_SEND_ACK);

        double time2Slot = GetTime2ComingSlot(Simulator::Now().ToDouble(Time::S));

        waitSendTimer.m_pkt = MakeACK(SFamaH.GetSA());
        waitSendTimer.Schedule(Seconds(time2Slot));

        Simulator::Schedule(Seconds(time2Slot + guardTime) + GetTxTime(getHeaderSize(), 1),
                            &AquaSimMac::SendUp,
                            this,
                            pkt->Copy());
    }
    pkt = 0;
}

void
AquaSimSFama::ProcessACK(Ptr<Packet> pkt)
{
    SFamaHeader SFamaH;
    pkt->PeekHeader(SFamaH);

    if (SFamaH.GetDA() == AquaSimAddress::ConvertFrom(m_device->GetAddress()) &&
        GetStatus() == WAIT_RECV_ACK)
    {
        StopTimers();
        SetStatus(WAIT_SEND_DATA);
        m_BackupSendingPktQ.back() = 0;
        m_BackupSendingPktQ.pop_back();
    }
}

void
AquaSimSFama::StopTimers()
{
    waitSendTimer.Cancel();
    waitReplyTimer.Cancel();
}

void
AquaSimSFama::PrepareSendingDATA()
{
    NS_LOG_FUNCTION(AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt());

    if (GetStatus() != IDLE_WAIT)
    {
        return;
    }

    std::queue<Ptr<Packet>> tmpQue;
    Ptr<Packet> tmpPkt;
    AquaSimAddress recverAddr;

    if (!sendingPktQ.empty())
    {
        MacHeader mach;
        sendingPktQ.front()->PeekHeader(mach);
        recverAddr = mach.GetDA();
    }
    else if (!cachedPktQ.empty())
    {
        MacHeader mach;
        tmpPkt = cachedPktQ.front();
        tmpPkt->PeekHeader(mach);
        recverAddr = mach.GetDA();

        cachedPktQ.pop();
        sendingPktQ.push(tmpPkt);
        int pktNum = 1;

        while ((pktNum < maxBurst) && (!cachedPktQ.empty()))
        {
            tmpPkt = cachedPktQ.front();
            cachedPktQ.pop();

            if (recverAddr == mach.GetDA())
            {
                sendingPktQ.push(tmpPkt);
                pktNum++;
            }
            else
            {
                tmpQue.push(tmpPkt);
            }
        }
        while (!cachedPktQ.empty())
        {
            tmpQue.push(cachedPktQ.front());
            cachedPktQ.pop();
        }

        while (!tmpQue.empty())
        {
            cachedPktQ.push(tmpQue.front());
            tmpQue.pop();
        }
    }

    if (sendingPktQ.empty())
    {
        return;
    }

    int reqSlots = GetPktTrainSlot();
    NS_LOG_DEBUG("SFAMA-" << AquaSimAddress::ConvertFrom(GetAddress())
                          << "; Req slots = " << reqSlots);
    ScheduleRTS(recverAddr, reqSlots);
}

int
AquaSimSFama::GetPktTrainSlot()
{
    NS_LOG_FUNCTION(AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt());
    int slotNum = 0;
    int size = sendingPktQ.size();

    for (int i = 0; i < size; i++)
    {
        double txtime = GetTxTime(sendingPktQ.front()).ToDouble(Time::S) + m_maxPropDelay;
        slotNum += static_cast<int>(ceil(txtime / slotLen));
        sendingPktQ.push(sendingPktQ.front());
        sendingPktQ.pop();
        slotNum++;
    }

    return slotNum + 1;
}

void
AquaSimSFama::ScheduleRTS(AquaSimAddress recver, int slot_num)
{
    double waitTime = GetTime2ComingSlot(Simulator::Now().ToDouble(Time::S));
    SetStatus(WAIT_SEND_RTS);

    waitSendTimer.m_pkt = MakeRTS(recver, slot_num);
    waitSendTimer.Schedule(Seconds(waitTime));
}

int
AquaSimSFama::RandBackoffSlots()
{
    NS_LOG_FUNCTION(AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt());
    int ans = (int)m_rand->GetValue(0.0, (double)m_maxBackoffSlots);
    return ans + 1;
}

void
AquaSimSFama::SendControlPkt(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt());

    Time txTime = GetTxTime(pkt);

    SFamaHeader SFamaH;
    pkt->PeekHeader(SFamaH);

    switch (m_device->GetTransmissionStatus())
    {
    case SLEEP:
        PowerOn();
        [[fallthrough]];
    case NIDLE:
        NS_LOG_DEBUG("SFAMA-" << AquaSimAddress::ConvertFrom(m_device->GetAddress()) << " SendDown "
                              << SFamaHeader::pktTypeName[SFamaH.getPktType()] << " dest: "
                              << SFamaH.GetDA() << " at " << Simulator::Now().GetSeconds());
        SendDown(pkt);
        Simulator::Schedule(txTime, &AquaSimSFama::StatusProcess, this);
        break;
    default:
        NS_LOG_WARN("SFAMA-" << AquaSimAddress::ConvertFrom(GetAddress())
                             << " send control pkt too fast");
        pkt = 0;
        break;
    }

    return;
}

void
AquaSimSFama::SendDataPkt(Ptr<Packet> pkt)
{
    SFamaHeader SFamaH;
    pkt->PeekHeader(SFamaH);

    switch (m_device->GetTransmissionStatus())
    {
    case SLEEP:
        PowerOn();
        [[fallthrough]];
    case NIDLE:
        NS_LOG_DEBUG("SFAMA-" << AquaSimAddress::ConvertFrom(m_device->GetAddress()) << " SendDown "
                              << SFamaHeader::pktTypeName[SFamaH.getPktType()] << " dest: "
                              << SFamaH.GetDA() << " at " << Simulator::Now().GetSeconds());
        SendDown(pkt);
        break;
    default:
        NS_LOG_WARN("SFAMA-" << AquaSimAddress::ConvertFrom(GetAddress()) << " send data too fast");
        pkt = 0;
        break;
    }

    return;
}

void
AquaSimSFama::StatusProcess()
{
    int slotNum = rtsCtsDataWaitSlotNum;

    switch (GetStatus())
    {
    case WAIT_SEND_RTS:
        SetStatus(WAIT_RECV_CTS);
        break;
    case WAIT_SEND_CTS:
        SetStatus(WAIT_RECV_DATA);
        return;
    case WAIT_SEND_ACK:
        SetStatus(WAIT_RECV_DATA);
        return;
    default:
        break;
    }

    if (waitReplyTimer.IsRunning())
    {
        NS_LOG_WARN("SFAMA-" << AquaSimAddress::ConvertFrom(GetAddress())
                             << " m_waitReplyTimer running");
        return;
    }

    Time waitTime =
        Seconds((slotLen * slotNum) + GetTime2ComingSlot(Simulator::Now().ToDouble(Time::S)));

    waitReplyTimer.Schedule(waitTime);

    return;
}

void
AquaSimSFama::DoBackoff(double time)
{
    NS_LOG_DEBUG("SFAMA-" << AquaSimAddress::ConvertFrom(GetAddress()) << " backoff " << time << "s"
                          << " at " << Simulator::Now().GetSeconds());
    StopTimers();
    SetStatus(BACKOFF);
    if (backoffTimer.IsRunning() && backoffTimer.GetDelayLeft() > Seconds(time))
    {
        time = backoffTimer.GetDelayLeft().ToDouble(Time::S);
    }
    backoffTimer.Cancel();
    backoffTimer.Schedule(Seconds(time));
}

void
AquaSimSFama::BackoffTimerProcess()
{
    NS_LOG_FUNCTION(AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt());
    SetStatus(IDLE_WAIT);
    PrepareSendingDATA();
}

void
AquaSimSFama::WaitSendTimerProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt());
    SendControlPkt(pkt);
}

void
AquaSimSFama::WaitReplyTimerProcess()
{
    double backoff_time =
        RandBackoffSlots() * slotLen + GetTime2ComingSlot(Simulator::Now().ToDouble(Time::S));

    DoBackoff(backoff_time);
}

void
AquaSimSFama::DataSendTimerProcess()
{
    NS_LOG_FUNCTION(AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt());
    if (!sendingPktQ.empty())
    {
        Ptr<Packet> pkt = sendingPktQ.front();
        sendingPktQ.pop();
        m_BackupSendingPktQ.push_back(pkt);

        SendDataPkt(pkt->Copy());
        SetStatus(WAIT_RECV_ACK);

        double txTime = GetTxTime(pkt).ToDouble(Time::S) + m_maxPropDelay;
        int slotNum = static_cast<int>(ceil(txTime / slotLen)) + 1;
        dataSendTimer.Schedule(Seconds(slotNum * slotLen));
    }
    else
    {
        while (!m_BackupSendingPktQ.empty())
        {
            sendingPktQ.push(m_BackupSendingPktQ.front());
            m_BackupSendingPktQ.pop_front();
        }

        DoBackoff(RandBackoffSlots() * slotLen);
    }
}

void
AquaSimSFama::waitDataTimerProcess(double time)
{
    if (time < 0)
    {
        StopTimers();
        SetStatus(IDLE_WAIT);
        PrepareSendingDATA();
    }
    else if (m_device->GetTransmissionStatus() == RECV)
    {
        DoBackoff(time);
    }
}

void
AquaSimSFama::SetStatus(uint8_t status)
{
    NS_LOG_DEBUG("SFAMA-" << AquaSimAddress::ConvertFrom(GetAddress()) << " set status from "
                          << statusName[m_status] << " to " << statusName[status] << " at "
                          << Simulator::Now().GetSeconds());

    m_status = status;
}

uint8_t
AquaSimSFama::GetStatus()
{
    NS_LOG_FUNCTION(AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt());
    return m_status;
}

uint32_t
AquaSimSFama::getHeaderSize()
{
    SFamaHeader sfamaH;
    return sfamaH.GetSerializedSize();
}

void
AquaSimSFama::DoDispose()
{
    while (!sendingPktQ.empty())
    {
        sendingPktQ.front() = 0;
        sendingPktQ.pop();
    }
    while (!cachedPktQ.empty())
    {
        cachedPktQ.front() = 0;
        cachedPktQ.pop();
    }
    while (!m_BackupSendingPktQ.empty())
    {
        m_BackupSendingPktQ.front() = 0;
        m_BackupSendingPktQ.pop_front();
    }
    m_rand = 0;
    AquaSimMac::DoDispose();
}

} // namespace ns3
