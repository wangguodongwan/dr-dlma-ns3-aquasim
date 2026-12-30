/*
 * Copyright (c) 2021 The City University of New York
 * Copyright (c) 2021, 2025 Jilin University
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Dmitrii Dugaev <ddugaev@gradcenter.cuny.edu>
 *         chenhao <chenhao2118@mails.jlu.edu.cn>
 * 	   	   SpinachAn <anbn22@mails.jlu.edu.cn>
 */

#include "aqua-sim-mac-TDMA.h"

#include "aqua-sim-header-mac.h"
#include "aqua-sim-trailer.h"

#include "ns3/log.h"
#include "ns3/packet.h"
#include "ns3/simulator.h"
#include "ns3/uinteger.h"

#include <limits>

namespace ns3
{

// TODO: 时隙越界检查
// TODO: 令牌分配越界检查
// TODO: 无效时隙长度检查
// TODO: 是否记录数据包, 过滤重复数据

NS_LOG_COMPONENT_DEFINE("AquaSimTDMA");
NS_OBJECT_ENSURE_REGISTERED(AquaSimTDMA);

TypeId
AquaSimTDMA::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimTDMA")
            .SetParent<AquaSimMac>()
            .AddConstructor<AquaSimTDMA>()
            .AddAttribute("SlotNum",
                          "Number of slots in a TDMA frame",
                          UintegerValue(4),
                          MakeUintegerAccessor(&AquaSimTDMA::m_slotNum),
                          MakeUintegerChecker<uint32_t>(1, 8))
            .AddAttribute("Token",
                          "Token for this node, default: (address - 1) % SlotNum",
                          UintegerValue(std::numeric_limits<uint32_t>::max()),
                          MakeUintegerAccessor(&AquaSimTDMA::m_token),
                          MakeUintegerChecker<uint32_t>())
            .AddAttribute("SlotLen",
                          "Length of a TDMA slot, default: auto-calculated",
                          TimeValue(Seconds(0)),
                          MakeTimeAccessor(&AquaSimTDMA::m_slotLen),
                          MakeTimeChecker(Seconds(0.0), Seconds(100.0)));
    return tid;
}

AquaSimTDMA::AquaSimTDMA()
    : AquaSimMac()
{
}

AquaSimTDMA::~AquaSimTDMA()
{
}

void
AquaSimTDMA::DoInitialize()
{
    NS_LOG_FUNCTION(this);
    if (m_slotLen.IsZero())
    {
        auto maxtransrange = GetDevice()->GetPhy()->GetTransRange();
        Time maxpropdelay = Seconds(maxtransrange / 1500.0);
        Time preamble_and_prefix = GetTxTime(80, 1); // 80 bytes for preamble and prefix
        m_slotLen = maxpropdelay + GUARD + preamble_and_prefix;
    }
    if (m_token == std::numeric_limits<uint32_t>::max())
    {
        m_token = (m_address.GetAsInt() - 1) % m_slotNum; // node token
    }
    else
    {
        NS_ASSERT_MSG(m_token < m_slotNum, "Token must be in the range of [0, SlotNum-1]");
    }

    NS_LOG_INFO("Address " << m_address << " : TDMA Slot Length = " << m_slotLen.As(Time::S)
                           << "s, Token = " << m_token);

    // 启动周期性发送, 延时稍微加长一点以避免与上层下发冲突
    Time t = calTime2Send() + MilliSeconds(10);
    Simulator::Schedule(t, &AquaSimTDMA::SendingSlot, this);

    AquaSimMac::DoInitialize();
}

void
AquaSimTDMA::DoDispose()
{
    NS_LOG_FUNCTION(this);
    while (!pktQue.empty())
    {
        pktQue.front() = 0;
        pktQue.pop();
    }
    AquaSimMac::DoDispose();
}

void
AquaSimTDMA::SendingSlot()
{
    NS_LOG_FUNCTION(this);
    // 只有在发送队列非空时才发送
    if (!pktQue.empty())
    {
        NS_LOG_INFO("Address " << m_address << " : TDMA Frame " << GetFrameNum() << " at "
                               << Simulator::Now().As(Time::S) << " send packet");
        SendPkt();
    }
    else
    {
        NS_LOG_DEBUG("Address " << m_address << " : TDMA Frame " << GetFrameNum() << " at "
                                << Simulator::Now().As(Time::S) << " no packet to send");
    }
    // 调度下一个发送时隙
    Time t = calTime2Send(true) + MilliSeconds(10);
    Simulator::Schedule(t, &AquaSimTDMA::SendingSlot, this);
}

uint
AquaSimTDMA::GetFrameNum()
{
    Time frameDuration = m_slotLen * m_slotNum;
    return (Simulator::Now() / frameDuration).GetInt();
}

bool
AquaSimTDMA::TxProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this << pkt);
    AquaSimTrailer ast;
    pkt->PeekTrailer(ast);

    MacHeader mach;
    mach.SetSA(m_address);
    mach.SetDA(ast.GetNextHop());
    pkt->AddHeader(mach);

    pktQue.push(pkt);
    return true;
}

bool
AquaSimTDMA::RecvProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this << pkt);
    MacHeader mach;
    pkt->RemoveHeader(mach);

    AquaSimAddress recver = mach.GetDA();
    AquaSimAddress myAddr = m_address;

    if (recver != myAddr && recver != AquaSimAddress::GetBroadcast())
    {
        NS_LOG_INFO("Address " << m_address << " : TDMA Frame " << GetFrameNum() << " at "
                               << Simulator::Now().As(Time::S) << " recv packet to " << mach.GetDA()
                               << " , drop it");
        pkt = 0;
        return true;
    }

    NS_LOG_INFO("Address " << m_address << " : TDMA Frame " << GetFrameNum() << " at "
                           << Simulator::Now().As(Time::S) << " recv packet to " << mach.GetDA()
                           << " , send up");
    SendUp(pkt->Copy());
    pkt = 0;
    return true;
}

int64_t
AquaSimTDMA::AssignStreams(int64_t stream)
{
    return 0;
}

void
AquaSimTDMA::SendPkt()
{
    Ptr<Packet> pkt = pktQue.front()->Copy();

    MacHeader mach;
    pkt->PeekHeader(mach);
    auto dest = mach.GetDA();

    switch (m_device->GetTransmissionStatus())
    {
    case SLEEP: {
        PowerOn();
        [[fallthrough]];
    }
    case NIDLE: {
        NS_LOG_INFO("Address " << m_address << " : Send packet(" << pkt->GetSize() << "B) to "
                               << dest << " at " << Simulator::Now().As(Time::S));
        SendDown(pkt);
        // TODO: 正常应该数据成功发送后再弹出队列, 但是SendDown后续函数太深, 所以这里先简化处理
        pktQue.pop();
        break;
    }
    default:
        NS_LOG_WARN("TDMA-send false");
    }
}

Time
AquaSimTDMA::calTime2Send(bool nextSendingslot)
{
    uint num = (int)(Simulator::Now().GetDouble() / m_slotLen.GetDouble());
    uint nowT = num % m_slotNum;
    uint nowF = num / m_slotNum;
    NS_ASSERT(nowF == GetFrameNum());

    // 稍稍越过当前时隙开始时间，其实也可以考虑在当前时隙发送
    const Time maxLatency{"10ms"};
    uint currentS = ((Simulator::Now() / m_slotLen).GetInt());
    uint currentT = currentS % m_slotNum;

    uint interval = (m_token + m_slotNum - currentT) % m_slotNum;
    Time targetTime = (currentS + interval) * m_slotLen;
    Time duration = targetTime - Simulator::Now();

    NS_LOG_DEBUG("Address " << m_address << " : Now " << Simulator::Now().As(Time::S) << " Frame "
                            << nowF << " Slot " << nowT << " Token " << m_token << " sending slot "
                            << (currentS + interval) << " at " << targetTime.As(Time::S)
                            << " duration " << duration.As(Time::S));

    // 若必须等待下一次发送时隙且当前就是自己的时隙，则跳到下一帧
    if (nextSendingslot && interval == 0)
    {
        duration += m_slotLen * m_slotNum;
        NS_LOG_DEBUG("Address " << m_address << " : Move to next frame sending slot, new duration "
                                << duration.As(Time::S));
    }
    if (duration.IsNegative())
    {
        // 已经错过了时隙起点：如果只晚了少量，允许当前时隙立即发送
        if (duration + maxLatency >= Time(0))
        {
            duration = Seconds(0);
            NS_LOG_DEBUG("Address " << m_address << " : Missed sending slot but within max latency"
                                    << maxLatency.As(Time::S) << ", send now");
        }
        else
        {
            // 否则跳到下一帧的该时隙
            duration = duration + m_slotLen * m_slotNum;
            NS_LOG_DEBUG("Address " << m_address
                                    << " : Missed sending slot, move to next frame, new duration "
                                    << duration.As(Time::S));
        }
    }

    return duration;
}
} // namespace ns3
