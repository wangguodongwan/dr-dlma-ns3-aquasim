/*
 * aqua-sim-mac-aloha.cc
 *
 *  Created on: Aug 25, 2021
 *  Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 */

#include "aqua-sim-mac-aloha.h"

#include "aqua-sim-header-mac.h"
#include "aqua-sim-header.h"
#include "aqua-sim-pt-tag.h"
#include "aqua-sim-trailer.h"

#include "ns3/double.h"
#include "ns3/integer.h"
#include "ns3/log.h"
#include "ns3/packet.h"
#include "ns3/random-variable-stream.h"
#include "ns3/simulator.h"

#include <iostream>

namespace ns3
{
NS_LOG_COMPONENT_DEFINE("AquaSimAloha");
NS_OBJECT_ENSURE_REGISTERED(AquaSimAloha);

std::vector<std::string> AquaSimAloha::alohaStatusName = {"PASSIVE", "BACKOFF", "SEND", "WAIT_ACK"};

// construct function
AquaSimAloha::AquaSimAloha()
    : AquaSimMac(),
      sendCnt(0),
      ALOHA_Status(PASSIVE),
      m_persistent(1.0),
      m_AckOn(1),
      m_minBackoff(0),
      m_maxBackoff(1.5),
      m_maxRetransmissions(3)
{
    guardTime = 0.01;
    m_rand = CreateObject<UniformRandomVariable>();
    Simulator::Schedule(Seconds(0.1), &AquaSimAloha::init, this);
}

void
AquaSimAloha::init()
{
    m_maxPropDelay = GetDevice()->GetPhy()->GetTransRange() / 1500.0;
}

AquaSimAloha::~AquaSimAloha()
{
}

TypeId
AquaSimAloha::GetTypeId()
{
    static TypeId tid = TypeId("ns3::AquaSimAloha")
                            .SetParent<AquaSimMac>()
                            .AddConstructor<AquaSimAloha>()
                            .AddAttribute("Persistent",
                                          "Persistence of sending data packets",
                                          DoubleValue(1.0),
                                          MakeDoubleAccessor(&AquaSimAloha::m_persistent),
                                          MakeDoubleChecker<double>())
                            .AddAttribute("AckOn",
                                          "If acknowledgement is on",
                                          IntegerValue(1),
                                          MakeIntegerAccessor(&AquaSimAloha::m_AckOn),
                                          MakeIntegerChecker<int>())
                            .AddAttribute("MinBackoff",
                                          "Minimum back off time",
                                          DoubleValue(0),
                                          MakeDoubleAccessor(&AquaSimAloha::m_minBackoff),
                                          MakeDoubleChecker<double>())
                            .AddAttribute("MaxBackoff",
                                          "Maximum back off time",
                                          DoubleValue(1.5),
                                          MakeDoubleAccessor(&AquaSimAloha::m_maxBackoff),
                                          MakeDoubleChecker<double>())
                            .AddAttribute("MaxRetransmissions",
                                          "Maximum number of retransmissions",
                                          IntegerValue(3),
                                          MakeIntegerAccessor(&AquaSimAloha::m_maxRetransmissions),
                                          MakeIntegerChecker<int>());
    return tid;
}

int64_t
AquaSimAloha::AssignStreams(int64_t stream)
{
    NS_LOG_FUNCTION(this << stream);
    m_rand->SetStream(stream);
    return 1;
}

void
AquaSimAloha::DoBackoff()
{
    NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(GetAddress()) << " DoBackoff  "
                          << Simulator::Now().GetSeconds());

    ALOHA_Status = BACKOFF;

    // 首先检查当前数据包是否达到最大重传次数
    if (sendCnt >= m_maxRetransmissions)
    {
        NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(GetAddress())
                              << " maximum retransmissions reached in DoBackoff, dropping packet");

        if (!pktQue.empty())
        {
            // 获取即将丢弃的数据包的信息用于日志
            Ptr<Packet> currentPkt = pktQue.front()->Copy();
            AlohaHeader alohaH;
            if (currentPkt->PeekHeader(alohaH) > 0)
            {
                AquaSimAddress destAddress = alohaH.GetDA(); // 即将丢掉包的目的地址
                auto stateIt = sendStates.find(
                    destAddress); // 在目的地址-发送状态映射表中去找到特定即将丢弃数据包的map迭代器

                if (stateIt != sendStates.end())
                {
                    NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(GetAddress())
                                          << " dropping packet to " << destAddress << " seq "
                                          << (int)alohaH.getPktSeq() << " after " << sendCnt
                                          << " retransmissions");
                }
            }
            pktQue.front() = 0;
            pktQue.pop();
        }
        sendCnt = 0;
        ProcessPassive();
        return;
    }

    Time BackoffTime = Seconds(m_rand->GetValue(m_minBackoff, m_maxBackoff));
    sendCnt++;

    NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(GetAddress()) << " scheduling backoff for "
                          << BackoffTime.GetSeconds() << " seconds"
                          << " (retry count: " << sendCnt << "/" << m_maxRetransmissions << ")");

    Simulator::Schedule(BackoffTime, &AquaSimAloha::ProcessPassive, this);
}

void
AquaSimAloha::ProcessPassive()
{
    ALOHA_Status = PASSIVE;
    SendDataPkt();
}

void
AquaSimAloha::HandleAckTimeout()
{
    NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(GetAddress()) << " ACK timeout at "
                          << Simulator::Now().GetSeconds());
    // 直接调用DoBackoff，由DoBackoff统一处理重传逻辑
    DoBackoff();
}

/*===========================Send and Receive===========================*/
bool
AquaSimAloha::TxProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(m_device->GetAddress() << pkt << Simulator::Now().GetSeconds());

    // 在添加数据包前获取当前队列大小
    uint32_t currentQueueSize = pktQue.size();
    NS_LOG_DEBUG("Before enqueue: Queue size = " << currentQueueSize);

    AquaSimTrailer ast;
    AlohaHeader alohaH;
    pkt->PeekTrailer(ast);

    alohaH.setPktType(AlohaHeader::DATA);
    alohaH.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    alohaH.SetDA(ast.GetNextHop());

    // 在 TxProcess 中设置序列号
    AquaSimAddress destAddress = alohaH.GetDA();
    auto it = sendStates.find(destAddress);
    if (it == sendStates.end()) // 如果是第一次添加以该目的地址发送数据包，初始化
    {
        SendState newState;
        newState.nextSeq = 1;
        newState.currentSeq = 0;
        sendStates[destAddress] = newState;

        NS_LOG_DEBUG("TxProcess: Initialized new state for "
                     << destAddress << " with nextSeq: " << (int)newState.nextSeq);
    }

    // 只有调用Txprocess()这个函数的数据包才是新到达的数据包，就为这个数据包正常首次更新序列号
    /*1.
    获取即将使用的序列号，我们使用的更新逻辑为总是将nextseq作为当前要发送的数据包序列号，然后接着直接为下一个以该目的地址
    发送的数据包更新预发送的nextseq*/
    uint8_t seqToSend = sendStates[destAddress].nextSeq;
    sendStates[destAddress].nextSeq = (sendStates[destAddress].nextSeq + 1) & 0x7F;

    // 说明回到了0-127开头的0号，那么我们再次将下一个数据包的序列号，即nextseq设置为1，期望序列号还是由1号为开始预发送
    if (sendStates[destAddress].nextSeq == 0)
    {
        sendStates[destAddress].nextSeq = 1; // 跳过0，序列号全程使用1-127
    }

    NS_LOG_DEBUG("TxProcess: Assigned NEW seq "
                 << (int)seqToSend << " for packet to " << destAddress
                 << ", nextSeq now: " << (int)sendStates[destAddress].nextSeq);
    // 2. 将序列号赋给新包
    alohaH.setPktSeq(seqToSend);
    pkt->AddHeader(alohaH);

    NS_LOG_DEBUG("TxProcess: Added header with seq " << (int)seqToSend << " for packet to "
                                                     << destAddress);
    pktQue.push(
        pkt); // 每一个新来的数据包都被设置为新序列号后直接加入队列，这样可以使在队列中全程保持此序列号，直到接收成功或者失败后丢弃

    // 添加数据包后获取当前队列大小
    uint32_t newQueueSize = pktQue.size();
    NS_LOG_DEBUG("After enqueue: Node " << m_device->GetAddress()
                                        << " Queue size = " << newQueueSize << " (added 1 packet)");

    SendDataPkt();
    return true;
}

void
AquaSimAloha::SendDataPkt()
{
    NS_LOG_FUNCTION(this);
    if (ALOHA_Status != PASSIVE)
    {
        NS_LOG_DEBUG("Device waiting for ACK. Packet not sent; Waiting in queue for retry.");
        return;
    }
    if (pktQue.empty())
    {
        NS_LOG_DEBUG("The queue is empty! Don't need to send!");
        return;
    }

    Ptr<Packet> pkt = pktQue.front()->Copy();
    AlohaHeader alohaH;
    pkt->PeekHeader(alohaH);
    AquaSimAddress destAddr = alohaH.GetDA();
    uint8_t pktSeq = alohaH.getPktSeq();
    sendStates[destAddr].currentSeq = pktSeq; // 将序列号设置为currentSeq，方便后续逻辑判断

    NS_LOG_DEBUG("MAC-SendDataPkt: Node " << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                                          << " preparing to send packet to " << destAddr
                                          << " Seq: " << (int)alohaH.getPktSeq() << " at time "
                                          << Simulator::Now().GetSeconds() << "s");

    double P = m_rand->GetValue(0, 1);
    if (P <= m_persistent)
    {
        ALOHA_Status = SEND;
        SendPkt(pktQue.front()->Copy());
    }
    else
    {
        sendCnt--;
        DoBackoff();
    }
    return;
}

void
AquaSimAloha::SendPkt(Ptr<Packet> pkt)
{
    AlohaHeader alohaH;
    pkt->PeekHeader(alohaH);

    Time txTime = GetTxTime(pkt);
    Time ackTxTime = GetTxTime(getHeaderSize(), 1);
    Time rtt = txTime + ackTxTime + 2 * Seconds(m_maxPropDelay) + Seconds(guardTime);

    // === 日志输出 RTT 及其组成成分 ===
    NS_LOG_DEBUG("------------------------------------------");
    NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    NS_LOG_DEBUG("[RTT-Info] Total: " << rtt.GetSeconds() << "s");
    NS_LOG_DEBUG("DataTx(" << txTime.GetSeconds() << ")");
    NS_LOG_DEBUG("AckTx(" << ackTxTime.GetSeconds() << ")");
    NS_LOG_DEBUG("PropDelay(" << 2 * m_maxPropDelay << ")");
    NS_LOG_DEBUG("Guard(" << guardTime << ")");
    NS_LOG_DEBUG("------------------------------------------");
    // ======================================

    switch (m_device->GetTransmissionStatus())
    {
    case SLEEP:
        PowerOn();
        [[fallthrough]];
    case NIDLE: {
        if (alohaH.getPktType() == AlohaHeader::DATA)
        {
            if ((alohaH.GetDA() != AquaSimAddress::GetBroadcast()) && m_AckOn)
            {
                ALOHA_Status = WAIT_ACK;
                waitAckTimer = Simulator::Schedule(rtt, &AquaSimAloha::HandleAckTimeout, this);
            }
        }

        pkt->PeekHeader(alohaH);
        NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(m_device->GetAddress()) << " SendDown "
                              << AlohaHeader::pktTypeName[alohaH.getPktType()] << " pkt seq is "
                              << (int)alohaH.getPktSeq() << " dest: " << alohaH.GetDA() << " "
                              << Simulator::Now().GetSeconds());

        SendDown(pkt);
        break;
    }
    default:
        NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                              << " TX/(TX|RX) collision, backing off");
        DoBackoff();
    }
}

// 检查是否重复包
bool
AquaSimAloha::isDuplicatePacket(AquaSimAddress srcAddr, uint8_t seq)
{
    auto srcIt = receivedPackets.find(srcAddr);
    if (srcIt == receivedPackets.end())
    {
        // 没有该源地址的记录，不是重复包
        return false;
    }

    // 在deque中线性查找此源地址对应的序列号
    const auto& cache = srcIt->second;
    for (uint8_t cachedSeq : cache)
    {
        if (cachedSeq == seq)
        {
            return true;
        }
    }
    return false;
}

// 添加包到接收缓存 - 修改为删除最旧的值
void
AquaSimAloha::addToReceivedCache(AquaSimAddress srcAddr, uint8_t seq)
{
    auto& cache = receivedPackets[srcAddr]; // 获得此源地址对应的序列号缓存

    // 记录添加前的缓存内容
    std::string beforeContents = "[";
    for (size_t i = 0; i < cache.size(); ++i)
    {
        if (i > 0)
        {
            beforeContents += ", ";
        }
        beforeContents += std::to_string((int)cache[i]);
    }
    beforeContents += "]";

    size_t prevSize = cache.size(); // 添加欲接收此数据包前的缓存大小

    // 插入新接收数据包的序列号到尾部
    cache.push_back(seq);

    // 限制缓存大小，防止无限增长
    if (cache.size() > MAX_SEQ_CACHE_SIZE)
    {
        uint8_t erasedSeq = cache.front(); // 获取最旧的元素（头部）
        cache.pop_front();                 // 删除最旧的元素

        // 构建添加后的缓存内容字符串
        std::string afterContents = "[";
        for (size_t i = 0; i < cache.size(); ++i)
        {
            if (i > 0)
            {
                afterContents += ", ";
            }
            afterContents += std::to_string((int)cache[i]);
        }
        afterContents += "]";

        NS_LOG_DEBUG(
            "Aloha-" << AquaSimAddress::ConvertFrom(m_device->GetAddress()) << " adding seq "
                     << (int)seq << " from " << srcAddr << " - Cache BEFORE: " << beforeContents
                     << " (size: " << prevSize << ")"
                     << " - ERASED seq " << (int)erasedSeq << " (oldest)"
                     << " - Cache AFTER: " << afterContents << " (size: " << cache.size() << ")");
    }
    else
    {
        // 构建添加后的缓存内容字符串
        std::string afterContents = "[";
        for (size_t i = 0; i < cache.size(); ++i)
        {
            if (i > 0)
            {
                afterContents += ", ";
            }
            afterContents += std::to_string((int)cache[i]);
        }
        afterContents += "]";

        NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                              << " added seq " << (int)seq << " from " << srcAddr << " - Cache: "
                              << afterContents << " (size: " << cache.size() << ")");
    }
}

bool
AquaSimAloha::RecvProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(m_device->GetAddress());
    AlohaHeader alohaH;
    pkt->RemoveHeader(alohaH);

    if ((alohaH.GetDA()) != AquaSimAddress::GetBroadcast())
    {
        NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(m_device->GetAddress()) << " recv "
                              << AlohaHeader::pktTypeName[alohaH.getPktType()] << " pkt seq is "
                              << (int)alohaH.getPktSeq() << " dest: " << alohaH.GetDA()
                              << " size: " << pkt->GetSize() << " from: " << alohaH.GetSA()
                              << " at " << Simulator::Now().GetSeconds());
    }

    AquaSimAddress srcAddr = alohaH.GetSA();
    AquaSimAddress recver = alohaH.GetDA();
    AquaSimAddress myAddr = AquaSimAddress::ConvertFrom(m_device->GetAddress());

    if (recver != myAddr && recver != AquaSimAddress::GetBroadcast())
    {
        pkt = 0;
        return true;
    }

    if (recver == AquaSimAddress::GetBroadcast())
    {
        NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                              << " recv broadcast pkt from:" << srcAddr << " at "
                              << Simulator::Now().GetSeconds());
        if (alohaH.getPktType() == AlohaHeader::DATA)
        {
            NS_LOG_DEBUG("this is a DATA broadcast , wait for send up to routing!");
            SendUp(pkt->Copy());
            pkt = 0;
        }
        return true;
    }

    if (alohaH.getPktType() == AlohaHeader::ACK)
    {
        bool validAck = validAckPktSeq(alohaH.getPktSeq(), srcAddr);
        if (validAck)
        {
            waitAckTimer.Cancel();
            sendCnt = 0;
            NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                                  << " successfully received ACK for seq "
                                  << (int)alohaH.getPktSeq() << " from " << srcAddr);

            if (!pktQue.empty())
            {
                pktQue.front() = 0;
                pktQue.pop();
            }

            ProcessPassive();
        }
        else
        {
            NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                                  << " received invalid ACK with seq " << (int)alohaH.getPktSeq()
                                  << " from " << srcAddr);
        }
    }
    else if (alohaH.getPktType() == AlohaHeader::DATA)
    {
        uint8_t pktSeq = alohaH.getPktSeq();

        // 检查是否收到了重复包（防止多次接收同一个数据包的重传包）
        if (isDuplicatePacket(srcAddr, pktSeq))
        { // 利用缓存中是否存在相同序列号的包来判断是否是重传包，从而丢掉重传包，但是仍然回复ACK
            NS_LOG_DEBUG("Aloha-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                                  << " received duplicate DATA packet, seq: " << (int)pktSeq
                                  << " from " << srcAddr << ", resending ACK");

            // 即使是重复包，也回复ACK（因为可能之前的ACK丢失了）
            ReplyACK(srcAddr, pktSeq);
        }
        else
        {
            // 第一次来到此接收端的新数据包，添加到接收缓存
            addToReceivedCache(srcAddr, pktSeq);

            if (m_AckOn)
            {
                ReplyACK(srcAddr, pktSeq);
            }

            // 延迟一段时间后向上层提交
            Simulator::Schedule(GetTxTime(getHeaderSize(), 1) + Seconds(guardTime),
                                &AquaSimAloha::SendUp,
                                this,
                                pkt->Copy());
        }
    }

    pkt = 0;
    return true;
}

bool
AquaSimAloha::validAckPktSeq(uint8_t pktSeq, AquaSimAddress srcAddress)
{
    auto it = sendStates.find(srcAddress);
    if (it == sendStates.end())
    {
        NS_LOG_WARN("Aloha-recv a ack but no sending data state found!");
        return false;
    }

    // 检查ACK序列号是否匹配当前发送的数据包的序列号
    if (pktSeq == it->second.currentSeq)
    {
        return true;
    }
    else // ACK与数据包序列号不匹配
    {
        NS_LOG_DEBUG("Aloha-ACK seq mismatch: expected " << (int)it->second.currentSeq << ", got "
                                                         << (int)pktSeq);
        return false;
    }
}

void
AquaSimAloha::ReplyACK(AquaSimAddress dataSender, int ackSeq)
{
    NS_LOG_FUNCTION(this);
    SendPkt(MakeACK(dataSender, ackSeq));
}

Ptr<Packet>
AquaSimAloha::MakeACK(AquaSimAddress dataSender, int ackSeq)
{
    NS_LOG_FUNCTION(this);

    Ptr<Packet> pkt = Create<Packet>();
    AquaSimTrailer ast;
    AlohaHeader alohaH;

    ast.SetModeId(1);
    alohaH.setPktType(AlohaHeader::ACK);
    alohaH.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    alohaH.SetDA(dataSender);
    alohaH.setPktSeq(ackSeq & 0x7F); // 确保序列号在1-127范围内
    ast.SetSAddr(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    ast.SetDAddr(dataSender);
    pkt->AddHeader(alohaH);
    pkt->AddTrailer(ast);

    return pkt;
}

uint32_t
AquaSimAloha::getHeaderSize()
{
    AlohaHeader alohaHeader;
    return alohaHeader.GetSerializedSize();
}

void
AquaSimAloha::DoDispose()
{
    NS_LOG_FUNCTION(this);
    while (!pktQue.empty())
    {
        pktQue.front() = 0;
        pktQue.pop();
    }
    sendStates.clear();
    receivedPackets.clear();
    m_rand = 0;
    AquaSimMac::DoDispose();
}
} // namespace ns3
