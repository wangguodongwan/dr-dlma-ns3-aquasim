/*
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation;
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 *
 * Date:2021.4.7
 * Author: spinachAn <********@mails.jlu.edu.cn>
 */

#ifndef AQUA_SIM_MAC_GOAL_N_H
#define AQUA_SIM_MAC_GOAL_N_H
/***********************************************************
 * This is a geo-routing MAC designed in cross-layer approach
 * It smoonthly integrates VBF and handshake to avoid collisions
 * and guarantee a better reliability
 * The corresponding conference paper is
 @inproceedings{Zhu2010co:geomac,
    author={Yibo Zhu and Zhong Zhou and Peng Zheng and Jun-Hong Cui},
    title={{An Efficient Geo-Routing Aware MAC Protocol for Underwater Acoustic Networks (Invited
 Paper)}}, year= {2010}, booktitle= {Proc. ADHOCNETS}, pages= {185--200}, address= {Victoria, BC,
 Canada}
 }

 The Journal verion is
 @article{Zhu2011at:effic,
    author={Yibo Zhu and Zhong Zhou and Zheng Peng and Jun-Hong Cui},
    title={{An Efficient Geo-routing Aware MAC Protocol for Underwater Acoustic Networks}},
    year= {2011},
    journal= {ICST Transactions on Mobile Communications and Applications},
    pages= {1--14},
    number= {7--9},
    volume= {11}
 }
 */

#include "aqua-sim-header-mac.h"
#include "aqua-sim-mac.h"

#include "ns3/packet.h"
#include "ns3/ptr.h"
#include "ns3/timer.h"
#include "ns3/vector.h"

#include <deque>
#include <list>
#include <queue>
#include <set>
#include <utility>
#include <vector>

namespace ns3
{
class GoalHeader : public MacHeader
{
  public:
    enum GoalPacketType
    {
        REQ, // {S, F, D, T, T_data}
        REP, // {M, T', T_data}
        DATA,
        ACK
    };

    GoalHeader(/* args */);
    ~GoalHeader() override;
    static TypeId GetTypeId();

    // Setters
    void SetPktType(uint8_t _type);
    // void SetDA(AquaSimAddress _da);
    void SetPID(uint16_t _pid);
    void SetSPos(Vector _p);
    void SetFPos(Vector _p);
    void SetDPos(Vector _p);
    void SetSelfPos(Vector _p);
    void SetIntervalTime(Time _time);
    void SetDataTxTime(Time _time);

    void SetPush(bool _isPush)
    {
        isPush = _isPush;
    }

    void SetBackoffTime(Time _time)
    {
        backofftime = _time;
    }

    // Getters
    uint8_t GetPktType();
    // AquaSimAddress GetDA();
    uint16_t GetPID();
    Vector GetSPos();
    Vector GetFPos();
    Vector GetDPos();
    Vector GetSelfPos();
    Time GetIntervalTime();
    Time GetDataTxTime();

    bool GetPush()
    {
        return isPush;
    }

    Time GetBackoffTime()
    {
        return backofftime;
    }

    // inherited methods
    uint32_t GetSerializedSize() const override;
    void Serialize(Buffer::Iterator start) const override;
    uint32_t Deserialize(Buffer::Iterator start) override;
    void Print(std::ostream& os) const override;
    TypeId GetInstanceTypeId() const override;
    uint8_t hop;

  private:
    uint8_t pktType;
    uint8_t pktId;
    // AquaSimAddress m_da;	// destination address

    Vector sPos; // source position
    Vector fPos; // forward position
    Vector dPos; // destination position
    Vector mPos; // REP's replyer position

    Time intervalTime; // if REQ : T; if REP : T';
    Time dataTxTime;   // data packet transmission time
    bool isPush;       // used for ACK
    Time backofftime;  // REP backoff time
};

typedef uint8_t Retrans;
typedef std::pair<Ptr<Packet>, Retrans> DataInfo;
typedef std::pair<AquaSimAddress, Time> RecvInfo;
class AquaSimGoalN;

/**
 * \brief schedule element for node's timeline.
 */
typedef struct ScheElem
{
    Time BT;
    Time ET;

    ScheElem(Time b, Time e)
        : BT(b),
          ET(e)
    {
    }
} ScheElem, *pScheElem;

/**
 * \brief schedule queue for GOAL
 */
class TimeScheduleQueue
{
  public:
    TimeScheduleQueue(Time _gt = Seconds(0.05));
    ~TimeScheduleQueue();
    pScheElem Insert(Time b, Time e);
    pScheElem Insert(pScheElem se);
    void Remove(pScheElem se);
    void Clear();
    void Print();
    /**
     * \param begin begin time.
     * \param ts time slot.
     * \return earliest available time.
     */
    Time GetAvailableTime(const Time& begin, const Time& ts);
    /**
     * \param b begin time.
     * \param e end time.
     * \return Ture : No collision; False : time slot unavailable.
     */
    bool isAvailable(const Time& b, const Time& e);

  private:
    std::list<pScheElem> scheQue;
    Time guardTime; // guard time, used for control packets
};

class AquaSimGoalNDataSendTimer : public Timer
{
  public:
    AquaSimGoalNDataSendTimer()
    {
    }

    ~AquaSimGoalNDataSendTimer()
    {
        m_mac = 0;
        m_dataSet.clear();
    }

    AquaSimGoalNDataSendTimer(AquaSimGoalN* _mac)
        : Timer(),
          m_mac(_mac),
          m_gotRep(false)
    {
    }

    std::set<DataInfo>& DataSet()
    {
        return m_dataSet;
    }

    AquaSimAddress& RecvAddr()
    {
        return m_recv;
    }

    uint16_t& PID()
    {
        return m_pid;
    }

    Vector& NextPos()
    {
        return m_nextPos;
    }

    Time& BackoffTime()
    {
        return m_backoffTime;
    }

    Time& TxTime()
    {
        return m_txTime;
    }

    bool& GotRep()
    {
        return m_gotRep;
    }

    void SetSE(pScheElem SE)
    {
        m_SE = SE;
    }

    pScheElem SE()
    {
        return m_SE;
    }

  protected:
    friend class AquaSimGoalN;

    std::set<DataInfo> m_dataSet;
    AquaSimAddress m_recv; // <! Data receiver
    AquaSimGoalN* m_mac;
    uint16_t m_pid;     // <! Round id
    Vector m_nextPos;   // <! next receiver's postition
    Time m_backoffTime; // <! Send packets after T(backofftime)
    Time m_txTime;      // <! Packets transmission time
    bool m_gotRep;      // <! Whether req got reply.

    pScheElem m_SE;
    void expire();
};

typedef AquaSimGoalNDataSendTimer* pDataSendTimer;

class AquaSimGoalNRepSendTimer : public Timer
{
  public:
    AquaSimGoalNRepSendTimer()
    {
    }

    ~AquaSimGoalNRepSendTimer()
    {
        m_mac = 0;
        m_rep = 0;
    }

    AquaSimGoalNRepSendTimer(AquaSimGoalN* _mac)
        : Timer(),
          m_mac(_mac)
    {
    }

    Ptr<Packet>& RepPkt()
    {
        return m_rep;
    }

    uint16_t& PID()
    {
        return m_pid;
    }

  protected:
    friend class AquaSimGoalN;

    Ptr<Packet> m_rep;
    uint16_t m_pid;
    AquaSimGoalN* m_mac;
    void expire();
};

typedef AquaSimGoalNRepSendTimer* pRepSendTimer;

class AquaSimGoalNAckSendTimer : public Timer
{
  public:
    AquaSimGoalNAckSendTimer()
    {
    }

    ~AquaSimGoalNAckSendTimer()
    {
        m_mac = 0;
        m_ackSet.clear();
    }

    AquaSimGoalNAckSendTimer(AquaSimGoalN* _mac)
        : Timer(),
          m_mac(_mac)
    {
    }

    std::set<uint16_t>& AckSet()
    {
        return m_ackSet;
    }

    AquaSimAddress& DA()
    {
        return destAdd;
    }

  protected:
    friend class AquaSimGoalN;
    std::set<uint16_t> m_ackSet;
    AquaSimGoalN* m_mac;
    AquaSimAddress destAdd;
    void expire();
};

typedef AquaSimGoalNAckSendTimer* pAckSendTimer;

class AquaSimGoalNAckTimeoutTimer : public Timer
{
  public:
    AquaSimGoalNAckTimeoutTimer()
    {
    }

    ~AquaSimGoalNAckTimeoutTimer()
    {
        m_mac = 0;
        for (auto it = m_pktSet.begin(); it != m_pktSet.end(); it++)
        {
            it->second.first = 0;
        }
    }

    AquaSimGoalNAckTimeoutTimer(AquaSimGoalN* _mac)
        : Timer(),
          m_mac(_mac)
    {
    }

    std::map<uint16_t, DataInfo>& PktSet()
    {
        return m_pktSet;
    }

  protected:
    friend class AquaSimGoalN;

    AquaSimGoalN* m_mac;
    std::map<uint16_t, DataInfo> m_pktSet;
    void expire();
};

typedef AquaSimGoalNAckTimeoutTimer* pAckTimeoutTimer;

/**
 * \brief Geo-rOuting Aware MAC protocoL (GOAL)
 */
class SelfAdaptationScheme;

class AquaSimGoalN : public AquaSimMac
{
  public:
    AquaSimGoalN();
    ~AquaSimGoalN() override;
    static TypeId GetTypeId();
    int64_t AssignStreams(int64_t stream) override;

    bool RecvProcess(Ptr<Packet> pkt) override;
    bool TxProcess(Ptr<Packet> pkt) override;
    static uint16_t calPID(AquaSimAddress addr, uint8_t& id);
    static bool DuplicatedExam(Vector sender, Vector dest, Vector thispos);

    uint8_t version;
    double priority;
    double width;
    // static double Dist(Vector Pos1, Vector Pos2);
  protected:
    void Init();
    Ptr<Packet> MakeReqPkt(std::set<DataInfo> dataSet, Time txTime);
    Ptr<Packet> MakeRepPkt(Ptr<Packet> req, Time backoffTime);
    Ptr<Packet> MakeAckPkt(std::set<uint16_t> ackSet,
                           AquaSimAddress dst,
                           bool isPush = false,
                           uint16_t id = 0);

    void ProcessReq(Ptr<Packet> pkt);
    void ProcessRep(Ptr<Packet> pkt);
    void ProcessData(Ptr<Packet> pkt);
    void ProcessAck(Ptr<Packet> pkt);
    void ProcessPushAck(Ptr<Packet> pkt);
    void ProcessOtherRep(Ptr<Packet> pkt);

    void ProcessDataSendTimer(pDataSendTimer timer);
    void ProcessRepSendTimer(pRepSendTimer timer);
    void ProcessAckSendTimer(pAckSendTimer timer);
    void ProcessAckTimeout(pAckTimeoutTimer timer);

    void NextRound();
    void Add2PktQue(DataInfo datainfo, bool isFront = false);
    void SendPkt(Ptr<Packet> pkt);
    void SendDataPkts(std::set<DataInfo> dataSet, AquaSimAddress recver);

    Vector FindPos(AquaSimAddress addr);

    enum
    {
        PASSIVE,
        INROUND
    } GOAL_Status;

  protected:
    friend class AquaSimGoalNDataSendTimer;
    friend class AquaSimGoalNRepSendTimer;
    friend class AquaSimGoalNAckSendTimer;
    friend class AquaSimGoalNAckTimeoutTimer;
    friend class SelfAdaptationScheme;
    void initNodePos();

  private:
    std::set<pDataSendTimer> m_dataSendTimerSet;
    std::set<pRepSendTimer> m_repSendTimerSet;
    std::set<pAckTimeoutTimer> m_ackTimeoutTimerSet;
    AquaSimGoalNAckSendTimer m_sinkAckSendTimer;

    // Packet received list
    std::map<uint16_t, RecvInfo> m_recvedInfo;
    // Packet sending queue
    std::map<AquaSimAddress, std::deque<DataInfo>> m_pktQue;
    uint8_t m_sendingSinkSeq;
    // node position table
    std::map<AquaSimAddress, Vector> m_posTable;
    std::map<int, Vector> nodePos;
    TimeScheduleQueue m_TSQ;

    static uint8_t m_reqSeq;
    uint8_t m_pktId;
    uint8_t m_modeId;
    uint8_t m_maxBurst;
    uint8_t m_maxRetrans;

    Time m_pktInterval;
    Time m_maxBackoff;    //<! Max time waiting for the rep
    Time m_maxDelay;      //<! Max propagation delay between two one-hop neighbor
    Time m_guardTime;     //<! To tolerate the mobility and inaccuracy of position information
    Time m_roundMaxWait;  //<! Maximum waiting time for next round to start
    Time m_recvInfoAlive; //<! Received data information alive time, clear outdated information

    double m_propSpeed; //<! acoustic propogation speed

    SelfAdaptationScheme* m_selfAdaptation;
};

class SelfAdaptationScheme : public Object
{
  public:
    SelfAdaptationScheme()
    {
    }

    SelfAdaptationScheme(AquaSimGoalN* mac)
        : m_mac(mac)
    {
    }

    ~SelfAdaptationScheme() override;
    static TypeId GetTypeId();
    virtual Time GetSchemeMaxDelay() = 0;
    virtual Time GetBackoffTime(Ptr<Packet> reqPkt) = 0;
    virtual Time GetEarliestSendDataTime(Time begin) = 0;
    virtual bool isBetterReplyer(Vector oldPos, Vector newPos, Vector srcPos, Vector destPos) = 0;

  protected:
    Vector GetThisNodePos();
    double GetTransRange();
    double GetPropSpeed();
    Time GetMaxBackoffTime();
    friend class AquaSimGoalN;
    AquaSimGoalN* m_mac;
};

class VBFScheme : public SelfAdaptationScheme
{
  public:
    VBFScheme();
    VBFScheme(AquaSimGoalN* mac);
    ~VBFScheme() override;
    static TypeId GetTypeId();
    Time GetSchemeMaxDelay() override;
    Time GetBackoffTime(Ptr<Packet> reqPkt) override;
    Time GetEarliestSendDataTime(Time begin) override;
    bool isBetterReplyer(Vector oldPos, Vector newPos, Vector srcPos, Vector destPos) override;

  protected:
    friend class AquaSimNGoal;
    double GetPipeWidth();

  private:
    Time GetBackoffTime(Vector sender, Vector sink, Vector thisNode);
    Time GetBackoffTime(Vector source, Vector sender, Vector sink, Vector thisNode, uint8_t hop);
    Time m_VBF_MaxDelay;
    Ptr<UniformRandomVariable> m_rand;
};

} // namespace ns3

#endif
