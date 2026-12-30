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

#ifndef AQUA_SIM_NG_MASTER_AQUA_SIM_MAC_PMAC_N_H
#define AQUA_SIM_NG_MASTER_AQUA_SIM_MAC_PMAC_N_H

#include "aqua-sim-header-mac.h"
#include "aqua-sim-mac.h"

#include "ns3/event-id.h"
#include "ns3/packet.h"
#include "ns3/random-variable-stream.h"
#include "ns3/timer.h"

#include <map>
#include <math.h>
#include <queue>

namespace ns3
{

class AquaSimPmacn;

/**
 * \ingroup aqua-sim-ng
 *
 * \brief Implementation of pmac protocol in underwater
 */

class PmacnHeader : public MacHeader
{
  public:
    enum PacketType
    {
        DATA,
        DATA_ACK,
        ACK,
        PROBE,
        ACK_PROBE,
        TRIGGER,
        ACK_TRIGGER,
        TIME_ALIGN,
        ACK_TIME_ALIGN,
        MC_PROBE,
        ACK_MC_PROBE,
        MC_TRIGGER,
        ACK_MC_TRIGGER,
        MC_TIME_ALIGN,
        ACK_MC_TIME_ALIGN,
        NOTE_TIME_ALIGN,
        ACK_NOTE_TIME_ALIGN
    };

    PmacnHeader();
    ~PmacnHeader() override;

    static TypeId GetTypeId();

    void SetPktType(uint8_t pktType);
    void SetPktId(uint8_t pktId);
    void Setackpo(uint8_t ackpo);
    void Setfirstbackflag(uint16_t firstbackflag);

    int GetPktType();
    uint8_t GetPktId();
    uint8_t Getackpo();
    uint16_t Getfirstbackflag();

    uint32_t GetSerializedSize() const override;
    void Serialize(Buffer::Iterator start) const override;
    uint32_t Deserialize(Buffer::Iterator start) override;
    void Print(std::ostream& os) const override;
    TypeId GetInstanceTypeId() const override;

  private:
    uint8_t m_PktType;
    uint8_t pktId;
    uint8_t ackpo = 0; // ack for which position
    uint16_t firstbackflag = 0;
}; // class PmacnHeader

class PmacnInitHeader : public Header
{
  public:
    PmacnInitHeader();
    ~PmacnInitHeader() override;

    static TypeId GetTypeId();

    uint32_t GetSerializedSize() const override;
    void Serialize(Buffer::Iterator start) const override;
    uint32_t Deserialize(Buffer::Iterator start) override;
    void Print(std::ostream& os) const override;
    TypeId GetInstanceTypeId() const override;

    uint64_t sendProbe;
    uint64_t recvProbe;
    uint64_t sendAckProbe;
    uint64_t recvAckProbe;

    uint64_t maxSlot;

    uint64_t sendTimeAlignToStartTime;

    uint64_t token;

}; // class PmacnInitHeader

class AquaSimPmacn : public AquaSimMac
{
  public:
    AquaSimPmacn();

    ~AquaSimPmacn() override;

    static TypeId GetTypeId();

    int64_t AssignStreams(int64_t stream) override;

    bool TxProcess(Ptr<Packet> pkt) override;

    bool RecvProcess(Ptr<Packet> pkt) override;

    uint32_t getHeaderSize() override;

  protected:
    void init();
    void sendInitPacket(Ptr<Packet> pkt);
    void sendInitAckPacket(Ptr<Packet> pkt);

    int whichchain(Ptr<ns3::AquaSimNetDevice> m_device);
    int whichchainint(int m_device);

    Ptr<Packet> makeProbe();
    Ptr<Packet> makeAckProbe(Ptr<Packet> pkt);
    Ptr<Packet> makeAckMcProbe(Ptr<Packet> pkt);
    Ptr<Packet> makeMcProbe();
    Ptr<Packet> makeTrigger();
    Ptr<Packet> makeMcTrigger();
    Ptr<Packet> makeAckTrigger();
    Ptr<Packet> makeAckMcTrigger();
    Ptr<Packet> makeTimeAlign();
    Ptr<Packet> makeMcTimeAlign();
    Ptr<Packet> makeAckTimeAlign();
    Ptr<Packet> makeAckMcTimeAlign();

    void retryInitPacket(Ptr<Packet> pkt);

    void processProbe(Ptr<Packet> pkt);
    void processMcProbe(Ptr<Packet> pkt);
    void processAckProbe(Ptr<Packet> pkt);
    void processAckMcProbe(Ptr<Packet> pkt);
    void processTrigger(Ptr<Packet> pkt);
    void processMcTrigger(Ptr<Packet> pkt);
    void processAckTrigger(Ptr<Packet> pkt);
    void processTimeAlign(Ptr<Packet> pkt);
    void processAckTimeAlign(Ptr<Packet> pkt);
    void processAckMcTrigger(Ptr<Packet> pkt);
    void processMcTimeAlign(Ptr<Packet> pkt);
    void processAckMcTimeAlign(Ptr<Packet> pkt);

    Time makeTime();
    Ptr<Packet> MakeACK();
    void SendPkt(Ptr<Packet> pkt);
    void SendDataPkt();
    void waitToPassive();
    bool recvInitPacket(Ptr<Packet> pkt);
    void DoDispose() override;

    EventId retryId;

    enum
    {
        PASSIVE,
        SEND_DATA,
        WAIT_ACK,
        WAIT_PROBE,
        WAIT_ACK_PROBE,
        WAIT_TRIGGER,
        WAIT_ACK_TRIGGER,
        WAIT_TIME_ALIGN,
        WAIT_ACK_TIME_ALIGN,
        WAIT_MC_PROBE,
        WAIT_ACK_MC_PROBE,
        WAIT_MC_TRIGGER,
        WAIT_ACK_MC_TRIGGER,
        WAIT_MC_TIME_ALIGN,
        WAIT_ACK_MC_TIME_ALIGN
    } PMACN_Status;

    Time startTime;
    int m_AckOn; /// 是否需要ack，默认需要
    int m_ack;
    int m_maxDataPktSize; /// 最大包长
    Time timeSlot;
    Time nextHopSlot;
    int token;
    int chainnums;
    int chainlength;
    uint8_t ackp = 0;

    uint8_t nextSendPktId;
    uint8_t nextRecvPktId;
    uint8_t nextSendupId;
    uint8_t nextRecvupId;
    uint8_t nextSenddownId;
    uint8_t nextRecvdownId;
    uint8_t nextSendleftId;
    uint8_t nextRecvleftId;
    uint8_t nextSendrightId;
    uint8_t nextRecvrightId;
    uint8_t recvp;
    uint8_t sendp;

    AquaSimAddress preNode;
    AquaSimAddress begNode;
    AquaSimAddress endNode;
    AquaSimAddress sink;
    AquaSimAddress note;

    std::queue<Ptr<Packet>> PktQ_;
    Ptr<UniformRandomVariable> m_rand;

}; // class AquaSimAloha

} // namespace ns3

#endif // AQUA_SIM_NG_MASTER_AQUA_SIM_MAC_PMAC_N_H
