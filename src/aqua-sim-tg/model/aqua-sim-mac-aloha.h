/*
 * aqua-sim-mac-aloha.h
 *
 *  Created on: Aug 25, 2021
 *  Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 */

#ifndef AQUA_SIM_MAC_ALOHA_H
#define AQUA_SIM_MAC_ALOHA_H

#include "aqua-sim-address.h"
#include "aqua-sim-mac.h"

#include "ns3/event-id.h"

#include <map>
#include <queue>
#include <set>

namespace ns3
{

/**
 * \ingroup aqua-sim-ng
 *
 * ALOHA MAC layer
 */
class AquaSimAloha : public AquaSimMac
{
  public:
    AquaSimAloha();
    ~AquaSimAloha() override;

    static TypeId GetTypeId();
    int64_t AssignStreams(int64_t stream) override;

    bool RecvProcess(Ptr<Packet> pkt) override;
    bool TxProcess(Ptr<Packet> pkt) override;

    enum AlohaStatus
    {
        PASSIVE = 0,
        BACKOFF,
        SEND,
        WAIT_ACK
    };

    static std::vector<std::string> alohaStatusName;

  protected:
    void DoDispose() override;

  private:
    // 发送状态结构
    struct SendState
    {
        uint8_t nextSeq;         // 下一个要发送的序列号 (1-127)
        uint8_t currentSeq;      // 当前正在发送的序列号
        uint8_t retransmitCount; // 当前包的重传次数
    };

    // 数据包的目的地址-发送状态映射表
    std::map<AquaSimAddress, SendState> sendStates;
    // 接收缓存：源地址 ->
    // 针对该源地址已接收的序列号集合（将原来的std::set改为使用std::deque，保持插入顺序）
    std::map<AquaSimAddress, std::deque<uint8_t>>
        receivedPackets; // 接收端会针对其收到的数据包的源地址维护一个序列号映射缓存（即接收端接收过此源地址的历史序列号缓存）

    void DoBackoff();
    void ProcessPassive();
    void SendDataPkt();
    void SendPkt(Ptr<Packet> pkt);
    void ReplyACK(AquaSimAddress dataSender, int ackSeq);
    Ptr<Packet> MakeACK(AquaSimAddress dataSender, int ackSeq);
    uint32_t getHeaderSize() override;
    void init();
    bool isDuplicatePacket(AquaSimAddress srcAddr, uint8_t seq);
    void addToReceivedCache(AquaSimAddress srcAddr, uint8_t seq);
    void HandleAckTimeout();
    bool validAckPktSeq(uint8_t pktSeq, AquaSimAddress srcAddress);

    std::queue<Ptr<Packet>> pktQue;
    int sendCnt;
    AlohaStatus ALOHA_Status;
    double m_persistent;
    int m_AckOn;
    double m_minBackoff;
    double m_maxBackoff;
    double guardTime;
    double m_maxPropDelay;
    Ptr<UniformRandomVariable> m_rand;
    EventId waitAckTimer;
    int m_maxRetransmissions;
    static const uint32_t MAX_SEQ_CACHE_SIZE = 10;
}; // class AquaSimAloha

} // namespace ns3

#endif /* AQUA_SIM_MAC_ALOHA_H */
