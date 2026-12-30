/*
 * aqua-sim-phy-FDM.cc
 *
 *  Created on: Mar 15, 2022
 *  Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 */

// Mar 31, 2022 debug:add full band modulation
// Mar 31, 2022 debug:match pkt add pstamp;

#include "aqua-sim-phy-FDM.h"

#include "aqua-sim-energy-model.h"
#include "aqua-sim-header.h"
#include "aqua-sim-trailer.h"

#include "ns3/double.h"
#include "ns3/log.h"
#include "ns3/nstime.h"
#include "ns3/simulator.h"
#include "ns3/trace-source-accessor.h"
#include "ns3/uinteger.h"

#include <string>
#include <vector>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("AquaSimPhyFDM");
NS_OBJECT_ENSURE_REGISTERED(AquaSimPhyFDM);

AquaSimPhyFDM::AquaSimPhyFDM()
{
    NS_LOG_FUNCTION(this);
    m_channel.clear();
    bandNum = 2;
    freqs = {21.5, 24.5};
    bandWidths = {3, 3};

    bandWidths.push_back(0);
    for (int i = 0; i < bandNum; i++)
    {
        status.push_back(NIDLE);
        bandWidths[bandNum] += bandWidths[i];
    }

    freqs.push_back(
        (freqs[0] - bandWidths[0] / 2 + freqs[bandNum - 1] + bandWidths[bandNum - 1] / 2) / 2);
    initmodulations();
}

void
AquaSimPhyFDM::initmodulations()
{
    ObjectFactory factory;
    factory.SetTypeId("ns3::AquaSimModulationOFDM");
    Ptr<AquaSimModulation> modulation = NULL;

    for (int i = 0; i <= bandNum; i++)
    {
        factory.Set("bandWidth", DoubleValue(bandWidths[i]));
        factory.Set("pilotNum", IntegerValue(i == bandNum ? 352 : 100));

        factory.Set("BPS", IntegerValue(1));
        factory.Set("K", IntegerValue(1));
        factory.Set("N", IntegerValue(2));

        modulation = factory.Create<AquaSimModulation>();
        addModulation(modulation, i * 100 + 1);

        factory.Set("BPS", IntegerValue(2));
        modulation = factory.Create<AquaSimModulation>();
        addModulation(modulation, i * 100 + 2);

        factory.Set("K", IntegerValue(3));
        factory.Set("N", IntegerValue(4));
        modulation = factory.Create<AquaSimModulation>();
        addModulation(modulation, i * 100 + 3);

        factory.Set("BPS", IntegerValue(4));
        modulation = factory.Create<AquaSimModulation>();
        addModulation(modulation, i * 100 + 5);

        factory.Set("K", IntegerValue(1));
        factory.Set("N", IntegerValue(2));
        modulation = factory.Create<AquaSimModulation>();
        addModulation(modulation, i * 100 + 4);
    }
}

AquaSimPhyFDM::~AquaSimPhyFDM()
{
    Dispose();
}

TypeId
AquaSimPhyFDM::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimPhyFDM").SetParent<AquaSimPhy>().AddConstructor<AquaSimPhyFDM>();
    return tid;
}

bool
AquaSimPhyFDM::txProcess(Ptr<Packet> p)
{
    AquaSimTrailer ast;
    p->RemoveTrailer(ast);
    uint8_t bandId = ast.GetBandId();
    if (bandId == 99)
    {
        for (int i = 0; i < bandNum; ++i)
        {
            if (status[i] == NIDLE)
            {
                bandId = i;
                break;
            }
        }
    }
    if (bandId == 99)
    {
        NS_LOG_DEBUG("PHY-" << aquasimAddress() << " no free band!");
        p = 0;
        return false;
    }

    if (bandId == 255)
    {
        bandId = bandNum;
    }

    ast.SetBandId(bandId);
    p->AddTrailer(ast);

    if (bandId == bandNum)
    {
        for (int i = 0; i < bandNum; ++i)
        {
            if (status[i] != NIDLE)
            {
                NS_LOG_DEBUG("PHY-" << aquasimAddress() << " band" << bandId << " is not NIDLE");
                p = 0;
                return false;
            }
        }
    }
    else
    {
        if (status[bandId] != NIDLE)
        {
            NS_LOG_DEBUG("PHY-" << aquasimAddress() << " band" << bandId << " is not NIDLE");
            p = 0;
            return false;
        }
    }

    setStatus(SEND, bandId);
    PktTransmit(p);
    return true;
}

void
AquaSimPhyFDM::setStatus(TransStatus status, uint8_t bandId)
{
    NS_LOG_INFO("PHY-" << aquasimAddress() << " set" << " band" << bandId << " status to "
                       << statusName[status]);
    if (bandId == bandNum)
    {
        for (int i = 0; i < bandNum; ++i)
        {
            this->status[i] = status;
        }
    }
    else
    {
        this->status[bandId] = status;
    }
}

void
AquaSimPhyFDM::addModulation(Ptr<AquaSimModulation> modulation, int modulationNum)
{
    if (!modulation)
    {
        NS_LOG_WARN("PHY-AddModulation NULL value for modulation " << modulation << " or name "
                                                                   << modulationNum);
    }
    else if (modulations.count(modulationNum) > 0)
    {
        NS_LOG_WARN("PHY-Duplicate modulations");
    }
    else
    {
        if (modulations.size() == 0)
        {
            this->modulationNum = modulationNum;
        }
        modulations[modulationNum] = modulation;
    }
}

/**
 * calculate transmission time of a packet of size pktsize
 * we consider the preamble
 */
Time
AquaSimPhyFDM::calcTxTime(uint32_t pktSize, int modulationNum)
{
    NS_LOG_INFO("PHY-using modulation" << modulationNum);
    // double time = double(pktSize)/667 * 8 + 0.87;
    double time = modulations[modulationNum]->TxTime(pktSize);
    return Seconds(time);
}

Time
AquaSimPhyFDM::calcTxTime(Ptr<Packet> pkt)
{
    int pktSize = pkt->GetSize();
    AquaSimTrailer ast;
    pkt->PeekTrailer(ast);
    int modulationNum = (int)ast.GetModeId() + (int)(ast.GetBandId()) * 100;
    return calcTxTime(pktSize - ast.GetSerializedSize(), modulationNum);
}

Time
AquaSimPhyFDM::calcTxTime(uint32_t pktSize)
{
    return calcTxTime(pktSize, modulationNum);
}

double
AquaSimPhyFDM::CalcPktSize(double txTime, int modulationNum)
{
    // return Modulation(modName)->PktSize(txTime - Preamble());
    return 100;
}

void
AquaSimPhyFDM::checkPhyStatus(Ptr<Packet> p)
{
    AquaSimPacketStamp pstamp;
    AquaSimTrailer ast;
    p->RemoveHeader(pstamp);
    p->PeekTrailer(ast);
    pstamp.SetPacketStatus(AquaSimPacketStamp::RECEPTION);

    uint8_t bandId = ast.GetBandId();

    if (bandId == bandNum)
    {
        for (int i = 0; i < bandNum; i++)
        {
            if (status[i] != NIDLE)
            {
                pstamp.SetPacketStatus(AquaSimPacketStamp::COLLISION);
                break;
            }
        }
    }
    else if (status[bandId] != NIDLE)
    {
        pstamp.SetPacketStatus(AquaSimPacketStamp::COLLISION);
    }

    if (pstamp.GetPacketStatus() == AquaSimPacketStamp::RECEPTION)
    {
        setStatus(RECV, bandId);

        Time txTime = calcTxTime(p);
        Simulator::Schedule(txTime, &AquaSimPhy::setStatus, this, NIDLE, bandId);
        UpdateRxEnergy(txTime);
    }

    p->AddHeader(pstamp);
}

bool
AquaSimPhyFDM::matchPkt(Ptr<Packet> p)
{
    AquaSimPacketStamp pstamp;
    AquaSimTrailer ast;

    p->RemoveHeader(pstamp);
    p->RemoveTrailer(ast);

    double freq = pstamp.GetFreq();
    double bandWidth = pstamp.GetBandWidth();
    for (int i = 0; i <= bandNum; i++)
    {
        bool f1 = MatchFreq(freq, freqs[i]);
        bool f2 = MatchFreq(bandWidth, bandWidths[i]);
        if (f1 && f2)
        {
            ast.SetBandId(i);
            pstamp.SetBandId(i);
            pstamp.SetBandNum(bandNum);
            p->AddTrailer(ast);
            p->AddHeader(pstamp);
            return true;
        }
    }

    return false;
}

std::vector<double>
AquaSimPhyFDM::getBandWidth()
{
    return bandWidths;
}

std::vector<double>
AquaSimPhyFDM::getFreq()
{
    return freqs;
}

Ptr<Packet>
AquaSimPhyFDM::StampTxInfo(Ptr<Packet> p)
{
    AquaSimTrailer ast;
    p->PeekTrailer(ast);

    AquaSimPacketStamp pstamp;
    pstamp.SetPt(10 * log10(txPower) + 170.77);
    pstamp.SetTxRange(transRange);
    pstamp.SetFreq(freqs[ast.GetBandId()]);
    pstamp.SetBandWidth(bandWidths[ast.GetBandId()]);
    pstamp.SetBandId(ast.GetBandId());
    pstamp.SetBandNum(bandNum);
    p->AddHeader(pstamp);
    return p;
}

void
AquaSimPhyFDM::DoDispose()
{
    NS_LOG_FUNCTION(this);
    for (std::map<int, Ptr<AquaSimModulation>>::iterator it = modulations.begin();
         it != modulations.end();
         ++it)
    {
        it->second = 0;
    }
    AquaSimPhy::DoDispose();
}

int64_t
AquaSimPhyFDM::AssignStreams(int64_t stream)
{
    NS_LOG_FUNCTION(this << stream);
    return 0;
}
