/*
 * Copyright (c) 2016 University of Connecticut
 * Copyright (c) 2025 Jilin University
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Robert Martin <robert.martin@engr.uconn.edu>
 * 	   	   SpinachAn <anbn22@mails.jlu.edu.cn>
 */

#ifndef AQUA_SIM_NET_DEVICE_H
#define AQUA_SIM_NET_DEVICE_H

namespace ns3
{
// early declare for aqua-sim-mac sake
enum TransStatus
{
    SLEEP,
    NIDLE,
    SEND,
    RECV,
    NSTATUS,
    DISABLE
};
} // namespace ns3

#include "aqua-sim-address.h"
#include "aqua-sim-attack-model.h"
#include "aqua-sim-energy-model.h"
#include "aqua-sim-localization.h"
#include "aqua-sim-mac.h"
#include "aqua-sim-phy.h"
#include "aqua-sim-routing.h"
#include "aqua-sim-synchronization.h"
#include "ndn/named-data.h"

#include "ns3/net-device.h"
#include "ns3/random-variable-stream.h"
#include "ns3/vector.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace ns3
{

class AquaSimPhy;
class AquaSimMac;
class AquaSimLoc;
class AquaSimSync;
class AquaSimAttack;
class AquaSimRouting;
class AquaSimChannel;

class AquaSimEnergyModel;
class NamedData;

/**
 * @ingroup aqua-sim
 *
 * @brief Underwater NetDevice structure. Including UW-Routing, Mac, Phy,
 * and connected channel(s).
 *
 * Ported from UWSN Lab's Aqua-Sim on NS-2. Expanded with more modules.
 * Simplified lots of useless functions.
 */
class AquaSimNetDevice : public NetDevice
{
  public:
    /**
     * @brief Get the type ID.
     * @return the object TypeId
     */
    static TypeId GetTypeId();

    AquaSimNetDevice();
    ~AquaSimNetDevice() override;

    // delete copy constructor and assignment operator to avoid misuse
    AquaSimNetDevice(const AquaSimNetDevice& o) = delete;
    AquaSimNetDevice& operator=(const AquaSimNetDevice&) = delete;

    /* ********** protocol and module setters ********** */
    /**
     * @param loc Localization module to use
     */
    void SetLoc(const Ptr<AquaSimLoc> loc);
    /**
     * @param mac MAC layer to use
     */
    void SetMac(const Ptr<AquaSimMac> mac);
    // TODO: This function will remove in the future version
    NS_DEPRECATED(
        "Deprecated after aqua_v1.1: "
        "Use SetMac(const Ptr<>), SetSync(const Ptr<>) and SetLoc(const Ptr<>) seperately instead.")
    void SetMac(const Ptr<AquaSimMac> mac, Ptr<AquaSimSync> sync, Ptr<AquaSimLoc> loc = nullptr);
    /**
     * @param phy PHY layer to use
     */
    void SetPhy(const Ptr<AquaSimPhy> phy);
    /**
     * @param sync Synchronization module to use
     */
    void SetSync(const Ptr<AquaSimSync> sync);
    /**
     * @param attack Attack module to use
     */
    void SetAttack(const Ptr<AquaSimAttack> attack);
    /**
     * @param routing Routing protocol to use
     */
    void SetRouting(const Ptr<AquaSimRouting> routing);
    /**
     * @param energyModel Energy model to use
     * TODO: energy model helper not supported yet
     */
    void SetEnergyModel(const Ptr<AquaSimEnergyModel> energyModel);

    /* ********** protocol and module getters ********** */
    /**
     * @return PHY layer in use
     */
    Ptr<AquaSimPhy> GetPhy() const;
    /**
     * @return Localization module in use
     */
    Ptr<AquaSimLoc> GetLoc() const;
    /**
     * @return MAC layer in use
     */
    Ptr<AquaSimMac> GetMac() const;
    /**
     * @return Synchronization module in use
     */
    Ptr<AquaSimSync> GetSync() const;
    /**
     * @return Attack module in use
     */
    Ptr<AquaSimAttack> GetAttack() const;
    /**
     * @return Routing protocol in use
     */
    Ptr<AquaSimRouting> GetRouting() const;
    /**
     * @return Energy model in use
     */
    Ptr<AquaSimEnergyModel> GetEnergyModel() const;

    /* ********** inherited from NetDevice ********** */
    void SetIfIndex(const uint32_t index) override;
    uint32_t GetIfIndex() const override;
    Ptr<Channel> GetChannel() const override;
    void SetAddress(Address address) override;
    Address GetAddress() const override;
    bool SetMtu(const uint16_t mtu) override;
    uint16_t GetMtu() const override;
    bool IsLinkUp() const override;
    void AddLinkChangeCallback(Callback<void> callback) override;
    bool IsBroadcast() const override;
    Address GetBroadcast() const override;
    bool IsMulticast() const override;
    Address GetMulticast(Ipv4Address multicastGroup) const override;
    Address GetMulticast(Ipv6Address addr) const override;
    bool IsBridge() const override;
    bool IsPointToPoint() const override;
    bool Send(Ptr<Packet> packet, const Address& dest, uint16_t protocolNumber) override;
    bool SendFrom(Ptr<Packet> packet,
                  const Address& source,
                  const Address& dest,
                  uint16_t protocolNumber) override;
    Ptr<Node> GetNode() const override;
    void SetNode(Ptr<Node> node) override;
    bool NeedsArp() const override;
    void SetReceiveCallback(ReceiveCallback cb) override;
    void SetPromiscReceiveCallback(PromiscReceiveCallback cb) override;
    bool SupportsSendFrom() const override;

    // Other methods
    bool IsAttacker() const;
    Vector GetPosition() const;

    // for cluster and contrast (mac)
    void PushMember(int member);
    std::vector<int> GetMember();
    void SetClusterSend(int c);
    int GetClusterSend();
    void SetClusterHead(int _clusterhead);
    int GetClusterHead();

    // for sink node
    int ClearSinkStatus();
    int SetSinkStatus();
    int GetSinkStatus() const;

    // for RMAC
    inline bool CarrierSense()
    {
        return m_carrierSense;
    }

    inline void ResetCarrierSense()
    {
        m_carrierSense = false;
    }

    inline void SetCarrierSense(bool f)
    {
        m_carrierSense = f;
        m_carrierId = f;
    }

    inline bool CarrierId()
    {
        return m_carrierId;
    }

    inline void ResetCarrierId()
    {
        m_carrierId = false;
    }

    // for channel
    void SetChannel(Ptr<AquaSimChannel> channel);
    void SetChannel(std::vector<Ptr<AquaSimChannel>> channel); // for multi-channel support
    Ptr<AquaSimChannel> DoGetChannel(int channelId = 0) const;

    // for ndn
    void SetNamedData(Ptr<NamedData> ndn);
    Ptr<NamedData> GetNamedData();

    // for helper
    void ConnectLayers();
    void SendUp(Ptr<Packet> p);

    // for UNKNOWN
    inline bool FailureStatus()
    {
        return m_failureStatus;
    }

    // ? 拿来干什么呢
    inline double FailurePro()
    {
        return m_failurePro;
    }

    inline double FailureStatusPro()
    {
        return m_failureStatusPro;
    }

    void SetTransmissionStatus(TransStatus status);
    TransStatus GetTransmissionStatus();

    int TotalSentPkts()
    {
        return m_totalSentPkts;
    }

  protected:
    void DoDispose() override;
    void DoInitialize() override;

    void GenerateFailure();

  private:
    // int frequency;
    int cluster_send;

    /**
     * Complete the configuration of this AquaSimNetDevice by
     * connecting all lower components (e.g. PHY, MAC, Routing) together.
     */
    void CompleteConfig();

    /**
     * Implementation of send packet method.
     *
     * @param packet packet sent from upper layers
     * @param source source address (if provided)
     * @param dest destination address
     * @param protocolNumber type of payload contained in this packet
     * @returns true if successful, false otherwise
     */
    bool DoSend(Ptr<Packet> packet,
                std::optional<Address> source,
                const Address& dest,
                uint16_t protocolNumber);

    Ptr<AquaSimPhy> m_phy;            //!< PHY layer
    Ptr<AquaSimMac> m_mac;            //!< MAC layer
    Ptr<AquaSimLoc> m_macLoc;         //!< Localization module
    Ptr<AquaSimSync> m_macSync;       //!< Synchronization module
    Ptr<AquaSimRouting> m_routing;    //!< Routing protocol
    Ptr<AquaSimAttack> m_attackModel; //!< Attack model
    using AquaSimChannelList = std::vector<Ptr<AquaSimChannel>>;
    AquaSimChannelList m_channel; //!< Connected channel(s)
    Ptr<Node> m_node;             //!< Node this device is associated with

    Ptr<AquaSimEnergyModel> m_energyModel;
    Ptr<UniformRandomVariable> m_uniformRand;
    Ptr<NamedData> m_ndn;
    NetDevice::PromiscReceiveCallback m_promiscRx;
    NetDevice::ReceiveCallback m_forwardUp;
    int clusterhead = 0;
    std::vector<int> Members;

    bool m_attacker;
    bool m_configComplete;

    /*
     * From AquaSimNode
     */
    TransStatus m_transStatus;
    // double m_statusChangeTime{0.0}; // the time when changing m_preTransStatus to m_transStatus

    int m_sinkStatus{0};            // 1: sink node, 0: normal node
    bool m_failureStatus{false};    // true if node fails, false otherwise
    double m_failurePro{0.0};       // added by peng xie
    double m_failureStatusPro{0.0}; // added by peng xie

    bool m_carrierSense;
    bool m_carrierId;

    uint32_t m_ifIndex; //!< Interface index (from NetDevice)
    uint16_t m_mtu;     //!< MTU size (not determined yet)

    int m_totalSentPkts;
    // XXX remove counters
};

// class AquaSimNetDevice

} // namespace ns3

#endif /* AQUA_SIM_NET_DEVICE_H */
