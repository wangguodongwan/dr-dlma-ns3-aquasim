/*
 * Copyright (c) 2016 University of Connecticut
 * Copyright (c) 2024 Jilin University
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Robert Martin <robert.martin@engr.uconn.edu>
 * 	   	   SpinachAn <anbn22@mails.jlu.edu.cn>
 */

#include "aqua-sim-helper.h"

#include "ns3/application.h"
#include "ns3/aqua-sim-channel.h"
#include "ns3/aqua-sim-net-device.h"
#include "ns3/aqua-sim-noise-generator.h"
#include "ns3/aqua-sim-propagation.h"
#include "ns3/aqua-sim-signal-cache.h"
#include "ns3/aqua-sim-sinr-checker.h"
#include "ns3/assert.h"
#include "ns3/config.h"
#include "ns3/double.h"
#include "ns3/log.h"

#include <iostream>
#include <sstream>
#include <string>

namespace ns3
{

NS_LOG_COMPONENT_DEFINE("AquaSimHelper");

static void
AsciiPhyRxEvent(std::ostream* os, std::string context, Ptr<Packet> pkt, double noise)
{
    *os << "r " << Simulator::Now().GetSeconds() << " " << context << " " << *pkt << std::endl;
}

static void
AsciiPhyTxEvent(std::ostream* os, std::string context, Ptr<Packet> pkt, double noise)
{
    *os << "t " << Simulator::Now().GetSeconds() << " " << context << " " << *pkt << std::endl;
}

AquaSimChannelHelper::AquaSimChannelHelper()
{
    m_propagation.SetTypeId("ns3::AquaSimRangePropagation");
    m_noiseGen.SetTypeId("ns3::AquaSimConstNoiseGen");
    m_channel.SetTypeId("ns3::AquaSimChannel");
}

Ptr<AquaSimChannel>
AquaSimChannelHelper::Create() const
{
    Ptr<AquaSimChannel> channel = m_channel.Create<AquaSimChannel>();
    Ptr<AquaSimPropagation> prop = m_propagation.Create<AquaSimPropagation>();
    Ptr<AquaSimNoiseGen> noise = m_noiseGen.Create<AquaSimNoiseGen>();
    channel->SetPropagation(prop);
    channel->SetNoiseGenerator(noise);
    return channel;
}

int64_t
AquaSimChannelHelper::AssignStreams(Ptr<AquaSimChannel> c, int64_t stream)
{
    return c->AssignStreams(stream);
}

AquaSimHelper::AquaSimHelper()
{
    m_phy.SetTypeId("ns3::AquaSimPhyCmn");
    m_phy.Set("RXThresh",
              DoubleValue(0),
              "txPower",
              DoubleValue(80),
              "transRange",
              DoubleValue(1500.0));
    m_mac.SetTypeId("ns3::AquaSimBroadcastMac");
    m_routing.SetTypeId("ns3::AquaSimStaticRouting");
    m_energy.SetTypeId("ns3::AquaSimEnergyModel");
    m_signalCache.SetTypeId("ns3::AquaSimSignalCacheRange");
    m_sinrChecker.SetTypeId("ns3::AquaSimThresholdSinrChecker");
}

void
AquaSimHelper::SetChannel(Ptr<AquaSimChannel> channel)
{
    NS_ASSERT_MSG(channel, "provided channel pointer is null");
    m_channel.push_back(channel);
}

void
AquaSimHelper::Clear()
{
    m_channel = {};
    m_phy = {};
    m_mac = {};
    m_routing = {};
    m_energy = {};
    m_sync = {};
    m_localization = {};
    m_attack = {};
    m_sinrChecker = {};
    m_signalCache = {};
}

Ptr<AquaSimNetDevice>
AquaSimHelper::Create(Ptr<Node> node, Ptr<AquaSimNetDevice> device) const
{
    NS_LOG_FUNCTION(this << node << device);
    NS_ASSERT_MSG(!m_channel.empty(), "No channel has been set in AquaSimHelper");

    auto eng = m_energy.Create<AquaSimEnergyModel>();
    auto sc = m_signalCache.Create<AquaSimSignalCache>();
    auto sinr = m_sinrChecker.Create<AquaSimThresholdSinrChecker>();
    auto phy = m_phy.Create<AquaSimPhy>();
    auto mac = m_mac.Create<AquaSimMac>();
    auto rot = m_routing.IsTypeIdSet() ? m_routing.Create<AquaSimRouting>() : 0;
    auto sync = m_sync.IsTypeIdSet() ? m_sync.Create<AquaSimSync>() : 0;
    auto loc = m_localization.IsTypeIdSet() ? m_localization.Create<AquaSimLoc>() : 0;
    auto attack = m_attack.IsTypeIdSet() ? m_attack.Create<AquaSimAttack>() : 0;

    phy->SetSignalCache(sc);
    phy->SetSinrChecker(sinr);

    device->SetPhy(phy);
    device->SetChannel(m_channel);
    device->SetEnergyModel(eng);
    device->SetMac(mac);
    device->SetLoc(loc);
    device->SetSync(sync);
    device->SetRouting(rot);
    device->SetAttack(attack);

    // TODO: Create 应该支持地址自定义
    device->SetAddress(AquaSimAddress::Allocate());

    node->AddDevice(device);
    return device;
}

NetDeviceContainer
AquaSimHelper::Install(NodeContainer c) const
{
    NS_ASSERT_MSG(!m_channel.empty(), "No channel has been set in AquaSimHelper");

    NetDeviceContainer devices;
    for (auto node : c)
    {
        Ptr<AquaSimNetDevice> device = CreateObject<AquaSimNetDevice>();
        node->AddDevice(device);

        auto eng = m_energy.Create<AquaSimEnergyModel>();
        auto sc = m_signalCache.Create<AquaSimSignalCache>();
        auto sinr = m_sinrChecker.Create<AquaSimThresholdSinrChecker>();
        auto phy = m_phy.Create<AquaSimPhy>();
        auto mac = m_mac.Create<AquaSimMac>();
        auto rot = m_routing.IsTypeIdSet() ? m_routing.Create<AquaSimRouting>() : 0;
        auto sync = m_sync.IsTypeIdSet() ? m_sync.Create<AquaSimSync>() : 0;
        auto loc = m_localization.IsTypeIdSet() ? m_localization.Create<AquaSimLoc>() : 0;
        auto attack = m_attack.IsTypeIdSet() ? m_attack.Create<AquaSimAttack>() : 0;

        phy->SetSignalCache(sc);
        phy->SetSinrChecker(sinr);

        device->SetPhy(phy);
        device->SetChannel(m_channel);
        device->SetEnergyModel(eng);
        device->SetMac(mac);
        if (loc)
        {
            device->SetLoc(loc);
        }
        if (sync)
        {
            device->SetSync(sync);
        }
        if (rot)
        {
            device->SetRouting(rot);
        }
        if (attack)
        {
            device->SetAttack(attack);
        }

        // TODO: Create 应该支持地址自定义
        device->SetAddress(AquaSimAddress::Allocate());

        devices.Add(device);
    }
    return devices;
}

NetDeviceContainer
AquaSimHelper::Install(Ptr<Node> node) const
{
    return Install(NodeContainer(node));
}

uint64_t
AquaSimHelper::AssignStreams(NetDeviceContainer c, int64_t stream)
{
    int64_t currentStream = stream;
    for (auto device : c)
    {
        auto asDevice = DynamicCast<AquaSimNetDevice>(device);
        if (asDevice)
        {
            currentStream += asDevice->GetPhy()->AssignStreams(currentStream);
            currentStream += asDevice->GetMac()->AssignStreams(currentStream);
            if (asDevice->GetRouting())
            {
                currentStream += asDevice->GetRouting()->AssignStreams(currentStream);
            }
            // TODO: 完善其它模块的AssignStreams调用
        }
    }
    return (currentStream - stream);
}

// WHY: 为什么不是 /DeviceList/0/Phy/* ，感觉现在的写法查找类型会重复啊。
// BUG: 此处需要经过测试，确保路径正确无误
void
AquaSimHelper::EnableAscii(std::ostream& os, uint32_t nodeid, uint32_t deviceid)
{
    Packet::EnablePrinting();
    std::ostringstream oss;

    oss << "/NodeList/" << nodeid << "/DeviceList/" << deviceid << "/$ns3::AquaSimNetDevice/Phy/Rx";
    Config::Connect(oss.str(), MakeBoundCallback(&AsciiPhyRxEvent, &os));

    oss.str("");

    oss << "/NodeList/" << nodeid << "/DeviceList/" << deviceid << "/$ns3::AquaSimNetDevice/Phy/Tx";
    Config::Connect(oss.str(), MakeBoundCallback(&AsciiPhyTxEvent, &os));
}

void
AquaSimHelper::EnableAscii(std::ostream& os, NetDeviceContainer c)
{
    for (auto device : c)
    {
        EnableAscii(os, device->GetNode()->GetId(), device->GetIfIndex());
    }
}

void
AquaSimHelper::EnableAscii(std::ostream& os, NodeContainer n)
{
    NetDeviceContainer devs;
    for (auto node : n)
    {
        for (uint32_t j = 0; j < node->GetNDevices(); ++j)
        {
            devs.Add(node->GetDevice(j));
        }
    }
    EnableAscii(os, devs);
}

void
AquaSimHelper::EnableAsciiAll(std::ostream& os)
{
    EnableAscii(os, NodeContainer::GetGlobal());
}

} // namespace ns3
