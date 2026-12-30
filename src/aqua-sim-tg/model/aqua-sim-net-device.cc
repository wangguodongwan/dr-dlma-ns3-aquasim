/*
 * Copyright (c) 2016 University of Connecticut
 * Copyright (c) 2025 Jilin University
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Robert Martin <robert.martin@engr.uconn.edu>
 * 	   	   SpinachAn <anbn22@mails.jlu.edu.cn>
 */

#include "aqua-sim-net-device.h"

#include "aqua-sim-channel.h"
#include "aqua-sim-trailer.h"

#include "ns3/log.h"
#include "ns3/pointer.h"

#include <iostream>
#include <utility>

// TODO: 重新理顺 AquaSimNetDevice 内部协议模块上下行链接关系, 配置顺序解耦

namespace ns3
{
NS_LOG_COMPONENT_DEFINE("AquaSimNetDevice");
NS_OBJECT_ENSURE_REGISTERED(AquaSimNetDevice);

TypeId
AquaSimNetDevice::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::AquaSimNetDevice")
            .SetParent<NetDevice>()
            .AddConstructor<AquaSimNetDevice>()
            .AddAttribute("Phy",
                          "The PHY layer attached to this device.",
                          PointerValue(),
                          MakePointerAccessor(&AquaSimNetDevice::GetPhy, &AquaSimNetDevice::SetPhy),
                          MakePointerChecker<AquaSimPhy>())
            .AddAttribute(
                "Mac",
                "The MAC layer attached to this device.",
                PointerValue(),
                MakePointerAccessor(&AquaSimNetDevice::GetMac,
                                    static_cast<void (AquaSimNetDevice::*)(Ptr<AquaSimMac>)>(
                                        &AquaSimNetDevice::SetMac)),
                MakePointerChecker<AquaSimMac>())
            .AddAttribute(
                "Routing",
                "The Routing layer attached to this device.",
                PointerValue(),
                MakePointerAccessor(&AquaSimNetDevice::GetRouting, &AquaSimNetDevice::SetRouting),
                MakePointerChecker<AquaSimRouting>())
            .AddAttribute("Localization",
                          "The Localization module attached to this device.",
                          PointerValue(),
                          MakePointerAccessor(&AquaSimNetDevice::GetLoc, &AquaSimNetDevice::SetLoc),
                          MakePointerChecker<AquaSimLoc>())
            .AddAttribute(
                "Sync",
                "The Synchronization module attached to this device.",
                PointerValue(),
                MakePointerAccessor(&AquaSimNetDevice::GetSync, &AquaSimNetDevice::SetSync),
                MakePointerChecker<AquaSimSync>())
            .AddAttribute(
                "Attack",
                "The Attack module attached to this device.",
                PointerValue(),
                MakePointerAccessor(&AquaSimNetDevice::GetAttack, &AquaSimNetDevice::SetAttack),
                MakePointerChecker<AquaSimAttack>())
            // TODO: MTU 属性值范围待确认
            .AddAttribute(
                "Mtu",
                "Maximum Transmission Unit of modem.",
                UintegerValue(1500),
                MakeUintegerAccessor(&AquaSimNetDevice::SetMtu, &AquaSimNetDevice::GetMtu),
                MakeUintegerChecker<uint16_t>(1, 1500))
            /*.AddAttribute ("Channel", "The Channel layer attached to this device.",
             PointerValue (),
             MakePointerAccessor (&AquaSimNetDevice::DoGetChannel, &AquaSimNetDevice::SetChannel),
             MakePointerChecker<AquaSimChannel>())*/
            //.AddAttribute ("App", "The App layer attached to this device.",
            // PointerValue (&AquaSimNetDevie::m_app),
            // MakePointerAccessor (&AquaSimNetDevice::GetApp, &AquaSimNetDevice::SetApp),
            // MakePointerChecker<AquaSimApp>())
            .AddAttribute("SetFailureStatus",
                          "Set node failure status. Default false.",
                          BooleanValue(0),
                          MakeBooleanAccessor(&AquaSimNetDevice::m_failureStatus),
                          MakeBooleanChecker())
            .AddAttribute("SetFailureStatusPro",
                          "Set node failure status pro.",
                          DoubleValue(0),
                          MakeDoubleAccessor(&AquaSimNetDevice::m_failureStatusPro),
                          MakeDoubleChecker<double>())
            .AddAttribute("SetFailurePro",
                          "Set node failure pro.",
                          DoubleValue(0),
                          MakeDoubleAccessor(&AquaSimNetDevice::m_failurePro),
                          MakeDoubleChecker<double>())
            .AddAttribute("SinkStatus",
                          "Set the sink's status, int value.",
                          IntegerValue(0),
                          MakeIntegerAccessor(&AquaSimNetDevice::m_sinkStatus),
                          MakeIntegerChecker<int>());
    return tid;
}

AquaSimNetDevice::AquaSimNetDevice()
    : NetDevice(),
      m_configComplete(false),
      m_carrierSense(false),
      m_carrierId(false),
      m_ifIndex(0),
      m_mtu(1500),
      m_totalSentPkts(0)
{
    NS_LOG_FUNCTION_NOARGS();
    m_transStatus = NIDLE;
    m_attacker = false;
}

AquaSimNetDevice::~AquaSimNetDevice()
{
    NS_LOG_FUNCTION_NOARGS();
}

void
AquaSimNetDevice::DoDispose()
{
    NS_LOG_FUNCTION_NOARGS();
    // ? device一定会搭载phy, 如果phy为nullptr, 是否要报错?
    if (m_phy)
    {
        m_phy->Dispose();
        m_phy = nullptr;
    }
    if (m_mac)
    {
        m_mac->Dispose();
        m_mac = nullptr;
    }
    if (m_macSync)
    {
        m_macSync->Dispose();
        m_macSync = nullptr;
    }
    if (m_macLoc)
    {
        m_macLoc->Dispose();
        m_macLoc = nullptr;
    }
    if (m_routing)
    {
        m_routing->Dispose();
        m_routing = nullptr;
    }
    if (m_attackModel)
    {
        m_attackModel->Dispose();
        m_attackModel = nullptr;
    }
    if (m_node)
    {
        m_node = nullptr;
    }
    if (m_uniformRand)
    {
        m_uniformRand = nullptr;
    }
    // TODO: 能量模块待统一行为后移除
    if (m_energyModel)
    {
        // m_energyModel->Dispose();
        m_energyModel = nullptr;
    }
    if (m_ndn)
    {
        // ? 不知道ndn模块是否需要在device内Dispose()
        // m_ndn->Dispose();
        m_ndn = nullptr;
    }
    for (auto& channel_ptr : m_channel)
    {
        channel_ptr = nullptr;
    }
    NetDevice::DoDispose();
}

void
AquaSimNetDevice::DoInitialize()
{
    NS_ASSERT_MSG(m_phy, "AquaSimNetDevice::DoInitialize: m_phy is nullptr");
    NS_ASSERT_MSG(m_mac, "AquaSimNetDevice::DoInitialize: m_mac is nullptr");

    auto initIf = [](const auto& obj) {
        if (obj)
        {
            obj->Initialize();
        }
    };
    initIf(m_phy);
    initIf(m_mac);
    initIf(m_routing);
    initIf(m_energyModel);
    initIf(m_attackModel);
    initIf(m_macLoc);
    initIf(m_macSync);
    // channel?
    NetDevice::DoInitialize();
}

void
AquaSimNetDevice::CompleteConfig()
{
    if (m_configComplete)
    {
        return;
    }
    // 最小可配置要求: PHY & MAC
    auto EnableConnectLayers = [this]() -> bool {
        if (m_channel.empty())
        {
            return false;
        }
        if (!m_phy)
        {
            return false;
        }
        if (!m_mac)
        {
            return false;
        }
        return true;
    };
    if (!EnableConnectLayers())
    {
        return;
    }

    ConnectLayers();
    m_configComplete = true;
}

void
AquaSimNetDevice::ConnectLayers()
{
    // 1. 信道绑定
    if (m_phy && !m_channel.empty())
    {
        m_phy->SetChannel(m_channel);
        m_phy->GetSignalCache()->SetNoiseGen(m_channel.at(0)->GetNoiseGen());
        NS_LOG_DEBUG("Channel <- Phy layers Connected");
    }

    // 2. Phy/Mac/Routing 互联
    if (m_phy && m_mac)
    {
        // m_mac->SetPhy(m_phy);
        NS_LOG_DEBUG("Phy <- Mac layers Connected");
    }
    if (m_mac && m_routing)
    {
        m_routing->SetMac(m_mac);
        NS_LOG_DEBUG("Mac <- Routing layers Connected");
    }

    // 3. Sync/Loc/Attack 绑定
    // TODO
}

void
AquaSimNetDevice::SetLoc(const Ptr<AquaSimLoc> loc)
{
    if (!loc)
    {
        NS_LOG_WARN("Null pointer provided to SetLoc in AquaSimNetDevice");
        return;
    }
    if (m_macLoc)
    {
        NS_LOG_ERROR("Do not allow overwriting existing Localization module in AquaSimNetDevice");
        return;
    }
    m_macLoc = loc;
    loc->SetDevice(this);
}

void
AquaSimNetDevice::SetMac(const Ptr<AquaSimMac> mac)
{
    if (!mac)
    {
        NS_LOG_WARN("Null pointer provided to SetMac in AquaSimNetDevice");
        return;
    }
    if (m_mac)
    {
        NS_LOG_ERROR("Do not allow overwriting existing MAC layer in AquaSimNetDevice");
        return;
    }
    m_mac = mac;
    mac->SetDevice(this);
    m_configComplete = false;
    CompleteConfig();
}

void
AquaSimNetDevice::SetMac(const Ptr<AquaSimMac> mac, Ptr<AquaSimSync> sync, Ptr<AquaSimLoc> loc)
{
    // ? 这里条件判断似乎有问题，所以删去
    // if (!m_mac)
    // {
    //     NS_LOG_WARN("NetDevice could not set mac layer (" << m_mac << ")");
    //     return;
    // }
    // currently only supporting single layer per net device
    SetMac(mac);
    if (sync)
    {
        // sync = CreateObject<AquaSimSync>();
        m_macSync = sync;
        sync->SetDevice(Ptr<AquaSimNetDevice>(this));
    }
    if (loc)
    {
        // loc = CreateObject<AquaSimRBLocalization>();
        m_macLoc = loc;
        loc->SetDevice(Ptr<AquaSimNetDevice>(this));
    }
    CompleteConfig();
}

void
AquaSimNetDevice::SetPhy(const Ptr<AquaSimPhy> phy)
{
    if (!phy)
    {
        NS_LOG_WARN("Null pointer provided to SetPhy in AquaSimNetDevice");
        return;
    }
    if (m_phy)
    {
        NS_LOG_ERROR("Do not allow overwriting existing PHY layer in AquaSimNetDevice");
        return;
    }
    m_phy = phy;
    phy->SetDevice(this);
    m_configComplete = false;
    CompleteConfig();
}

void
AquaSimNetDevice::SetSync(const Ptr<AquaSimSync> sync)
{
    if (!sync)
    {
        NS_LOG_WARN("Null pointer provided to SetSync in AquaSimNetDevice");
        return;
    }
    if (m_macSync)
    {
        NS_LOG_ERROR("Do not allow overwriting existing Sync module in AquaSimNetDevice");
        return;
    }
    m_macSync = sync;
    sync->SetDevice(this);
}

void
AquaSimNetDevice::SetAttack(const Ptr<AquaSimAttack> attackModel)
{
    if (!attackModel)
    {
        NS_LOG_WARN("Null pointer provided to SetAttack in AquaSimNetDevice");
        return;
    }
    if (m_attackModel)
    {
        NS_LOG_ERROR("Do not allow overwriting existing Attack Model in AquaSimNetDevice");
        return;
    }
    m_attackModel = attackModel;
    m_attacker = true;
    attackModel->SetDevice(this);
}

void
AquaSimNetDevice::SetRouting(const Ptr<AquaSimRouting> routing)
{
    if (!routing)
    {
        NS_LOG_WARN("Null pointer provided to SetRouting in AquaSimNetDevice");
        return;
    }
    if (m_routing)
    {
        NS_LOG_ERROR("Do not allow overwriting existing Routing layer in AquaSimNetDevice");
        return;
    }
    m_routing = routing;
    routing->SetDevice(this);
    m_configComplete = false;
    CompleteConfig();
}

void
AquaSimNetDevice::SetEnergyModel(const Ptr<AquaSimEnergyModel> energyModel)
{
    if (!energyModel)
    {
        NS_LOG_WARN("Null pointer provided to SetEnergyModel in AquaSimNetDevice");
        return;
    }
    if (m_energyModel)
    {
        NS_LOG_ERROR("Do not allow overwriting existing Energy Model in AquaSimNetDevice");
        return;
    }
    m_energyModel = energyModel;
    energyModel->SetDevice(this);
}

Ptr<AquaSimPhy>
AquaSimNetDevice::GetPhy() const
{
    return m_phy;
}

Ptr<AquaSimLoc>
AquaSimNetDevice::GetLoc() const
{
    return m_macLoc;
}

Ptr<AquaSimMac>
AquaSimNetDevice::GetMac() const
{
    return m_mac;
}

Ptr<AquaSimSync>
AquaSimNetDevice::GetSync() const
{
    return m_macSync;
}

Ptr<AquaSimAttack>
AquaSimNetDevice::GetAttack() const
{
    return m_attackModel;
}

Ptr<AquaSimRouting>
AquaSimNetDevice::GetRouting() const
{
    return m_routing;
}

Ptr<AquaSimEnergyModel>
AquaSimNetDevice::GetEnergyModel() const
{
    return m_energyModel;
}

/****************************
 * inherited from NetDevice *
 ****************************/

void
AquaSimNetDevice::SetIfIndex(const uint32_t index)
{
    m_ifIndex = index;
}

uint32_t
AquaSimNetDevice::GetIfIndex() const
{
    return m_ifIndex;
}

Ptr<Channel>
AquaSimNetDevice::GetChannel() const
{
    // Note: Only single channel supported currently
    return DoGetChannel(0);
}

void
AquaSimNetDevice::SetAddress(Address address)
{
    m_mac->SetAddress(AquaSimAddress::ConvertFrom(address));
}

Address
AquaSimNetDevice::GetAddress() const
{
    return m_mac->GetAddress();
}

bool
AquaSimNetDevice::SetMtu(const uint16_t mtu)
{
    // TODO: 需要确定MTU的范围
    NS_LOG_ERROR("Not Supported SetMtu Currently!");
    //// m_mtu = mtu;
    return false;
}

uint16_t
AquaSimNetDevice::GetMtu() const
{
    return m_mtu;
}

bool
AquaSimNetDevice::IsLinkUp() const
{
    return bool(m_phy);
}

void
AquaSimNetDevice::AddLinkChangeCallback(Callback<void> callback)
{
    NS_LOG_ERROR("Not Supported Link Change Currently!");
}

bool
AquaSimNetDevice::IsBroadcast() const
{
    return true;
}

Address
AquaSimNetDevice::GetBroadcast() const
{
    return AquaSimAddress::GetBroadcast();
}

bool
AquaSimNetDevice::IsMulticast() const
{
    // Underwater multicast is equivalent to broadcast
    return true;
}

Address
AquaSimNetDevice::GetMulticast(Ipv4Address multicastGroup) const
{
    NS_LOG_DEBUG("Multicast in AquaSimNetDevice treated as broadcast");
    return AquaSimAddress::GetBroadcast();
}

Address
AquaSimNetDevice::GetMulticast(Ipv6Address addr) const
{
    NS_LOG_DEBUG("Multicast in AquaSimNetDevice treated as broadcast");
    return AquaSimAddress::GetBroadcast();
}

bool
AquaSimNetDevice::IsBridge() const
{
    return false;
}

bool
AquaSimNetDevice::IsPointToPoint() const
{
    return false;
}

bool
AquaSimNetDevice::Send(Ptr<Packet> packet, const Address& dest, uint16_t protocolNumber)
{
    NS_LOG_FUNCTION(this << packet << dest << protocolNumber);
    return DoSend(packet, std::nullopt, dest, protocolNumber);
}

bool
AquaSimNetDevice::SendFrom(Ptr<Packet> packet,
                           const Address& source,
                           const Address& dest,
                           uint16_t protocolNumber)
{
    NS_LOG_FUNCTION(this << packet << source << dest << protocolNumber);
    if (!SupportsSendFrom())
    {
        NS_LOG_ERROR("Device at" << AquaSimAddress::ConvertFrom(GetAddress())
                                 << " does not support SendFrom");
        return false;
    }
    return DoSend(packet, source, dest, protocolNumber);
}

bool
AquaSimNetDevice::DoSend(Ptr<Packet> packet,
                         std::optional<Address> source,
                         const Address& dest,
                         uint16_t protocolNumber)
{
    NS_LOG_FUNCTION(this << packet << source.value_or(Address()) << dest << protocolNumber);

    m_totalSentPkts++; // debugging

    if (m_ndn)
    {
        // ! NDN功能暂时放弃维护
        NS_LOG_UNCOND("NDN module in AquaSimNetDevice is temporarily abandoned");
        return m_ndn->Recv(packet);
    }

    // TODO: 路由时间戳，之后改为deviceFromUpperStampTag，剥离出去
    AquaSimTrailer ast;
    packet->RemoveTrailer(ast);
    ast.SetRouteTxTime(Simulator::Now());
    packet->AddTrailer(ast);

    if (m_routing)
    {
        // * 如果初始化配置完整，路由应当连接了MAC层，这里不再重复连接MAC层
        NS_LOG_INFO("Device " << AquaSimAddress::ConvertFrom(GetAddress())
                              << " sending packet to Routing");
        return m_routing->TxProcess(packet, dest, protocolNumber);
    }
    else if (m_mac)
    {
        NS_LOG_INFO("Device " << AquaSimAddress::ConvertFrom(GetAddress())
                              << " sending packet to Mac");
        return m_mac->TxProcess(packet);
    }
    // else if (m_phy)
    // {
    //     NS_LOG_INFO("Device " << AquaSimAddress::ConvertFrom(GetAddress())
    //                           << " sending packet to Phy");
    //     return m_phy->PktTransmit(packet);
    // }
    else
    {
        NS_LOG_WARN("Routing/Mac layers are not attached to this device. Can not send.");
    }
    return false;
}

Ptr<Node>
AquaSimNetDevice::GetNode() const
{
    return m_node;
}

void
AquaSimNetDevice::SetNode(Ptr<Node> node)
{
    m_node = node;
}

bool
AquaSimNetDevice::NeedsArp() const
{
    return false;
}

void
AquaSimNetDevice::SetReceiveCallback(ReceiveCallback cb)
{
    NS_LOG_ERROR("RecvCallback not Supported");
    m_forwardUp = cb;
}

void
AquaSimNetDevice::SetPromiscReceiveCallback(PromiscReceiveCallback cb)
{
    // TODO: 下层如何设置使其能将侦听的其它数据包上报给上层?
    NS_LOG_ERROR("PromiscRecvCallback not Supported");
    m_promiscRx = cb;
    // Other code ...
}

bool
AquaSimNetDevice::SupportsSendFrom() const
{
    return false;
    /**
     * TODO: 未实现
     * ? 这是一个预设，我不确定该设计是否符合实际需求。
     * AquaSim的MAC和Routing采用统一地址，由Routing持有源地址，MAC持有单跳中继。
     * 所以无需考虑二层桥/三层路由的区别，对于正常协议栈来说，没有修改源地址的需求。
     *
     * 所以SendFrom只用于特殊需求的场景，比如攻击模块伪造源地址发送数据包等。
     */
    // return bool(m_attack);
}

/********************************
 * inherited from NetDevice end *
 ********************************/

bool
AquaSimNetDevice::IsAttacker() const
{
    return m_attacker;
}

void
AquaSimNetDevice::PushMember(int member)
{
    Members.push_back(member);
}

std::vector<int>
AquaSimNetDevice::GetMember()
{
    return Members;
}

void
AquaSimNetDevice::SetClusterSend(int c)
{
    cluster_send = c;
}

int
AquaSimNetDevice::GetClusterSend()
{
    return cluster_send;
}

void
AquaSimNetDevice::SetClusterHead(int _clusterhead)
{
    clusterhead = _clusterhead;
}

int
AquaSimNetDevice::GetClusterHead()
{
    return clusterhead;
}

int
AquaSimNetDevice::ClearSinkStatus()
{
    m_sinkStatus = 0;
    return 0;
}

int
AquaSimNetDevice::SetSinkStatus()
{
    m_sinkStatus = 1;
    return 0;
}

int
AquaSimNetDevice::GetSinkStatus() const
{
    return m_sinkStatus;
}

Vector
AquaSimNetDevice::GetPosition() const
{
    return GetNode()->GetObject<MobilityModel>()->GetPosition();
}

void
AquaSimNetDevice::SetChannel(Ptr<AquaSimChannel> channel)
{
    NS_LOG_FUNCTION_NOARGS();
    NS_ASSERT_MSG(channel, "provided channel pointer is null");
    channel->AddDevice(Ptr<AquaSimNetDevice>(this));
    m_channel.push_back(channel);
    CompleteConfig();
}

void
AquaSimNetDevice::SetChannel(std::vector<Ptr<AquaSimChannel>> channel)
{
    NS_LOG_FUNCTION("channel size: " << channel.size());
    NS_ASSERT_MSG(!channel.empty(), "provided channel vector is empty");

    for (unsigned i = 0; i < channel.size(); i++)
    {
        channel.at(i)->AddDevice(Ptr<AquaSimNetDevice>(this));
    }
    m_channel = channel;
    CompleteConfig();
}

Ptr<AquaSimChannel>
AquaSimNetDevice::DoGetChannel(int channelId) const
{
    return m_channel.at(channelId);
}

void
AquaSimNetDevice::SetNamedData(Ptr<NamedData> ndn)
{
    m_ndn = ndn;
}

Ptr<NamedData>
AquaSimNetDevice::GetNamedData()
{
    return m_ndn;
}

/*
 void
 AquaSimNetDevice::SetApp (Ptr<AquaSimApp> app)
 {
 m_app = app;
 CompleteConfig ();
 }
 */
/*
 AquaSimNetDevice::GetApp ()
 {
 return m_app;
 }
 */

void
AquaSimNetDevice::GenerateFailure()
{
    double error_pro = m_uniformRand->GetValue();
    if (error_pro < m_failureStatusPro)
    {
        m_failureStatus = true;
    }
}

void
AquaSimNetDevice::SetTransmissionStatus(TransStatus status)
{
    // unless going through mac layers power on/off switch, we shoudn't wake up a sleeping device.
    if (GetTransmissionStatus() == SLEEP && !m_phy->IsPoweredOn())
    {
        m_mac->PowerOff();
        return;
    }

    m_transStatus = status;

    if (!m_mac->SendQueueEmpty())
    {
        std::pair<Ptr<Packet>, TransStatus> sendPacket = m_mac->SendQueuePop();
        m_mac->SendDown(sendPacket.first, sendPacket.second);
    }
}

TransStatus
AquaSimNetDevice::GetTransmissionStatus()
{
    return m_transStatus;
}

void
AquaSimNetDevice::SendUp(Ptr<Packet> p)
{
    NS_LOG_UNCOND("----- AquaSimNetDevice address: " << GetAddress() << " send up packet -----");

    uint16_t protocolNumber = 0;

    // TODO: sendup 需注明源地址和目的地址，当前接口不支持，需统一各层sendup接口，建议改为forwardup
    // TODO: callback 第三个参数是 from，应该为数据来源地址，目前无法提供，先用本节点地址代替
    // TODO: 包默认应m_forwardUp上传而非m_promiscRx，当前AquaSimSocket注册promisc为true，原因未知

    if (!m_promiscRx.IsNull())
    {
        m_promiscRx(this, p, protocolNumber, GetAddress(), GetAddress(), NetDevice::PacketType(0));
    }
    else
    {
        NS_LOG_WARN("AquaSimNetDevice::SendUp(): XXReceiveCallback is null, dropping packet");
    }
}

} // namespace ns3
