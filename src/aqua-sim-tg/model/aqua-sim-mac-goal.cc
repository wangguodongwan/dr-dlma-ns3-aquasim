#include "aqua-sim-mac-goal.h"

#include "aqua-sim-header-routing.h"
#include "aqua-sim-trailer.h"

#include "ns3/log.h"
#include "ns3/packet.h"

#include <math.h>

namespace ns3
{
NS_LOG_COMPONENT_DEFINE("AquaSimGoalN");
NS_OBJECT_ENSURE_REGISTERED(AquaSimGoalN);

GoalHeader::GoalHeader()
{
}

GoalHeader::~GoalHeader()
{
}

TypeId
GoalHeader::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::GoalHeader").SetParent<MacHeader>().AddConstructor<GoalHeader>();
    return tid;
}

void
GoalHeader::SetPktType(uint8_t _type)
{
    pktType = _type;
}

// void
// GoalHeader::SetDA(AquaSimAddress _da)
// {
//     m_da = _da;
// }
void
GoalHeader::SetPID(uint16_t _pid)
{
    pktId = _pid;
}

void
GoalHeader::SetSPos(Vector _p)
{
    sPos = _p;
}

void
GoalHeader::SetFPos(Vector _p)
{
    fPos = _p;
}

void
GoalHeader::SetDPos(Vector _p)
{
    dPos = _p;
}

void
GoalHeader::SetSelfPos(Vector _p)
{
    mPos = _p;
}

void
GoalHeader::SetIntervalTime(Time _time)
{
    intervalTime = _time;
}

void
GoalHeader::SetDataTxTime(Time _time)
{
    dataTxTime = _time;
}

uint8_t
GoalHeader::GetPktType()
{
    return pktType;
}

// AquaSimAddress
// GoalHeader::GetDA()
// {
//     return m_da;
// }
uint16_t
GoalHeader::GetPID()
{
    return pktId;
}

Vector
GoalHeader::GetSPos()
{
    return sPos;
}

Vector
GoalHeader::GetFPos()
{
    return fPos;
}

Vector
GoalHeader::GetDPos()
{
    return dPos;
}

Vector
GoalHeader::GetSelfPos()
{
    return mPos;
}

Time
GoalHeader::GetIntervalTime()
{
    return intervalTime;
}

Time
GoalHeader::GetDataTxTime()
{
    return dataTxTime;
}

uint32_t
GoalHeader::GetSerializedSize() const
{
    uint32_t dynamicSpace = 0;
    uint32_t staticSpace = 1 + 2 + MacHeader::GetSerializedSize();
    switch (pktType)
    {
    case (GoalHeader::REQ):
        dynamicSpace = 12 * 3 + 4 + 4 + 1;
        break;
    case (GoalHeader::REP):
        dynamicSpace = 12 + 4 + 4;
        break;
    case (GoalHeader::ACK):
        dynamicSpace = 1;
        break;
    case (GoalHeader::DATA):
        dynamicSpace = 12;
        break;
    default:
        break;
    }
    return staticSpace + dynamicSpace;
}

void
GoalHeader::Serialize(Buffer::Iterator start) const
{
    MacHeader::Serialize(start);
    start.Next(MacHeader::GetSerializedSize());

    start.WriteU8(pktType);
    start.WriteU16(pktId);
    switch (pktType)
    {
    case (GoalHeader::REQ):
        start.WriteU32((uint32_t)(sPos.x * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(sPos.y * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(sPos.z * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(fPos.x * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(fPos.y * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(fPos.z * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(dPos.x * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(dPos.y * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(dPos.z * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(intervalTime.GetSeconds() * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(dataTxTime.GetSeconds() * 1000.0 + 0.5));
        start.WriteU8(hop);
        break;
    case (GoalHeader::REP):
        start.WriteU32((uint32_t)(mPos.x * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(mPos.y * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(mPos.z * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(intervalTime.GetSeconds() * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(dataTxTime.GetSeconds() * 1000.0 + 0.5));
        break;
    case (GoalHeader::ACK):
        start.WriteU8(isPush);
        break;
    case (GoalHeader::DATA):
        start.WriteU32((uint32_t)(dPos.x * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(dPos.y * 1000.0 + 0.5));
        start.WriteU32((uint32_t)(dPos.z * 1000.0 + 0.5));
        break;
    default:
        break;
    }
}

uint32_t
GoalHeader::Deserialize(Buffer::Iterator start)
{
    MacHeader::Deserialize(start);
    start.Next(MacHeader::GetSerializedSize());

    Buffer::Iterator i = start;
    pktType = i.ReadU8();
    pktId = i.ReadU16();
    switch (pktType)
    {
    case (GoalHeader::REQ):
        sPos.x = ((double)i.ReadU32()) / 1000.0;
        sPos.y = ((double)i.ReadU32()) / 1000.0;
        sPos.z = ((double)i.ReadU32()) / 1000.0;
        fPos.x = ((double)i.ReadU32()) / 1000.0;
        fPos.y = ((double)i.ReadU32()) / 1000.0;
        fPos.z = ((double)i.ReadU32()) / 1000.0;
        dPos.x = ((double)i.ReadU32()) / 1000.0;
        dPos.y = ((double)i.ReadU32()) / 1000.0;
        dPos.z = ((double)i.ReadU32()) / 1000.0;
        intervalTime = Seconds(((double)i.ReadU32()) / 1000.0);
        dataTxTime = Seconds(((double)i.ReadU32()) / 1000.0);
        hop = i.ReadU8();
        break;
    case (GoalHeader::REP):
        mPos.x = ((double)i.ReadU32()) / 1000.0;
        mPos.y = ((double)i.ReadU32()) / 1000.0;
        mPos.z = ((double)i.ReadU32()) / 1000.0;
        intervalTime = Seconds(((double)i.ReadU32()) / 1000.0);
        dataTxTime = Seconds(((double)i.ReadU32()) / 1000.0);
        break;
    case (GoalHeader::ACK):
        isPush = i.ReadU8();
        break;
    case (GoalHeader::DATA):
        dPos.x = ((double)i.ReadU32()) / 1000.0;
        dPos.y = ((double)i.ReadU32()) / 1000.0;
        dPos.z = ((double)i.ReadU32()) / 1000.0;
        break;
    default:
        break;
    }
    return GetSerializedSize();
}

void
GoalHeader::Print(std::ostream& os) const
{
    switch (pktType)
    {
    case (GoalHeader::REQ):
        os << "REQ -- ";
        MacHeader::Print(os);
        os << "source position " << sPos << " . ";
        os << "forward position " << fPos << " . ";
        os << "destination position " << dPos << " . ";
        os << "T " << intervalTime.As(Time::S) << "s, ";
        os << "T2 " << dataTxTime.As(Time::S) << "s. ";
        break;
    case (GoalHeader::REP):
        os << "REP -- ";
        MacHeader::Print(os);
        os << "self position " << mPos << " . ";
        os << "T' " << intervalTime.As(Time::S) << "s, ";
        os << "T2 " << dataTxTime.As(Time::S) << "s. ";
        break;
    case (GoalHeader::ACK):
        os << "ACK -- ";
        MacHeader::Print(os);
        [[fallthrough]];
    case (GoalHeader::DATA):
        os << "DATA -- ";
        MacHeader::Print(os);
        break;
    default:
        break;
    }
    os << "\n";
}

TypeId
GoalHeader::GetInstanceTypeId() const
{
    return GetTypeId();
}

void
AquaSimGoalNDataSendTimer::expire()
{
    m_mac->ProcessDataSendTimer(this);
}

void
AquaSimGoalNRepSendTimer::expire()
{
    m_mac->ProcessRepSendTimer(this);
}

void
AquaSimGoalNAckSendTimer::expire()
{
    m_mac->ProcessAckSendTimer(this);
}

void
AquaSimGoalNAckTimeoutTimer::expire()
{
    m_mac->ProcessAckTimeout(this);
}

uint8_t AquaSimGoalN::m_reqSeq = 0;

TimeScheduleQueue::TimeScheduleQueue(Time _gt)
{
    guardTime = _gt;
}

TimeScheduleQueue::~TimeScheduleQueue()
{
    for (pScheElem it : scheQue)
    {
        delete it;
        it = 0;
    }
    scheQue.clear();
}

pScheElem
TimeScheduleQueue::Insert(Time b, Time e)
{
    return Insert(new ScheElem(b, e));
}

pScheElem
TimeScheduleQueue::Insert(pScheElem se)
{
    std::list<pScheElem>::iterator it = scheQue.begin();
    while (it != scheQue.end() && se->BT > (*it)->BT)
    {
        it++;
    }
    se->ET += guardTime;
    scheQue.insert(it, se);
    return se;
}

void
TimeScheduleQueue::Remove(pScheElem se)
{
    scheQue.remove(se);
    delete se;
}

void
TimeScheduleQueue::Clear()
{
    pScheElem se;
    // BUG: 这里的range遍历感觉会UB啊
    for (std::size_t i = 0; i < scheQue.size(); ++i)
    {
        se = scheQue.front();
        scheQue.pop_front();
        if (se->ET < Simulator::Now())
        {
            delete se;
        }
        else
        {
            scheQue.emplace_back(se);
        }
    }
}

void
TimeScheduleQueue::Print()
{
    // TODO
}

Time
TimeScheduleQueue::GetAvailableTime(const Time& begin, const Time& ts)
{
    Clear();
    Time lowerTime = begin, upperTime = Seconds(0);
    // find earliest suitable time
    for (auto it = scheQue.begin(); it != scheQue.end(); it++)
    {
        if ((*it)->BT - lowerTime > ts)
        {
            break;
        }
        else
        {
            lowerTime = Max(lowerTime, (*it)->ET);
        }
    }
    return lowerTime;
}

bool
TimeScheduleQueue::isAvailable(const Time& b, const Time& e)
{
    Clear();
    if (scheQue.empty())
    {
        return true;
    }

    for (auto it = scheQue.begin(); it != scheQue.end(); it++)
    {
        if ((b < (*it)->BT && (e + guardTime) > (*it)->BT) || (b < (*it)->ET && e > (*it)->ET))

        {
            std::cout << "-------------------schedule is not available -------------------"
                      << std::endl;
            return false;
        }
    }
    return true;
}

AquaSimGoalN::AquaSimGoalN()
    : m_sinkAckSendTimer(this),
      m_TSQ(Seconds(0.1))
{
    NS_LOG_FUNCTION(this);
    GOAL_Status = PASSIVE;
    m_sendingSinkSeq = 0;
    m_pktId = 0;
    m_modeId = 1;
    m_maxBurst = 1;
    m_maxRetrans = 3;
    m_pktInterval = Seconds(0.1);
    m_guardTime = Seconds(0.1);
    m_roundMaxWait = Seconds(2.0);
    m_recvInfoAlive = Seconds(200.0);
    m_propSpeed = 1500.0;

    Simulator::ScheduleNow(&AquaSimGoalN::Init, this);
    Simulator::Schedule(Seconds(0.1), &AquaSimGoalN::initNodePos, this);
}

void
AquaSimGoalN::initNodePos()
{
    std::string cfgFile = "nodepos.cfg";
    std::ifstream infile(cfgFile, std::ios::in);
    uint16_t nodeId;
    double x, y, z;
    while (infile >> nodeId)
    {
        infile >> x >> y >> z;
        nodePos[nodeId] = Vector(x, y, z);
        NS_LOG_INFO("GOAL-node " << nodeId << " pos is " << nodePos[nodeId]);
    }
}

AquaSimGoalN::~AquaSimGoalN()
{
}

TypeId
AquaSimGoalN::GetTypeId()
{
    static TypeId tid = TypeId("ns3::AquaSimGoalN")
                            .SetParent<AquaSimMac>()
                            .AddConstructor<AquaSimGoalN>()
                            .AddAttribute("version",
                                          "version.",
                                          UintegerValue(0),
                                          MakeUintegerAccessor(&AquaSimGoalN::version),
                                          MakeUintegerChecker<uint8_t>())
                            .AddAttribute("width",
                                          "width.",
                                          DoubleValue(2000),
                                          MakeDoubleAccessor(&AquaSimGoalN::width),
                                          MakeDoubleChecker<double>())
                            .AddAttribute("priority",
                                          "priority.",
                                          DoubleValue(1.2),
                                          MakeDoubleAccessor(&AquaSimGoalN::priority),
                                          MakeDoubleChecker<double>());
    return tid;
}

int64_t
AquaSimGoalN::AssignStreams(int64_t stream)
{
    NS_LOG_FUNCTION(this << stream);

    return 0;
}

bool
AquaSimGoalN::RecvProcess(Ptr<Packet> pkt)
{
    // NS_LOG_FUNCTION(this << m_device->GetAddress());

    AquaSimTrailer ast;
    GoalHeader gh;
    pkt->PeekHeader(gh);
    pkt->PeekTrailer(ast);

    AquaSimAddress recver = gh.GetDA();
    AquaSimAddress myAddr = AquaSimAddress::ConvertFrom(m_device->GetAddress());

    if (recver == AquaSimAddress::GetBroadcast() || recver == myAddr)
    {
        switch (gh.GetPktType())
        {
        case (GoalHeader::REQ):
            // REQ is broadcasted, it is also implicate-ack
            ProcessReq(pkt);
            break;
        case (GoalHeader::REP):
            ProcessRep(pkt);
            break;
        case (GoalHeader::DATA):
            if (recver == myAddr)
            {
                ProcessData(pkt);
            }
            break;
        case (GoalHeader::ACK):
            if (recver == myAddr)
            {
                if (gh.GetPush())
                {
                    ProcessPushAck(pkt);
                }
                else
                {
                    ProcessAck(pkt);
                }
            }
            break;
        default:
            NS_LOG_WARN("An unrecognized packet was received.");
            pkt = 0;
            return false;
        }
    }
    else if (gh.GetPktType() == GoalHeader::REP)
    {
        // based on other's ack,
        // reserve timeslot to avoid recv-recv collision
        ProcessOtherRep(pkt);
    }
    else
    {
        // packet to other nodes and is not REP
        pkt = 0;
    }
    return true;
}

bool
AquaSimGoalN::TxProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this << m_device->GetAddress() << Simulator::Now().As(Time::S));
    // std::cout << pkt->GetSize() << "\n";

    AquaSimTrailer ast;
    GoalHeader gh;
    RoutingHeader routeH;
    pkt->PeekTrailer(ast);
    pkt->PeekHeader(routeH);

    // ast.SetDstPos(Vector(5000, 5000, 50));

    gh.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    gh.SetDA(ast.GetNextHop());
    gh.SetDPos(nodePos[routeH.GetDA().GetAsInt()]);
    gh.SetPktType(GoalHeader::DATA);
    gh.SetPID(AquaSimGoalN::calPID(AquaSimAddress::ConvertFrom(m_device->GetAddress()), m_pktId));

    // update sink position in posTable
    m_posTable[ast.GetDAddr()] = nodePos[routeH.GetDA().GetAsInt()];
    pkt->AddHeader(gh);
    int retrans_t = 0;
    Add2PktQue(std::make_pair(pkt, retrans_t));

    return true;
}

uint16_t
AquaSimGoalN::calPID(AquaSimAddress addr, uint8_t& id)
{
    return (addr.GetAsInt() << 8) | (uint16_t)(++id);
}

bool
AquaSimGoalN::DuplicatedExam(Vector sender, Vector dest, Vector thispos)
{
    Vector v1 = dest - sender;
    //   Vector v2 = thispos - sender;
    Vector v2 = dest - thispos;
    /* double len_v1 = std::sqrt(v1.x * v1.x + v1.y * v1.y + v1.z * v1.z);
     double len_v2 = std::sqrt(v2.x * v2.x + v2.y * v2.y + v2.z * v2.z);
     if (v1.x / len_v1 + v2.x / len_v2 <= 10e-5 &&
         v1.y / len_v1 + v2.y / len_v2 <= 10e-5)
     {
         return false;
     }
     double theta = (v1.x * v2.x + v1.y * v2.y + v1.z * v2.z) / (len_v1 * len_v2);
     return theta >= 0;*/ //guo
    double len_v1 = std::sqrt(v1.x * v1.x + v1.y * v1.y + v1.z * v1.z);
    double len_v2 = std::sqrt(v2.x * v2.x + v2.y * v2.y + v2.z * v2.z);
    if (len_v1 < len_v2)
    {
        return false;
    }
    return true;
}

Ptr<Packet>
AquaSimGoalN::MakeReqPkt(std::set<DataInfo> dataSet, Time txTime)
{
    NS_LOG_FUNCTION(this);
    Ptr<Packet> dataPkt = (dataSet.begin())->first;
    AquaSimTrailer ast;
    dataPkt->PeekTrailer(ast);

    GoalHeader dataH;
    dataH.SetPktType(GoalHeader::DATA);
    dataPkt->RemoveHeader(dataH);
    RoutingHeader rth;
    dataPkt->PeekHeader(rth);
    dataPkt->AddHeader(dataH);

    AquaSimAddress src = ast.GetSAddr();
    AquaSimAddress dst = ast.GetDAddr();
    AquaSimAddress fwd = AquaSimAddress::ConvertFrom(m_device->GetAddress());
    Vector f_pos = m_device->GetNode()->GetObject<MobilityModel>()->GetPosition();
    Vector s_pos = nodePos[src.GetAsInt()]; // src == fwd ? f_pos : FindPos(src);
    Vector d_pos = nodePos[dst.GetAsInt()]; // FindPos(dst);

    GoalHeader gh;
    gh.SetSA(fwd);
    gh.SetDA(AquaSimAddress::GetBroadcast());
    gh.SetPktType(GoalHeader::REQ);
    gh.SetPID(++m_reqSeq);
    gh.SetSPos(s_pos);
    gh.SetFPos(f_pos);
    gh.SetDPos(d_pos);
    gh.SetIntervalTime(Seconds(0)); // set after data packet processing
    gh.SetDataTxTime(txTime);
    gh.hop = rth.GetNumForwards() + 1;

    // Add the ID of each data packet
    uint32_t size = sizeof(uint8_t) + sizeof(uint16_t) * dataSet.size();
    uint8_t* data = new uint8_t[size];
    *data = (uint8_t)(dataSet.size());
    data += sizeof(uint8_t);
    // std::cout << "ReqSeq " << (uint16_t)m_reqSeq << " dataid: ";
    GoalHeader data_gh;
    for (auto it = dataSet.begin(); it != dataSet.end(); it++)
    {
        (*it).first->PeekHeader(data_gh);
        *((uint16_t*)data) = data_gh.GetPID();
        // std::cout << *((uint16_t *)data);
        data += sizeof(uint16_t);
    }
    // std::cout << "\n";

    Ptr<Packet> pkt = Create<Packet>(data - size, size);
    pkt->AddHeader(gh);
    pkt->AddTrailer(ast);

    return pkt;
}

Ptr<Packet>
AquaSimGoalN::MakeRepPkt(Ptr<Packet> req, Time backoffTime)
{
    NS_LOG_FUNCTION(this);

    Ptr<Packet> pkt = Create<Packet>();
    AquaSimTrailer ast;
    GoalHeader req_gh;
    req->PeekTrailer(ast);
    req->PeekHeader(req_gh);

    GoalHeader gh;
    gh.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    gh.SetDA(req_gh.GetSA());
    gh.SetPktType(GoalHeader::REP);
    gh.SetPID(req_gh.GetPID());
    gh.SetSelfPos(m_device->GetNode()->GetObject<MobilityModel>()->GetPosition());
    gh.SetIntervalTime(Seconds(0));
    gh.SetDataTxTime(req_gh.GetDataTxTime());

    pkt->AddHeader(gh);
    pkt->AddTrailer(ast);
    return pkt;
}

Ptr<Packet>
AquaSimGoalN::MakeAckPkt(std::set<uint16_t> ackSet, AquaSimAddress dst, bool isPush, uint16_t id)
{
    NS_LOG_FUNCTION(this);
    Ptr<Packet> pkt = Create<Packet>();
    AquaSimTrailer ast;
    GoalHeader gh;

    gh.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    gh.SetDA(dst);
    gh.SetPktType(GoalHeader::ACK);
    gh.SetPID(id);
    gh.SetPush(isPush);
    ast.SetSAddr(gh.GetSA());
    ast.SetDAddr(gh.GetDA());
    ast.SetNextHop(gh.GetDA());
    ast.SetModeId(m_modeId);

    uint32_t size = sizeof(uint8_t) + ackSet.size() * sizeof(uint16_t);
    uint8_t* data = new uint8_t[size];

    *data = (uint8_t)ackSet.size();
    data += sizeof(uint8_t);

    for (auto it = ackSet.begin(); it != ackSet.end(); it++)
    {
        *((uint16_t*)data) = *it;
        data += sizeof(uint16_t);
    }
    data -= size;

    Ptr<Packet> temp = Create<Packet>(data, size);
    pkt->AddAtEnd(temp);
    pkt->AddHeader(gh);
    pkt->AddTrailer(ast);
    return pkt;
}

void
AquaSimGoalN::ProcessReq(Ptr<Packet> pkt)
{ // request or ACK
    NS_LOG_FUNCTION(this << m_device->GetAddress() << Simulator::Now().As(Time::S));

    std::set<uint16_t> duplicatedPktSet;
    std::set<uint16_t> availablePktSet;
    // std::set<uint16_t> implicitPktSet;

    AquaSimTrailer ast;
    GoalHeader gh;
    pkt->RemoveTrailer(ast);
    pkt->RemoveHeader(gh);
    uint16_t PID;
    uint32_t size = pkt->GetSize();
    uint8_t* data = new uint8_t[size];
    pkt->CopyData(data, size);
    pkt->AddTrailer(ast);
    pkt->AddHeader(gh);
    pkt->PeekTrailer(ast);
    pkt->PeekHeader(gh);

    Vector sender = gh.GetFPos();
    Vector dest = gh.GetDPos();
    Vector thispos = m_device->GetNode()->GetObject<MobilityModel>()->GetPosition();
    bool isSendingDirection = DuplicatedExam(sender, dest, thispos);

    if (isSendingDirection)
    {
        NS_LOG_DEBUG(Simulator::Now().GetSeconds()
                     << "s " << m_device->GetAddress() << " get REQ from " << gh.GetSA());
    }
    else
    {
        NS_LOG_DEBUG(Simulator::Now().GetSeconds()
                     << "s " << m_device->GetAddress() << " get REQ from " << gh.GetSA()
                     << " and drop it.");
    }
    NS_LOG_DEBUG(Simulator::Now().GetSeconds()
                 << "s " << m_device->GetAddress() << " get REQ from " << gh.GetSA());
    // Set the position of a known node
    m_posTable[gh.GetSA()] = gh.GetFPos();
    m_posTable[ast.GetDAddr()] = gh.GetDPos();
    m_posTable[ast.GetSAddr()] = gh.GetSPos();

    uint8_t pktNum = *data;
    data += sizeof(uint8_t);
    for (int i = 0; i < pktNum; i++)
    {
        PID = *((uint16_t*)data);
        if (m_recvedInfo.count(PID) != 0)
        {
            duplicatedPktSet.insert(PID);
        }
        availablePktSet.insert(PID);
        data += sizeof(uint16_t);
    }

    // 检测是否为隐式确认
    bool isImplicit = false;
    // std::cout << "avaliablepktset size " << availablePktSet.size() << "\n";
    for (auto it = availablePktSet.begin(); it != availablePktSet.end(); it++)
    {
        PID = *it;
        auto pos = m_ackTimeoutTimerSet.begin();
        // 查找等待确认的数据包并删除.
        while (pos != m_ackTimeoutTimerSet.end())
        {
            pAckTimeoutTimer ackTimeoutTimer = *pos;
            if (ackTimeoutTimer->PktSet().count(PID) != 0)
            {
                NS_LOG_DEBUG(Simulator::Now().GetSeconds()
                             << "s " << m_device->GetAddress() << " get id " << PID
                             << "'s implicit ACK.");
                ackTimeoutTimer->PktSet().operator[](PID).first = 0; // pkt = 0.
                ackTimeoutTimer->PktSet().erase(PID);
                isImplicit = true;
                if (duplicatedPktSet.count(PID) > 0)
                {
                    duplicatedPktSet.erase(PID);
                }
            }
            pos++;
        }
    }

    // 如果DuplicatedPktSet不为空，说明此轮收到了重复的发包请求
    // 所以要显示回传ACK来让节点取消相应的数据包
    if (isSendingDirection && !duplicatedPktSet.empty())
    {
        Ptr<Packet> ack = MakeAckPkt(duplicatedPktSet, gh.GetSA(), true, gh.GetPID());
        Time ackTxTime = GetTxTime(ack->GetSize(), m_modeId);
        Time ackSendTime = m_TSQ.GetAvailableTime(Simulator::Now(), ackTxTime);
        m_TSQ.Insert(ackSendTime, ackSendTime + ackTxTime);
        Simulator::Schedule(ackSendTime - Simulator::Now(), &AquaSimGoalN::SendPkt, this, ack);
        NS_LOG_DEBUG(m_device->GetAddress()
                     << " find Duplicated packet from " << gh.GetSA() << "'s REQ");
    }
    if (duplicatedPktSet.size() == pktNum)
    {
        return;
    }

    // empty useless ackTimeoutTimer
    for (auto pos = m_ackTimeoutTimerSet.begin(); pos != m_ackTimeoutTimerSet.end();)
    {
        pAckTimeoutTimer ackTimeoutTimer = *pos;
        if (ackTimeoutTimer->PktSet().empty())
        {
            if (ackTimeoutTimer->IsRunning())
            {
                ackTimeoutTimer->Cancel();
            }
            m_ackTimeoutTimerSet.erase(pos);
            pos = m_ackTimeoutTimerSet.begin();
            delete ackTimeoutTimer;
            // The round is over.
            GOAL_Status = PASSIVE;
        }
        else
        {
            pos++;
        }
    }

    NextRound();

    // backoff and set REP sending time
    Time dataBegin =
        Simulator::Now() + gh.GetIntervalTime() - GetTxTime(pkt->GetSize(), ast.GetModeId());
    Time dataEnd = dataBegin + gh.GetDataTxTime();

    if (!isImplicit && m_TSQ.isAvailable(dataBegin, dataEnd))
    {
        Time backoffTime = m_selfAdaptation->GetBackoffTime(pkt);
        if (backoffTime > Seconds(0.1) && isSendingDirection)
        //   if (backoffTime > Seconds(0.1) )////guo
        {
            Ptr<Packet> rep = MakeRepPkt(pkt, backoffTime);
            Time repTxTime = GetTxTime(rep->GetSize(), m_modeId);
            Time repSendTime = m_TSQ.GetAvailableTime(Simulator::Now() + backoffTime,
                                                      repTxTime); // Whether need jitter

            // Rep sending does not allow backtracking
            if ((repSendTime - Simulator::Now() - backoffTime) < Seconds(0.05))
            {
                GoalHeader rep_gh;
                rep->RemoveHeader(rep_gh);
                rep_gh.SetIntervalTime(dataBegin - repSendTime);
                rep->AddHeader(rep_gh);
                rep->PeekHeader(rep_gh);

                m_TSQ.Insert(repSendTime, repSendTime + repTxTime);
                pRepSendTimer repSendTimer = new AquaSimGoalNRepSendTimer(this);
                repSendTimer->PID() = rep_gh.GetPID();
                repSendTimer->RepPkt() = rep->Copy();
                repSendTimer->SetFunction(&ns3::AquaSimGoalNRepSendTimer::expire, repSendTimer);
                repSendTimer->Schedule(repSendTime - Simulator::Now());
                m_repSendTimerSet.insert(repSendTimer);

                NS_LOG_DEBUG(m_device->GetAddress() << "will send REP " << rep_gh.GetPID() << " at "
                                                    << repSendTime.GetSeconds());
                NS_LOG_INFO("Position is "
                            << m_device->GetNode()->GetObject<MobilityModel>()->GetPosition()
                            << " . Backoff time is " << backoffTime.As(Time::S));
            }
        }
    }
    else
    {
        std::cout << "%%%%%%%%%%%%" << m_device->GetAddress()
                  << "receives REQ but does no send REP%%%%%%%%%%" << std::endl;
    }
    // reserve time slot for receiving data packet
    // avoid recv-recv collision at this node
    m_TSQ.Insert(Simulator::Now() + gh.GetIntervalTime(),
                 Simulator::Now() + gh.GetIntervalTime() + gh.GetDataTxTime());
}

void
AquaSimGoalN::ProcessRep(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this << m_device->GetAddress());

    AquaSimTrailer ast;
    GoalHeader rep_gh;
    pkt->PeekTrailer(ast);
    pkt->PeekHeader(rep_gh);
    NS_LOG_INFO(Simulator::Now().GetSeconds() << "s " << m_device->GetAddress()
                                              << " received REP from " << rep_gh.GetSA() << ".");

    // REQ sender set receiver address
    for (auto it = m_dataSendTimerSet.begin(); it != m_dataSendTimerSet.end(); it++)
    {
        NS_LOG_INFO("datasetid:" << (*it)->PID() << "and rep_id:" << rep_gh.GetPID());
        if ((*it)->PID() == rep_gh.GetPID())
        {
            if ((*it)->GotRep() == false)
            {
                (*it)->RecvAddr() = rep_gh.GetSA();
                (*it)->NextPos() = rep_gh.GetSelfPos();
                (*it)->GotRep() = true;
                (*it)->BackoffTime() = rep_gh.GetBackoffTime();
            }
            else
            {
                // choose better node as next hop
                if (rep_gh.GetBackoffTime() < (*it)->BackoffTime())
                {
                    // modify the next hop
                    (*it)->NextPos() = rep_gh.GetSelfPos();
                    (*it)->RecvAddr() = rep_gh.GetSA();
                    (*it)->BackoffTime() = rep_gh.GetBackoffTime();
                }
            }
            break;
        }
    }
}

void
AquaSimGoalN::ProcessData(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this);
    AquaSimTrailer ast;
    GoalHeader gh;
    pkt->PeekTrailer(ast);
    pkt->PeekHeader(gh);

    AquaSimAddress dst = ast.GetDAddr();
    m_posTable[dst] = gh.GetDPos();

    // Drop duplicated packet
    if (m_recvedInfo.count(gh.GetPID()) != 0)
    {
        return;
    }

    NS_LOG_DEBUG(Simulator::Now().GetSeconds()
                 << "s " << m_device->GetAddress() << "("
                 << m_device->GetNode()->GetObject<MobilityModel>()->GetPosition()
                 << ")received DATA "
                 << "with pid " << gh.GetPID() << ".");
    NS_LOG_DEBUG(dst << " is " << gh.GetDPos());

    // Purify received outdated info.
    std::map<int, RecvInfo> tmp(m_recvedInfo.begin(), m_recvedInfo.end());
    m_recvedInfo.clear();
    for (auto pos = tmp.begin(); pos != tmp.end(); pos++)
    {
        if (pos->second.second > Simulator::Now() - m_recvInfoAlive)
        {
            m_recvedInfo.insert(*pos);
        }
    }
    tmp.clear();
    // Register to receive information.
    m_recvedInfo[gh.GetPID()].first = gh.GetSA();
    m_recvedInfo[gh.GetPID()].second = Simulator::Now();

    if (ast.GetDAddr() == m_device->GetAddress())
    {
        // Ack this data packet if this node is the destination
        if (m_sinkAckSendTimer.IsRunning())
        {
            m_sinkAckSendTimer.Cancel();
        }
        m_sinkAckSendTimer.SetFunction(&AquaSimGoalNAckSendTimer::expire, &m_sinkAckSendTimer);
        m_sinkAckSendTimer.Schedule(GetTxTime(pkt->GetSize(), ast.GetModeId()) + 2 * m_pktInterval +
                                    m_guardTime);
        m_sinkAckSendTimer.AckSet().insert(gh.GetPID());
        m_sinkAckSendTimer.DA() = gh.GetSA();

        NS_LOG_DEBUG(Simulator::Now().As(Time::S)
                     << m_device->GetAddress() << " get DATA and SEND UP.");
        // std::cout << pkt->GetSize() << "\n";
        pkt->RemoveHeader(gh);
        // std::cout << pkt->GetSize() << "\n";
        SendUp(pkt);
    }
    else
    {
        // insert to list and forward
        pkt->RemoveHeader(gh);
        gh.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
        gh.SetDA(AquaSimAddress::GetBroadcast());
        pkt->AddHeader(gh);

        int retrans_t = 0;
        Add2PktQue(std::make_pair(pkt, retrans_t));
    }
    return;
}

void
AquaSimGoalN::ProcessAck(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this);

    AquaSimTrailer ast;
    GoalHeader gh;
    pkt->RemoveTrailer(ast);
    pkt->RemoveHeader(gh);

    uint32_t size = pkt->GetSize();
    uint8_t* data = new uint8_t[size];
    pkt->CopyData(data, size);
    uint8_t pktNum = *data;
    data += sizeof(uint8_t);

    uint16_t pid;
    for (int i = 0; i < pktNum; i++)
    {
        pid = *((uint16_t*)data);
        auto pos = m_ackTimeoutTimerSet.begin();
        while (pos != m_ackTimeoutTimerSet.end())
        {
            pAckTimeoutTimer ackTimeoutTimer = *pos;
            if (ackTimeoutTimer->PktSet().count(pid) != 0)
            {
                ackTimeoutTimer->PktSet().operator[](pid).first = 0; // pkt = 0.
                ackTimeoutTimer->PktSet().erase(pid);

                NS_LOG_DEBUG(Simulator::Now().GetSeconds()
                             << "s " << m_device->GetAddress() << " get ACK from " << gh.GetSA());
            }
            pos++;
        }
        data += sizeof(uint16_t);
    }

    // clear the empty entries
    auto pos = m_ackTimeoutTimerSet.begin();
    while (pos != m_ackTimeoutTimerSet.end())
    {
        pAckTimeoutTimer ackTimeoutTimer = *pos;
        if (ackTimeoutTimer->PktSet().empty())
        {
            // all packet are acked
            if (ackTimeoutTimer->IsRunning())
            {
                ackTimeoutTimer->Cancel();
            }

            m_ackTimeoutTimerSet.erase(pos);
            pos = m_ackTimeoutTimerSet.begin();
            delete ackTimeoutTimer;

            GOAL_Status = PASSIVE;
        }
        else
        {
            pos++;
        }
    }

    NextRound();
}

void
AquaSimGoalN::ProcessPushAck(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this << m_device->GetAddress());
    AquaSimTrailer ast;
    GoalHeader gh;
    pkt->RemoveTrailer(ast);
    pkt->RemoveHeader(gh);

    uint16_t pid = gh.GetPID();
    pDataSendTimer dataSendTimer = NULL;
    for (auto it = m_dataSendTimerSet.begin(); it != m_dataSendTimerSet.end(); it++)
    {
        if ((*it)->PID() == pid)
        {
            dataSendTimer = *it;
            break;
        }
    }

    if (dataSendTimer != NULL)
    {
        // check the duplicated DataPktID carried by the ack packet
        uint32_t size = pkt->GetSize();
        uint8_t* data = new uint8_t[size];
        pkt->CopyData(data, size);
        uint8_t pktNum = *data;
        data += sizeof(uint8_t);

        for (uint8_t i = 0; i < pktNum; i++)
        {
            GoalHeader data_gh;
            auto pos = dataSendTimer->DataSet().begin();
            while (pos != dataSendTimer->DataSet().end())
            {
                (*pos).first->PeekHeader(data_gh);
                if (data_gh.GetPID() == *((uint16_t*)data))
                {
                    dataSendTimer->DataSet().erase(pos);
                    break;
                }
                pos++;
            }
            data += sizeof(uint16_t);
        }

        if (dataSendTimer->DataSet().empty())
        {
            if (dataSendTimer->IsRunning())
            {
                dataSendTimer->Cancel();
            }
            m_TSQ.Remove(dataSendTimer->SE());

            m_dataSendTimerSet.erase(dataSendTimer);
            delete dataSendTimer;

            GOAL_Status = PASSIVE;
            NextRound();
            return;
        }
    }
}

void
AquaSimGoalN::ProcessOtherRep(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this << m_device->GetAddress());

    AquaSimTrailer ast;
    GoalHeader rep_gh;
    pkt->PeekTrailer(ast);
    pkt->PeekHeader(rep_gh);
    NS_LOG_INFO(Simulator::Now().GetSeconds() << "s " << m_device->GetAddress()
                                              << " overheared REP from " << rep_gh.GetSA() << ".");

    // Process the overheared REP packet.
    // If this node received the corresponding req before,
    // cancel the timer.
    GoalHeader gh;
    for (auto it = m_repSendTimerSet.begin(); it != m_repSendTimerSet.end();)
    {
        (*it)->RepPkt()->PeekHeader(gh);
        // Cancel timer with same PID.
        if (gh.GetPID() == rep_gh.GetPID())
        {
            pRepSendTimer repSendTimer = *it;
            if (repSendTimer->IsRunning())
            {
                repSendTimer->Cancel();
            }
            m_repSendTimerSet.erase(repSendTimer);
            it = m_repSendTimerSet.begin();
            delete repSendTimer;
        }
        else
        {
            it++;
        }
    }

    // Reserve time slot for the corresponding Data Sending event.
    // Avoid recv-recv collision at neighbors.
    Vector selfPos = m_device->GetNode()->GetObject<MobilityModel>()->GetPosition();
    Time propDelay = Seconds(CalculateDistance(selfPos, rep_gh.GetSelfPos()) / m_propSpeed);
    Time repTxTime = GetTxTime(pkt->GetSize(), ast.GetModeId());
    Time beginTime = Simulator::Now() + (rep_gh.GetIntervalTime() - 2 * propDelay - repTxTime);
    m_TSQ.Insert(beginTime - m_guardTime, beginTime + rep_gh.GetDataTxTime() + m_guardTime);
}

void
AquaSimGoalN::ProcessDataSendTimer(pDataSendTimer timer)
{
    NS_LOG_FUNCTION(this);
    if (timer->GotRep())
    {
        // Send packets.
        SendDataPkts(timer->DataSet(), timer->RecvAddr());
        timer->DataSet().clear();
    }
    else
    {
        NS_LOG_DEBUG(Simulator::Now().GetSeconds()
                     << "s, " << m_device->GetAddress() << " dataset id " << timer->PID()
                     << " got rep failed. Resend.");
        // Resend the packet.
        for (auto it = timer->DataSet().begin(); it != timer->DataSet().end(); it++)
        {
            uint8_t retrans = (*it).second;
            retrans++;
            Ptr<Packet> temp = (*it).first;
            Add2PktQue(std::make_pair(temp, retrans), true);
        }
        timer->DataSet().clear();
        GOAL_Status = PASSIVE;
        NextRound();
    }
    m_dataSendTimerSet.erase(timer);
    delete timer;
}

void
AquaSimGoalN::ProcessRepSendTimer(pRepSendTimer timer)
{
    NS_LOG_FUNCTION(this);
    NS_LOG_DEBUG(Simulator::Now().GetSeconds() << "s, " << m_device->GetAddress() << " send REP.");

    SendPkt(timer->RepPkt()->Copy());
    m_repSendTimerSet.erase(timer);
    delete timer;
}

void
AquaSimGoalN::ProcessAckSendTimer(pAckSendTimer timer)
{
    NS_LOG_FUNCTION(this);

    Ptr<Packet> ack = MakeAckPkt(m_sinkAckSendTimer.AckSet(), m_sinkAckSendTimer.DA());
    m_sinkAckSendTimer.AckSet().clear();
    AquaSimTrailer ast;
    ack->PeekTrailer(ast);

    Time ackTxTime = GetTxTime(ack->GetSize(), ast.GetModeId());
    Time ackSendTime = m_TSQ.GetAvailableTime(Simulator::Now(), ackTxTime);
    m_TSQ.Insert(ackSendTime, ackSendTime + ackTxTime);
    Simulator::Schedule(ackSendTime - Simulator::Now(), &AquaSimGoalN::SendPkt, this, ack);
    NS_LOG_DEBUG(Simulator::Now().As(Time::S) << m_device->GetAddress() << " return ACK at "
                                              << ackSendTime.GetSeconds() << "s.");
}

void
AquaSimGoalN::ProcessAckTimeout(pAckTimeoutTimer timer)
{
    NS_LOG_FUNCTION(this << m_device->GetAddress());

    NS_LOG_DEBUG(Simulator::Now().GetSeconds()
                 << "s " << m_device->GetAddress() << " ack timer timeout.");

    for (auto it = timer->PktSet().begin(); it != timer->PktSet().end(); it++)
    {
        (*it).second.second++;
        Add2PktQue((*it).second, true);
    }
    timer->PktSet().clear();
    m_ackTimeoutTimerSet.erase(timer);
    delete timer;

    GOAL_Status = PASSIVE;
    NextRound();
}

void
AquaSimGoalN::Init()
{
    m_selfAdaptation = new VBFScheme(this);
    m_maxDelay = Seconds(m_device->GetPhy()->GetTransRange() / 1500.0);
    m_maxBackoff = m_selfAdaptation->GetSchemeMaxDelay() + m_maxDelay * 2 + Seconds(2);

    //  m_maxDelay = Seconds(m_device->GetPhy()->GetTransRange() / 1500.0);
}

void
AquaSimGoalN::NextRound()
{
    NS_LOG_FUNCTION(this);
    if (GOAL_Status != PASSIVE || m_pktQue.empty())
    {
        return;
    }
    // PASSIVE -> next round
    GOAL_Status = INROUND;
    NS_LOG_DEBUG(Simulator::Now().GetSeconds()
                 << "s "
                 << "node " << m_device->GetAddress() << " begin next round.");

    Time reqTxTime = Seconds(0);
    Time dataTxTime = Seconds(0);
    Time reqSendTime = Seconds(0);
    Time dataSendTime = Seconds(0);

    // Determine the sink node to be sent
    auto it = m_pktQue.begin();
    for (int i = 0; i < m_sendingSinkSeq; i++)
    {
        it++;
    }
    m_sendingSinkSeq = (m_sendingSinkSeq + 1) % m_pktQue.size();

    pDataSendTimer dataSendTimer = new AquaSimGoalNDataSendTimer(this);
    for (int i = 0; i < m_maxBurst /*&& !(it->second).empty()*/; i++)
    {
        // 处理本轮要发包的集合
        DataInfo p = m_pktQue[it->first].front();
        dataSendTimer->DataSet().insert(p);
        m_pktQue[it->first].pop_front();
        dataTxTime += GetTxTime(p.first->GetSize(), m_modeId) + m_pktInterval;
        // erase set's element without sending packets
        if (m_pktQue[it->first].empty())
        {
            m_pktQue.erase(it->first);
            break;
        }
    }

    // Get REQ and reserve time slot.
    Ptr<Packet> req = MakeReqPkt(dataSendTimer->DataSet(), dataTxTime);
    reqTxTime = GetTxTime(req->GetSize(), m_modeId);
    reqSendTime = m_TSQ.GetAvailableTime(Simulator::Now(), reqTxTime);
    m_TSQ.Insert(reqSendTime, reqSendTime + reqTxTime);

    // Calculate data send time and reserve time slot.
    Time dataEarliestTime = reqSendTime + m_maxBackoff + 2 * m_maxDelay + m_guardTime;
    // Time dataEarliestTime =m_maxBackoff ;
    dataSendTime = m_TSQ.GetAvailableTime(dataEarliestTime, dataTxTime);

    NS_LOG_INFO("dataEarliestTime is " << dataEarliestTime.GetSeconds() << ". "
                                       << "dataSendTime is " << dataSendTime.GetSeconds() << " ."
                                       << "reqSendTime is " << reqSendTime.GetSeconds() << " ."
                                       << "maxbackoff is " << m_maxBackoff.GetSeconds() << " ."
                                       << "maxdelay is " << m_maxDelay.GetSeconds());

    dataSendTimer->TxTime() = dataTxTime;
    dataSendTimer->BackoffTime() = dataSendTime - reqSendTime;
    dataSendTimer->SetSE(m_TSQ.Insert(dataSendTime, dataSendTime + dataTxTime));
    dataSendTimer->GotRep() = false;

    GoalHeader gh;
    req->RemoveHeader(gh);
    gh.SetIntervalTime(dataSendTimer->BackoffTime());
    dataSendTimer->PID() = gh.GetPID();
    req->AddHeader(gh);

    // Send REQ
    Simulator::Schedule(reqSendTime - Simulator::Now(), &AquaSimGoalN::SendPkt, this, req);

    dataSendTimer->SetFunction(&AquaSimGoalNDataSendTimer::expire, dataSendTimer);
    dataSendTimer->Schedule(dataSendTime - Simulator::Now());
    m_dataSendTimerSet.insert(dataSendTimer);
}

void
AquaSimGoalN::Add2PktQue(DataInfo datainfo, bool isFront)
{
    NS_LOG_FUNCTION(this);
    AquaSimTrailer ast;
    GoalHeader gh;
    datainfo.first->PeekTrailer(ast);
    datainfo.first->PeekHeader(gh);
    if (datainfo.second > m_maxRetrans)
    {
        NS_LOG_DEBUG("Pkt " << gh.GetPID() << " exceeded the maximum number of retransmissions.");
        return;
    }

    if (isFront)
    {
        m_pktQue[ast.GetDAddr()].push_front(datainfo);
    }
    else
    {
        m_pktQue[ast.GetDAddr()].push_back(datainfo);
    }

    if (GOAL_Status == PASSIVE)
    {
        NextRound();
    }
}

void
AquaSimGoalN::SendPkt(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this << m_device->GetAddress() << Simulator::Now().As(Time::S));

    switch (m_device->GetTransmissionStatus())
    {
    case SLEEP:
        PowerOn();
        [[fallthrough]];
    case RECV:
        // interrupt reception
        InterruptRecv(GetTxTime(pkt->GetSize(), m_modeId).ToDouble(Time::S));
        [[fallthrough]];
    case NIDLE:
        SendDown(pkt);
        break;
    default:
        NS_LOG_DEBUG("SendPkt:Node=" << m_device->GetNode() << " send data too fast.");
        break;
    }
}

void
AquaSimGoalN::SendDataPkts(std::set<DataInfo> dataSet, AquaSimAddress recver)
{
    NS_LOG_FUNCTION(this << dataSet.size() << m_device->GetAddress() << recver);

    pAckTimeoutTimer ackTimeoutTimer = new AquaSimGoalNAckTimeoutTimer(this);

    Time sendDelay = Seconds(0.0);
    AquaSimTrailer ast;
    GoalHeader gh;
    for (auto it = dataSet.begin(); it != dataSet.end(); it++)
    {
        (*it).first->RemoveHeader(gh);
        (*it).first->PeekTrailer(ast);
        gh.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
        gh.SetDA(recver);
        gh.SetPktType(GoalHeader::DATA);
        (*it).first->AddHeader(gh);
        Simulator::Schedule(sendDelay, &AquaSimGoalN::SendPkt, this, (*it).first->Copy());

        ackTimeoutTimer->PktSet().operator[](gh.GetPID()) = (*it);
        sendDelay += m_pktInterval + GetTxTime((*it).first->GetSize(), ast.GetModeId());
    }
    ackTimeoutTimer->SetFunction(&AquaSimGoalNAckTimeoutTimer::expire, ackTimeoutTimer);
    Time ack_delay = 2 * m_maxDelay + sendDelay + m_roundMaxWait + Seconds(0.5);
    ackTimeoutTimer->Schedule(ack_delay);
    m_ackTimeoutTimerSet.insert(ackTimeoutTimer);
    NS_LOG_DEBUG(m_device->GetAddress()
                 << " waiting ack until " << (ack_delay + Simulator::Now()).As(Time::S));
}

Vector
AquaSimGoalN::FindPos(AquaSimAddress addr)
{
    if (m_posTable.count(addr) > 0)
    {
        return m_posTable[addr];
    }
    else
    {
        NS_LOG_ERROR(m_device->GetAddress() << " do not find node's position.");
        return Vector(-1, -1, -1);
    }
}

SelfAdaptationScheme::~SelfAdaptationScheme()
{
    m_mac = 0;
}

TypeId
SelfAdaptationScheme::GetTypeId()
{
    static TypeId tid = TypeId("ns3::SelfAdaptationScheme").SetParent<Object>();
    return tid;
}

Vector
SelfAdaptationScheme::GetThisNodePos()
{
    return m_mac->m_device->GetNode()->GetObject<MobilityModel>()->GetPosition();
}

double
SelfAdaptationScheme::GetTransRange()
{
    return m_mac->m_device->GetPhy()->GetTransRange();
}

double
SelfAdaptationScheme::GetPropSpeed()
{
    return m_mac->m_propSpeed;
}

Time
SelfAdaptationScheme::GetMaxBackoffTime()
{
    return m_mac->m_maxBackoff;
}

VBFScheme::VBFScheme()
{
    m_VBF_MaxDelay = Seconds(10);
}

VBFScheme::VBFScheme(AquaSimGoalN* mac)
{
    // SelfAdaptationScheme(mac);
    m_mac = mac;
    m_VBF_MaxDelay = Seconds(10);
    m_rand = CreateObject<UniformRandomVariable>(); // unuse
}

VBFScheme::~VBFScheme()
{
}

TypeId
VBFScheme::GetTypeId()
{
    static TypeId tid = TypeId("ns3::VBFScheme")
                            .SetParent<SelfAdaptationScheme>()
                            .AddConstructor<VBFScheme>()
                            .AddAttribute("VBFMaxDelay",
                                          "Max delay for VBF.",
                                          TimeValue(Seconds(10)),
                                          MakeTimeAccessor(&VBFScheme::m_VBF_MaxDelay),
                                          MakeTimeChecker());
    return tid;
}

Time
VBFScheme::GetSchemeMaxDelay()
{
    return m_VBF_MaxDelay;
}

Time
VBFScheme::GetBackoffTime(Ptr<Packet> reqPkt)
{
    GoalHeader gh;
    reqPkt->PeekHeader(gh);
    Vector source = gh.GetSPos();
    Vector sender = gh.GetFPos();
    Vector sink = gh.GetDPos();
    Vector ThisNode = GetThisNodePos();
    return GetBackoffTime(source, sender, sink, ThisNode, gh.hop);
}

Time
VBFScheme::GetBackoffTime(Vector sender, Vector sink, Vector thisNode)
{
    double backoffTime = 0;

    double DTimesCosTheta = 0.0;
    double p = 0.0;
    double alpha = 0.0;
    double senderThisDist = CalculateDistance(sender, thisNode);
    double senderSinkDist = CalculateDistance(sender, sink);
    double sinkThisDist = CalculateDistance(thisNode, sink);

    // m_device->UpdatePosition();  //out of date

    if (senderSinkDist < sinkThisDist)
    {
        return Seconds(backoffTime);
    }

    double cosTheta = (senderThisDist * senderThisDist + senderSinkDist * senderSinkDist -
                       sinkThisDist * sinkThisDist) /
                      (2 * senderThisDist * senderSinkDist);
    // std::cout << "cosTheta" << cosTheta << "\n";
    DTimesCosTheta = senderThisDist * cosTheta;
    // p = senderThisDist * std::sqrt(1 - cosTheta * cosTheta);
    p = senderThisDist * cosTheta;

    if (p > GetPipeWidth())
    {
        return Seconds(backoffTime);
    }

    double txRadius = GetTransRange();
    alpha = p / GetPipeWidth() + (txRadius - DTimesCosTheta) / txRadius;
    // alpha = (txRadius - DTimesCosTheta) / txRadius;
    if (alpha > m_rand->GetValue(0.8, 1.2)) // guo
    {
        return Seconds(0);
    }

    // std::cout << "!@#$%" << m_VBF_MaxDelay.GetSeconds() << "  "
    //         << alpha << " " <<txRadius << " " <<  p << " " <<  DTimesCosTheta << "\n";

    backoffTime = m_VBF_MaxDelay.ToDouble(Time::S) * sqrt(alpha) +
                  (txRadius - senderThisDist) / GetPropSpeed();

    return Seconds(backoffTime);
}

Time
VBFScheme::GetBackoffTime(Vector source, Vector sender, Vector sink, Vector thisNode, uint8_t hop)
{
    double backoffTime = 0;

    double DTimesCosTheta = 0.0;
    double p = 0.0;
    double alpha = 0.0;
    double senderThisDist = CalculateDistance(sender, thisNode);
    double senderSinkDist = CalculateDistance(sender, sink);
    double sinkThisDist = CalculateDistance(thisNode, sink);
    double sourceThisDist = CalculateDistance(source, thisNode);
    double sourceSinkDist = CalculateDistance(source, sink);

    // m_device->UpdatePosition();  //out of date

    if (senderSinkDist < sinkThisDist)
    {
        return Seconds(backoffTime);
    }

    double cosTheta1 = (senderThisDist * senderThisDist + senderSinkDist * senderSinkDist -
                        sinkThisDist * sinkThisDist) /
                       (2 * senderThisDist * senderSinkDist);
    double cosTheta2 = (sourceThisDist * sourceThisDist + sourceSinkDist * sourceSinkDist -
                        sinkThisDist * sinkThisDist) /
                       (2 * sourceThisDist * sourceSinkDist);

    DTimesCosTheta = senderThisDist * cosTheta1;
    p = senderThisDist * std::sqrt(1 - cosTheta2 * cosTheta2);

    double txRadius = GetTransRange();

    if (m_mac->version == 0)
    {
        alpha = p / GetPipeWidth() + (txRadius - DTimesCosTheta) / txRadius;
        if (alpha > m_mac->priority || p > GetPipeWidth())
        {
            return Seconds(backoffTime);
        }
    }
    else if (m_mac->version == 1)
    {
        alpha = (txRadius - DTimesCosTheta) / txRadius;
        if (alpha > m_mac->priority)
        {
            return Seconds(backoffTime);
        }
    }
    else if (m_mac->version == 2)
    {
        double k = 4;
        double p = (k - 1 + cosTheta1) / k;
        alpha = 1 - cosTheta1 + (txRadius - DTimesCosTheta) / txRadius;
        if (cosTheta1 < 0 || m_rand->GetValue(0, 1) > p)
        {
            return Seconds(backoffTime);
        }
    }
    if (m_mac->version == 0 || m_mac->version == 1)
    {
        backoffTime =
            sqrt(alpha) * m_VBF_MaxDelay.ToDouble(Time::S) + (txRadius - senderThisDist) / 1500.0;
    }
    else
    {
        backoffTime = sqrt(alpha) * m_VBF_MaxDelay.ToDouble(Time::S) +
                      2 * (txRadius - senderThisDist) / 1500.0;
    }

    std::cout << this->m_mac->GetAddress() << " id " << alpha << " alpha " << txRadius
              << " txRadius " << senderThisDist << " senderThisDist " << std::endl;
    return Seconds(backoffTime);
}

Time
VBFScheme::GetEarliestSendDataTime(Time begin)
{
    return begin + Seconds(2 * GetTransRange() / GetPropSpeed()) + GetMaxBackoffTime() +
           Seconds(0.005);
}

bool
VBFScheme::isBetterReplyer(Vector oldPos, Vector newPos, Vector srcPos, Vector destPos)
{
    return GetBackoffTime(srcPos, destPos, oldPos) > GetBackoffTime(srcPos, destPos, newPos);
}

double
VBFScheme::GetPipeWidth()
{
    return m_mac->width;
    // return GetTransRange();
}

} // namespace ns3
