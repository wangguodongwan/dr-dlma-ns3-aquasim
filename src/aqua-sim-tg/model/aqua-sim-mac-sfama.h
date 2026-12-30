/*
 * aqua-sim-mac-sfama.h
 *
 *  Created on: Sep 16, 2021
 *  Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 */

#ifndef AQUA_SIM_MAC_SFAMA_H
#define AQUA_SIM_MAC_SFAMA_H

#include "aqua-sim-channel.h"
#include "aqua-sim-mac.h"

#include "ns3/packet.h"
#include "ns3/random-variable-stream.h"
#include "ns3/timer.h"

#include <queue>

namespace ns3
{

class AquaSimSFama;

/**
 * \ingroup aqua-sim-ng
 *
 * \brief Helper timer class for SFAMA
 */
class AquaSimSFama_Wait_Send_Timer : public Timer
{
    friend class AquaSimSFama;

  public:
    AquaSimSFama_Wait_Send_Timer(Ptr<AquaSimSFama> mac)
        : Timer(Timer::CANCEL_ON_DESTROY)
    {
        m_mac = mac;
    }

    ~AquaSimSFama_Wait_Send_Timer()
    {
        m_mac = 0;
        m_pkt = 0;
    }

  protected:
    Ptr<AquaSimSFama> m_mac;
    Ptr<Packet> m_pkt;
    void expire();
};

class AquaSimSFama_Wait_Data_Timer : public Timer
{
    friend class AquaSimSFama;

  public:
    AquaSimSFama_Wait_Data_Timer(Ptr<AquaSimSFama> mac)
        : Timer(Timer::CANCEL_ON_DESTROY)
    {
        m_mac = mac;
    }

    ~AquaSimSFama_Wait_Data_Timer()
    {
        m_mac = 0;
    }

  protected:
    Ptr<AquaSimSFama> m_mac;
    double backoffTime;
    void expire();
};

/**
 * \brief Helper timer class for SFAMA
 */
class AquaSimSFama_Wait_Reply_Timer : public Timer
{
    friend class AquaSimSFama;

  public:
    AquaSimSFama_Wait_Reply_Timer(Ptr<AquaSimSFama> mac)
        : Timer(Timer::CANCEL_ON_DESTROY)
    {
        m_mac = mac;
    }

    ~AquaSimSFama_Wait_Reply_Timer()
    {
        m_mac = 0;
    }

  protected:
    Ptr<AquaSimSFama> m_mac;
    void expire();
};

/**
 * \brief Helper timer class for SFAMA
 */
class AquaSimSFama_Backoff_Timer : public Timer
{
    friend class AquaSimSFama;

  public:
    AquaSimSFama_Backoff_Timer(Ptr<AquaSimSFama> mac)
        : Timer(Timer::CANCEL_ON_DESTROY)
    {
        m_mac = mac;
    }

    ~AquaSimSFama_Backoff_Timer()
    {
        m_mac = 0;
    }

  protected:
    Ptr<AquaSimSFama> m_mac;
    void expire();
};

/**
 * \brief Helper timer class for SFAMA
 */
class AquaSimSFama_DataSend_Timer : public Timer
{
    friend class AquaSimSFama;

  public:
    AquaSimSFama_DataSend_Timer(Ptr<AquaSimSFama> mac)
        : Timer(Timer::CANCEL_ON_DESTROY)
    {
        m_mac = mac;
    }

    ~AquaSimSFama_DataSend_Timer()
    {
        m_mac = 0;
    }

  protected:
    Ptr<AquaSimSFama> m_mac;
    void expire();
};

/**
 * \brief Slotted FAMA protocol
 */
class AquaSimSFama : public AquaSimMac
{
  public:
    AquaSimSFama();
    ~AquaSimSFama() override;
    static TypeId GetTypeId();
    int64_t AssignStreams(int64_t stream) override;

    bool RecvProcess(Ptr<Packet> pkt) override;
    bool TxProcess(Ptr<Packet> pkts) override;
    uint32_t getHeaderSize() override;

    uint8_t m_status;

    static std::vector<std::string> statusName;

  private:
    double guardTime;
    double slotLen;
    double rtsCtsDataWaitSlotNum;
    double m_maxPropDelay;
    int m_maxBackoffSlots;
    int maxBurst;

    AquaSimSFama_Wait_Send_Timer waitSendTimer;
    AquaSimSFama_Wait_Reply_Timer waitReplyTimer;
    AquaSimSFama_Backoff_Timer backoffTimer;
    AquaSimSFama_DataSend_Timer dataSendTimer;
    AquaSimSFama_Wait_Data_Timer waitDataTimer;

    std::queue<Ptr<Packet>> sendingPktQ;
    std::queue<Ptr<Packet>> cachedPktQ;
    std::deque<Ptr<Packet>> m_BackupSendingPktQ;

    Ptr<UniformRandomVariable> m_rand;

  protected:
    enum AquaSimSFama_Status
    {
        IDLE_WAIT, /*do nothing but just wait*/
        WAIT_SEND_RTS,
        WAIT_SEND_CTS,
        WAIT_RECV_CTS,
        WAIT_SEND_DATA,
        WAIT_RECV_DATA,
        WAIT_SEND_ACK,
        WAIT_RECV_ACK,
        BACKOFF
    };

    void initSlotLen();
    void initTimer();

    void WaitSendTimerProcess(Ptr<Packet> pkt);
    void BackoffTimerProcess();
    void WaitReplyTimerProcess();
    void DataSendTimerProcess();
    void waitDataTimerProcess(double time);

    Ptr<Packet> MakeRTS(AquaSimAddress recver, int slotNum);
    Ptr<Packet> MakeCTS(AquaSimAddress rtsSender, int slotNum);
    Ptr<Packet> MakeACK(AquaSimAddress dataSender);
    Ptr<Packet> makePkt(AquaSimAddress destAddress, uint8_t pktType);

    void FillDATA(Ptr<Packet> pkt);

    void ProcessRTS(Ptr<Packet> pkt);
    void ProcessCTS(Ptr<Packet> pkt);
    void ProcessDATA(Ptr<Packet> pkt);
    void ProcessACK(Ptr<Packet> pkt);

    void DoBackoff(double time);
    void SendControlPkt(Ptr<Packet> pkt);
    void SendDataPkt(Ptr<Packet> pkt);
    void SetStatus(uint8_t status);
    uint8_t GetStatus();
    void StopTimers();
    void PrepareSendingDATA();
    int GetPktTrainSlot();
    void ScheduleRTS(AquaSimAddress recver, int slot_num);
    double GetTime2ComingSlot(double t);
    int RandBackoffSlots();
    void StatusProcess();

    friend class AquaSimSFama_Backoff_Timer;
    friend class AquaSimSFama_Wait_Send_Timer;
    friend class AquaSimSFama_Wait_Reply_Timer;
    friend class AquaSimSFama_DataSend_Timer;
    friend class AquaSimSFama_Wait_Data_Timer;

    void DoDispose() override;
}; // class AquaSimSFama

} // namespace ns3

#endif /* AQUA_SIM_MAC_SFAMA_H */
