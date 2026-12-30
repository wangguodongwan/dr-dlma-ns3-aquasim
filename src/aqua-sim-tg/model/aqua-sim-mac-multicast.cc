/*
 * aqua-sim-mac-multicast.cc
 *
 *  Created on: Sep 20, 2022
 *  Author: chenhao <haochen22@mails.jlu.edu.cn>
 */

#include "aqua-sim-mac-multicast.h"

#include "aqua-sim-address.h"
#include "aqua-sim-header-mac.h"
#include "aqua-sim-trailer.h"

#include "ns3/integer.h"
#include "ns3/log.h"
#include "ns3/simulator.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("AquaSimMulticastMac");
NS_OBJECT_ENSURE_REGISTERED(AquaSimMulticastMac);

/* ======================================================================
Broadcast MAC for  underwater sensor
====================================================================== */

AquaSimMulticastMac::AquaSimMulticastMac()
{
    backoffCounter = 0;
    rand = CreateObject<UniformRandomVariable>();
}

TypeId
AquaSimMulticastMac::GetTypeId()
{
    static TypeId tid = TypeId("ns3::AquaSimMulticastMac")
                            .SetParent<AquaSimMac>()
                            .AddConstructor<AquaSimMulticastMac>();
    return tid;
}

int64_t
AquaSimMulticastMac::AssignStreams(int64_t stream)
{
    NS_LOG_FUNCTION(this << stream);
    rand->SetStream(stream);
    return 1;
}

bool
AquaSimMulticastMac::RecvProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this);

    MacHeader mach;
    pkt->RemoveHeader(mach);
    AquaSimAddress srt = mach.GetSA();
    AquaSimAddress dst = mach.GetDA();

    if ((type == 1 && dst.GetAsInt() >> 8 == 255) ||
        (type == 2 && dst.GetAsInt() % 256 == 255 &&
         srt.GetAsInt() >> 8 == AquaSimAddress::ConvertFrom(GetAddress()).GetAsInt() >> 8))
    {
        return SendUp(pkt);
    }

    pkt = 0;
    return true;
}

bool
AquaSimMulticastMac::TxProcess(Ptr<Packet> pkt)
{
    NS_LOG_FUNCTION(this << pkt);

    MacHeader mach;

    AquaSimAddress dst;
    if (type == 0)
    {
        dst = AquaSimAddress(255 << 8);
    }
    else if (type == 1)
    {
        dst = AquaSimAddress(255 << 8 + 255);
    }

    mach.SetDA(AquaSimAddress::GetBroadcast());
    mach.SetSA(AquaSimAddress::ConvertFrom(m_device->GetAddress()));
    pkt->AddHeader(mach);

    sendPkt(pkt);
    return true;
}

void
AquaSimMulticastMac::sendPkt(Ptr<Packet> pkt)
{
    switch (m_device->GetTransmissionStatus())
    {
    case SLEEP:
        PowerOn();
    case NIDLE:
        SendDown(pkt);
        break;
    default:
        break;
    }
}

uint32_t
AquaSimMulticastMac::getHeaderSize()
{
    MacHeader mach;
    return mach.GetSerializedSize();
}

void
AquaSimMulticastMac::DoDispose()
{
    NS_LOG_FUNCTION(this);
    AquaSimMac::DoDispose();
}
