/*
 * aqua-sim-routing-hhvbf.h
 *
 *  Created on: Mar 22, 2022
 *  Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 */

#include "aqua-sim-routing-hhvbf.h"

#include "Logger.h"
#include "aqua-sim-header.h"
#include "aqua-sim-propagation.h"
#include "aqua-sim-pt-tag.h"
#include "aqua-sim-trailer.h"

#include "ns3/double.h"
#include "ns3/integer.h"
#include "ns3/log.h"
#include "ns3/mobility-model.h"
#include "ns3/simulator.h"

#include <iostream>
using namespace ns3;

NS_LOG_COMPONENT_DEFINE("AquaSimHHVBF");
NS_OBJECT_ENSURE_REGISTERED(AquaSimHHVBF);
NS_OBJECT_ENSURE_REGISTERED(HHVBHeader);

HHVBHeader::HHVBHeader()
    : messType(0)
{
}

HHVBHeader::~HHVBHeader()
{
}

TypeId
HHVBHeader::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::HHVBHeader").SetParent<RoutingHeader>().AddConstructor<HHVBHeader>();
    return tid;
}

uint32_t
HHVBHeader::Deserialize(Buffer::Iterator start)
{
    RoutingHeader::Deserialize(start);

    start.Next(RoutingHeader::GetSerializedSize());

    Buffer::Iterator i = start;

    messType = i.ReadU8();
    pktNum = i.ReadU32();
    range = ((double)i.ReadU32()) / 1000.0;

    src.x = ((double)i.ReadU32()) / 1000.0;
    src.y = ((double)i.ReadU32()) / 1000.0;
    src.z = ((double)i.ReadU32()) / 1000.0;

    forward.x = ((double)i.ReadU32()) / 1000.0;
    forward.y = ((double)i.ReadU32()) / 1000.0;
    forward.z = ((double)i.ReadU32()) / 1000.0;
    dest.x = ((double)i.ReadU32()) / 1000.0;
    dest.y = ((double)i.ReadU32()) / 1000.0;
    dest.z = ((double)i.ReadU32()) / 1000.0;

    return GetSerializedSize();
}

uint32_t
HHVBHeader::GetSerializedSize() const
{
    // reserved bytes for header
    return (1 + 4 + 4 + 4 * 3 * 3) + RoutingHeader::GetSerializedSize();
}

void
HHVBHeader::Serialize(Buffer::Iterator start) const
{
    RoutingHeader::Serialize(start);
    start.Next(RoutingHeader::GetSerializedSize());
    Buffer::Iterator i = start;
    i.WriteU8(messType);
    i.WriteU32(pktNum);
    i.WriteU32((uint32_t)(range * 1000.0));

    // bloated.
    i.WriteU32((uint32_t)(src.x * 1000.0));
    i.WriteU32((uint32_t)(src.y * 1000.0));
    i.WriteU32((uint32_t)(src.z * 1000.0));
    i.WriteU32((uint32_t)(forward.x * 1000.0));
    i.WriteU32((uint32_t)(forward.y * 1000.0));
    i.WriteU32((uint32_t)(forward.z * 1000.0));
    i.WriteU32((uint32_t)(dest.x * 1000.0));
    i.WriteU32((uint32_t)(dest.y * 1000.0));
    i.WriteU32((uint32_t)(dest.z * 1000.0));
}

void
HHVBHeader::Print(std::ostream& os) const
{
    os << "Vector Based Routing Header is: messType=";
    switch (messType)
    {
    case INTEREST:
        os << "INTEREST";
        break;
    case AS_DATA:
        os << "DATA";
        break;
    case DATA_READY:
        os << "DATA_READY";
        break;
    case SOURCE_DISCOVERY:
        os << "SOURCE_DISCOVERY";
        break;
    case SOURCE_TIMEOUT:
        os << "SOURCE_TIMEOUT";
        break;
    case TARGET_DISCOVERY:
        os << "TARGET_DISCOVERY";
        break;
    case TARGET_REQUEST:
        os << "TARGET_REQUEST";
        break;
    case SOURCE_DENY:
        os << "SOURCE_DENY";
        break;
    case V_SHIFT:
        os << "V_SHIFT";
        break;
    case FLOODING:
        os << "FLOODING";
        break;
    case DATA_TERMINATION:
        os << "DATA_TERMINATION";
        break;
    case BACKPRESSURE:
        os << "BACKPRESSURE";
        break;
    case BACKFLOODING:
        os << "BACKFLOODING";
        break;
    case EXPENSION:
        os << "EXPENSION";
        break;
    case V_SHIFT_DATA:
        os << "V_SHIFT_DATA";
        break;
    case EXPENSION_DATA:
        os << "EXPENSION_DATA";
        break;
    }
}

TypeId
HHVBHeader::GetInstanceTypeId() const
{
    return GetTypeId();
}

void
HHVBHeader::SetMessType(uint8_t messType)
{
    this->messType = messType;
}

void
HHVBHeader::SetPktNum(uint32_t pktNum)
{
    this->pktNum = pktNum;
}

void
HHVBHeader::SetRange(double range)
{
    this->range = range;
}

void
HHVBHeader::SetSrc(Vector src)
{
    this->src = src;
}

void
HHVBHeader::SetForward(Vector forward)
{
    this->forward = forward;
}

void
HHVBHeader::SetDset(Vector dest)
{
    this->dest = dest;
}

uint8_t
HHVBHeader::GetMessType()
{
    return messType;
}

uint32_t
HHVBHeader::GetPktNum()
{
    return pktNum;
}

double
HHVBHeader::GetRange()
{
    return range;
}

Vector
HHVBHeader::GetSrc()
{
    return src;
}

Vector
HHVBHeader::GetForward()
{
    return forward;
}

Vector
HHVBHeader::GetDest()
{
    return dest;
}

AquaSimHHVBF::AquaSimHHVBF()
{
    width = 2000;
    priority = 0.9;
    pktSeq = 0;
    beta = 0.7;
    version = 1;
    rand = CreateObject<UniformRandomVariable>();
    Simulator::Schedule(Seconds(0.5), &AquaSimHHVBF::initNodePos, this);
}

void
AquaSimHHVBF::initNodePos()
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

TypeId
AquaSimHHVBF::GetTypeId()
{
    static TypeId tid = TypeId("ns3::AquaSimHHVBF")
                            .SetParent<AquaSimRouting>()
                            .AddConstructor<AquaSimHHVBF>()
                            .AddAttribute("HopByHop",
                                          "Hop by hop VBF setting. Default 0 is false.",
                                          IntegerValue(1),
                                          MakeIntegerAccessor(&AquaSimHHVBF::hopByHop),
                                          MakeIntegerChecker<int>())
                            .AddAttribute("version",
                                          "vbf version.",
                                          UintegerValue(1),
                                          MakeUintegerAccessor(&AquaSimHHVBF::version),
                                          MakeUintegerChecker<uint8_t>())
                            .AddAttribute("Width",
                                          "Width of VBF. Default is 100.",
                                          DoubleValue(2000),
                                          MakeDoubleAccessor(&AquaSimHHVBF::width),
                                          MakeDoubleChecker<double>())
                            .AddAttribute("priority",
                                          "priority.",
                                          DoubleValue(0.9),
                                          MakeDoubleAccessor(&AquaSimHHVBF::priority),
                                          MakeDoubleChecker<double>());
    return tid;
}

int64_t
AquaSimHHVBF::AssignStreams(int64_t stream)
{
    NS_LOG_FUNCTION(this << stream);
    rand->SetStream(stream);
    return 1;
}

// 传输层调用Txprocess
bool
AquaSimHHVBF::TxProcess(Ptr<Packet> packet, const Address& dest, uint16_t protocolNumber)
{
    HHVBHeader hhvbh;
    AquaSimTrailer ast;
    packet->RemoveTrailer(ast);

    ast.SetNextHop(AquaSimAddress::GetBroadcast());

    hhvbh.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    // vbh.SetTargetAddr(AquaSimAddress::ConvertFrom(dest));
    hhvbh.SetDA(ast.GetDAddr());
    hhvbh.SetSrc(m_device->GetPosition());
    hhvbh.SetMessType(AS_DATA);
    hhvbh.SetPktNum(pktSeq++);
    hhvbh.SetRange(m_device->GetPhy()->GetTransRange());
    hhvbh.SetForward(m_device->GetPosition());
    hhvbh.SetDset(nodePos[ast.GetDAddr().GetAsInt()]);
    hhvbh.SetNumForwards(0);

    packet->AddTrailer(ast);
    if (ast.GetDAddr() == AquaSimAddress::ConvertFrom(m_device->GetAddress()))
    {
        return SendUp(packet);
    }

    packet->AddHeader(hhvbh);
    SendDown(packet);

    return true;
}

// MAC层的包调用Recv
bool
AquaSimHHVBF::Recv(Ptr<Packet> packet, const Address& dest, uint16_t protocolNumber)
{
    NS_LOG_FUNCTION(this);

    HHVBHeader hhvbh;
    AquaSimTrailer ast;

    packet->PeekHeader(hhvbh);

    if (hhvbh.GetDA() == AquaSimAddress::ConvertFrom(m_device->GetAddress()))
    {
        if (getHash(hhvbh.GetSA(), hhvbh.GetPktNum()) != NULL)
        {
            packet = 0;
            return true;
        }

        putHash(hhvbh.GetSA(), hhvbh.GetPktNum(), hhvbh);
        packet->RemoveHeader(hhvbh);
        packet->RemoveTrailer(ast);
        ast.SetSAddr(hhvbh.GetSA());
        packet->AddTrailer(ast);
        return SendUp(packet);
    }

    if (version == 0 && getHash(hhvbh.GetSA(), hhvbh.GetPktNum()) != NULL)
    {
        packet = 0;
        putHash(hhvbh.GetSA(), hhvbh.GetPktNum(), hhvbh);
        return true;
    }

    putHash(hhvbh.GetSA(), hhvbh.GetPktNum(), hhvbh);

    double d2 =
        (hhvbh.GetRange() - CalculateDistance(hhvbh.GetForward(), m_device->GetPosition())) /
        1500.0;
    double alpha = 0;
    double delay = d2;

    if (version == 0)
    {
        alpha = calAlpha0(hhvbh);
    }
    else if (version == 1)
    {
        alpha = calAlpha1(hhvbh);
    }
    else if (version == 2)
    {
        alpha = calAlpha2(hhvbh);
    }

    if (alpha < 0 || alpha > priority)
    {
        packet = 0;
        return true;
    }

    if (version == 0 || version == 1)
    {
        delay += sqrt(alpha) * DELAY;
    }
    else if (version == 2)
    {
        delay += sqrt(alpha) * DELAY + d2;
    }
    else
    {
        NS_LOG_ERROR("HHVBF- ERROR:undefine version!");
    }
    NS_LOG_DEBUG("HHVBF-" << AquaSimAddress::ConvertFrom(m_device->GetAddress())
                          << " alpha:" << alpha << " delay:" << delay);

    SetDelayTimer(packet, delay); // set Tdelay=1.0

    return true;
}

void
AquaSimHHVBF::MACprepare(Ptr<Packet> pkt)
{
    HHVBHeader hhvbh;
    AquaSimTrailer ast;

    pkt->RemoveHeader(hhvbh);
    pkt->RemoveTrailer(ast);

    ast.SetNextHop(AquaSimAddress::GetBroadcast());
    hhvbh.SetRange(m_device->GetPhy()->GetTransRange());
    hhvbh.SetForward(m_device->GetPosition());
    hhvbh.SetNumForwards(hhvbh.GetNumForwards() + 1);
    pkt->AddHeader(hhvbh);
    pkt->AddTrailer(ast);
}

void
AquaSimHHVBF::SetDelayTimer(Ptr<Packet> pkt, double c)
{
    NS_LOG_FUNCTION(this << c);
    if (c < 0)
    {
        c = 0;
    }
    Simulator::Schedule(Seconds(c), &AquaSimHHVBF::Timeout, this, pkt);
}

void
AquaSimHHVBF::Timeout(Ptr<Packet> pkt)
{
    HHVBHeader hhvbh;

    pkt->PeekHeader(hhvbh);

    std::vector<HHVBHeader>* hashPtr = getHash(hhvbh.GetSA(), hhvbh.GetPktNum());

    int num = hashPtr->size();

    if (num == 1)
    {
        MACprepare(pkt);
        SendDown(pkt);
        return;
    }

    if (num == MAX_NEIGHBOR)
    {
        pkt = 0;
        return;
    }

    if (version == 0)
    {
        double alpha = 3;
        for (int i = 0; i < num; i++)
        {
            double tmp = calAlpha0((*hashPtr)[i]);
            alpha = tmp < alpha ? tmp : alpha;
        }
        if (alpha > priority / pow(2, num - 1))
        {
            pkt = 0;
            return;
        }
    }
    else if (version == 1 || version == 2)
    {
        if (calD(pkt) > beta)
        {
            pkt = 0;
            return;
        }
    }

    MACprepare(pkt);
    SendDown(pkt);
}

double
AquaSimHHVBF::calAlpha1(HHVBHeader hhvbfh)
{
    double range = hhvbfh.GetRange();

    double fd =
        CalculateDistance(hhvbfh.GetForward(), hhvbfh.GetDest()); // dist of forward and dest
    double ad =
        CalculateDistance(GetDevice()->GetPosition(), hhvbfh.GetDest()); // dist of node and dest
    double af = CalculateDistance(GetDevice()->GetPosition(),
                                  hhvbfh.GetForward()); // dist of node and forward
    double cos = (fd * fd + af * af - ad * ad) / (2 * fd * af);

    double alpha = (range - af * cos) / range;
    return alpha;
}

double
AquaSimHHVBF::calAlpha2(HHVBHeader hhvbfh)
{
    double range = hhvbfh.GetRange();

    double fd =
        CalculateDistance(hhvbfh.GetForward(), hhvbfh.GetDest()); // dist of forward and dest
    double ad =
        CalculateDistance(GetDevice()->GetPosition(), hhvbfh.GetDest()); // dist of node and dest
    double af = CalculateDistance(GetDevice()->GetPosition(),
                                  hhvbfh.GetForward()); // dist of node and forward
    double cos = (fd * fd + af * af - ad * ad) / (2 * fd * af);

    double alpha = (range - af * cos) / range;
    double k = 4;
    double p = (k - 1 + cos) / k;
    if (cos < 0 || rand->GetValue(0, 1) > p)
    {
        return -1;
    }
    return 1 - cos + alpha;
}

double
AquaSimHHVBF::calAlpha0(HHVBHeader hhvbfh)
{
    double range = hhvbfh.GetRange();

    double fd =
        CalculateDistance(hhvbfh.GetForward(), hhvbfh.GetDest()); // dist of forward and dest
    double ad =
        CalculateDistance(GetDevice()->GetPosition(), hhvbfh.GetDest()); // dist of node and dest
    double af = CalculateDistance(GetDevice()->GetPosition(),
                                  hhvbfh.GetForward()); // dist of node and forward
    double cos = (fd * fd + af * af - ad * ad) / (2 * fd * af);

    Vector sa = m_device->GetPosition() - hhvbfh.GetSrc();
    Vector sd = hhvbfh.GetDest() - hhvbfh.GetSrc();
    double p = crossProduct(sa, sd).GetLength() / sd.GetLength();

    double alpha = p / width + (range - af * cos) / range;
    return alpha;
}

Vector
AquaSimHHVBF::crossProduct(Vector a, Vector b)
{
    double x = a.y * b.z - a.z * b.y;
    double y = a.z * b.x - a.x * b.z;
    double z = a.x * b.y - a.y * b.x;
    return Vector(x, y, z);
}

double
AquaSimHHVBF::calD(Ptr<Packet> pkt)
{
    HHVBHeader hhvbh;
    pkt->PeekHeader(hhvbh);

    double range = hhvbh.GetRange();

    double fd = CalculateDistance(hhvbh.GetForward(), hhvbh.GetDest()); // dist of forward and dest
    double ad =
        CalculateDistance(GetDevice()->GetPosition(), hhvbh.GetDest()); // dist of node and dest
    double af = CalculateDistance(GetDevice()->GetPosition(),
                                  hhvbh.GetForward()); // dist of node and forward
    double cos = (fd * fd + af * af - ad * ad) / (2 * fd * af);
    double sin = sqrt(1 - cos * cos);

    double D = (af * sin) / range;
    return D;
}

std::vector<HHVBHeader>*
AquaSimHHVBF::getHash(AquaSimAddress addr, uint32_t pktNum)
{
    std::pair<AquaSimAddress, uint32_t> entry = std::make_pair(addr, pktNum);

    std::map<std::pair<AquaSimAddress, uint32_t>, std::vector<HHVBHeader>*>::iterator it;
    it = pktTable.find(entry);
    if (it == pktTable.end())
    {
        return NULL;
    }

    return it->second;
}

void
AquaSimHHVBF::putHash(AquaSimAddress addr, uint32_t pktNum, HHVBHeader hhvbfh)
{
    std::pair<AquaSimAddress, uint32_t> entry = std::make_pair(addr, pktNum);

    std::map<std::pair<AquaSimAddress, uint32_t>, std::vector<HHVBHeader>*>::iterator it;
    it = pktTable.find(entry);
    if (it == pktTable.end())
    {
        pktTable[entry] = new std::vector<HHVBHeader>();
    }
    pktTable[entry]->push_back(hhvbfh);
}

void
AquaSimHHVBF::DoDispose()
{
    rand = 0;
    std::map<std::pair<AquaSimAddress, uint32_t>, std::vector<HHVBHeader>*>::iterator it;
    it = pktTable.begin();
    for (; it != pktTable.end(); it++)
    {
        delete it->second;
    }
    AquaSimRouting::DoDispose();
}
