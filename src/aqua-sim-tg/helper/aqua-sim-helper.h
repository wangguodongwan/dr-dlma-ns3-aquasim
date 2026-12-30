/*
 * Copyright (c) 2016 University of Connecticut
 * Copyright (c) 2024 Jilin University
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Robert Martin <robert.martin@engr.uconn.edu>
 * 	   	   SpinachAn <anbn22@mails.jlu.edu.cn>
 */
#ifndef AQUA_SIM_HELPER_H
#define AQUA_SIM_HELPER_H

#include "ns3/attribute.h"
#include "ns3/net-device-container.h"
#include "ns3/node-container.h"
#include "ns3/object-factory.h"

#include <string>

namespace ns3
{

class AquaSimChannel;
class AquaSimNetDevice;
class Node;

/**
 * @ingroup aqua-sim
 *
 * @brief A helper to instantiate single AquaSimChannel for each AquaSimNetDevice.
 *
 * If want to use multiple channels will have to make multiple ChannelHelpers.
 */
class AquaSimChannelHelper
{
  public:
    /**
     * @brief Construct a `AquaSimChannelHelper` with standard settings.
     *
     * Default propagation model: `ns3::AquaSimRangePropagation`, noise
     * generator: `ns3::AquaSimConstNoiseGen`, channel: `ns3::AquaSimChannel`
     */
    AquaSimChannelHelper();

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to add
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a propagation model for this channel.
     */
    template <typename... Ts>
    void SetPropagation(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a noise generator for this channel.
     */
    template <typename... Ts>
    void SetNoiseGenerator(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a channel type.
     */
    template <typename... Ts>
    void SetChannel(std::string name, Ts&&... args);

    /**
     * @returns a new channel
     *
     * Create a channel based on the configuration parameters set previously.
     */
    Ptr<AquaSimChannel> Create() const;

    /**
     * Assign a fixed random variable stream number to the random variables
     * used by the channel.  Typically this corresponds to random variables
     * used in the propagation loss models.  Return the number of streams
     * (possibly zero) that have been assigned.
     *
     * @param c NetDeviceContainer of the set of net devices for which the
     *          AquaSimNetDevice should be modified to use fixed streams
     * @param stream first stream index to use
     *
     * @return the number of stream indices assigned by this helper
     */
    int64_t AssignStreams(Ptr<AquaSimChannel> c, int64_t stream);

  private:
    ObjectFactory m_propagation;
    ObjectFactory m_noiseGen;
    ObjectFactory m_channel;
}; // class AquaSimChannelHelper

/**
 * @brief Create and manage lower protocol objects for Aquasim model.
 */
class AquaSimHelper
{
  public:
    // TODO: AquaSimBroadcastMac rename to AquaSimMacBroadcast
    /**
     * Create a aqua protocol helper with standard settings.
     *
     * Default PHY: `ns3::AquaSimPhyCmn`, MAC: `ns3::AquaSimBroadcastMac`,
     * Routing: `ns3::AquaSimStaticRouting`, Energy: `ns3::AquaSimEnergyModel`,
     * Signal: `ns3::AquaSimSignalCacheRange`, SINR: `ns3::AquaSimThresholdSinrChecker`
     */
    AquaSimHelper();

    /**
     * @param channel the channel to associate to this helper
     *
     * Set the channel to be used by the aquasim devices.
     */
    void SetChannel(Ptr<AquaSimChannel> channel);

    /**
     * @tparam Ts \deduced Argument types
     * @param name The name of the channel to associate to this helper
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Set the channel to be used by the aquasim devices.
     */
    template <typename... Ts>
    void SetChannel(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a PHY for this helper.
     */
    template <typename... Ts>
    void SetPhy(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a MAC for this helper.
     */
    template <typename... Ts>
    void SetMac(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a routing for this helper.
     */
    template <typename... Ts>
    void SetRouting(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a energy model for this helper.
     */
    template <typename... Ts>
    void SetEnergyModel(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a sync for this helper.
     */
    template <typename... Ts>
    void SetSync(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a localization for this helper.
     */
    template <typename... Ts>
    void SetLocalization(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a attack model for this helper.
     */
    template <typename... Ts>
    void SetAttackModel(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a signal cache for this helper.
     */
    template <typename... Ts>
    void SetSignalCache(std::string name, Ts&&... args);

    /**
     * @tparam Ts \deduced Argument types
     * @param name the name of the model to set
     * @param [in] args Name and AttributeValue pairs to set.
     *
     * Configure a sinr checker for this helper.
     */
    template <typename... Ts>
    void SetSinrChecker(std::string name, Ts&&... args);

    /**
     * Clear all the settings made by this helper.
     */
    void Clear();

    /**
     * @param node the node on which we wish to create a aquasim protocol stack
     * @param device the device within which this aquasim protocol stack will be created
     * @returns the aquasim device created
     *
     * Create a aquasim protocol stack on the device.
     */
    NS_DEPRECATED("Deprecated after aqua_v1.1: "
                  "Use AquaSimHelper::Install instead.")
    Ptr<AquaSimNetDevice> Create(Ptr<Node> node, Ptr<AquaSimNetDevice> device) const;

    /**
     * @param c the set of nodes on which a aqua device must be created
     * @returns a device container which contains all devices created
     */
    NetDeviceContainer Install(NodeContainer c) const;

    /**
     * @param node the node on which a aqua device must be created
     * @returns a device container which contains all devices created
     */
    NetDeviceContainer Install(Ptr<Node> node) const;

    /**
     * @param c NetDeviceContainer of the set of net devices for which the
     *         AquaSimNetDevice should be modified to use fixed streams
     * @param stream first stream index to use
     * @returns the number of stream indices assigned by this helper
     *
     * Assign a fixed random variable stream number to the random variables
     * used by the model.  Return the number of streams (possibly zero) that
     * have been assigned.
     */
    uint64_t AssignStreams(NetDeviceContainer c, int64_t stream);

    /**
     * @brief Enable ascii tracing of physical layer Tx and Rx events
     *
     * @param os the output stream to which ascii trace is written
     *
     * ns3提供了字符串指定追踪对象状态的方法，该方法允许用户通过配置路
     * 径来追踪特定对象的状态变化，无需获取对象的指针或引用，也无需重新
     * 编译。配置路径大部分时候都和Config名称空间一起使用。Config名称
     * 空间提供了配置对象的属性和连接对象的追踪源的一些便捷函数。以下方
     * 法的核心是`Config::Connect`，它接受一个字符串路径和一个回调函数。
     *
     * 详见Blog https://rainsia.github.io/2018/10/24/ns3-010/
     */
    static void EnableAscii(std::ostream& os, uint32_t nodeid, uint32_t deviceid);
    static void EnableAscii(std::ostream& os, NetDeviceContainer c);
    static void EnableAscii(std::ostream& os, NodeContainer n);
    static void EnableAsciiAll(std::ostream& os);

  private:
    std::vector<Ptr<AquaSimChannel>> m_channel;
    ObjectFactory m_phy;
    ObjectFactory m_mac;
    ObjectFactory m_routing;
    ObjectFactory m_energy;
    ObjectFactory m_sync;
    ObjectFactory m_localization;
    ObjectFactory m_attack;
    ObjectFactory m_sinrChecker;
    ObjectFactory m_signalCache;
}; // class AquaSimHelper

/***************************************************************
 *  Implementation of the templates declared above.
 ***************************************************************/

template <typename... Ts>
void
AquaSimChannelHelper::SetPropagation(std::string name, Ts&&... args)
{
    m_propagation.SetTypeId(name);
    m_propagation.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimChannelHelper::SetNoiseGenerator(std::string name, Ts&&... args)
{
    m_noiseGen.SetTypeId(name);
    m_noiseGen.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimChannelHelper::SetChannel(std::string name, Ts&&... args)
{
    m_channel.SetTypeId(name);
    m_channel.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimHelper::SetPhy(std::string name, Ts&&... args)
{
    m_phy.SetTypeId(name);
    m_phy.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimHelper::SetMac(std::string name, Ts&&... args)
{
    m_mac.SetTypeId(name);
    m_mac.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimHelper::SetRouting(std::string name, Ts&&... args)
{
    m_routing.SetTypeId(name);
    m_routing.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimHelper::SetEnergyModel(std::string name, Ts&&... args)
{
    m_energy.SetTypeId(name);
    m_energy.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimHelper::SetSync(std::string name, Ts&&... args)
{
    m_sync.SetTypeId(name);
    m_sync.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimHelper::SetLocalization(std::string name, Ts&&... args)
{
    m_localization.SetTypeId(name);
    m_localization.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimHelper::SetAttackModel(std::string name, Ts&&... args)
{
    m_attack.SetTypeId(name);
    m_attack.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimHelper::SetSinrChecker(std::string name, Ts&&... args)
{
    m_sinrChecker.SetTypeId(name);
    m_sinrChecker.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimHelper::SetSignalCache(std::string name, Ts&&... args)
{
    m_signalCache.SetTypeId(name);
    m_signalCache.Set(std::forward<Ts>(args)...);
}

template <typename... Ts>
void
AquaSimHelper::SetChannel(std::string name, Ts&&... args)
{
    ObjectFactory channelFactory(name, std::forward<Ts>(args)...);
    m_channel.push_back(channelFactory.Create<AquaSimChannel>());
}

/*
BUG : 等待ns-dev !704 解决, 此处为 NetDeviceContainer 和 NodeContainer 提供临时range-for语法支持
*/
inline auto
begin(const NetDeviceContainer& c)
{
    return c.Begin();
}

inline auto
end(const NetDeviceContainer& c)
{
    return c.End();
}

inline auto
begin(const NodeContainer& c)
{
    return c.Begin();
}

inline auto
end(const NodeContainer& c)
{
    return c.End();
}

} // namespace ns3

#endif /* AQUA_SIM_HELPER_H */
