/*
 * Copyright (c) 2016 University of Connecticut
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Robert Martin <robert.martin@engr.uconn.edu>
 */

#ifndef AQUA_SIM_ROUTING_H
#define AQUA_SIM_ROUTING_H

#include "aqua-sim-address.h"
#include "aqua-sim-net-device.h"

#include "ns3/address.h"
#include "ns3/nstime.h"
#include "ns3/object.h"
#include "ns3/packet.h"
#include "ns3/traced-value.h"

namespace ns3
{

class AquaSimMac;

/**
 * @ingroup aqua-sim-ng
 *
 * @brief Base class for underwater routing. Consists of basic routing components,
 * setters/getters, and send up/down to other layers.
 */
class AquaSimRouting : public Object
{
  public:
    /**
     * @brief get the type ID
     * @return the object TypeId
     */
    static TypeId GetTypeId();

    AquaSimRouting();
    ~AquaSimRouting() override;

    /**
     * @brief Attach the routing object to its owning net device.
     * @param device Device that hosts this routing protocol.
     */
    void SetDevice(Ptr<AquaSimNetDevice> device);
    /**
     * @brief Attach the routing object to the MAC used for transmission.
     * @param mac MAC layer used by this routing protocol.
     */
    void SetMac(Ptr<AquaSimMac> mac);
    /**
     * @brief Get the net device this routing protocol is attached to.
     * @return the net device 
     */
    Ptr<AquaSimNetDevice> GetDevice() const;
    /**
     * @brief Get the MAC used for transmission.
     * @return the MAC layer used by this routing protocol.
     */
    Ptr<AquaSimMac> GetMac() const;

    /**
     * @brief Process a packet received from the lower layer.
     * @param packet the packet received from the lower layer
     * @param dest the destination address of the packet
     * @param protocolNumber the protocol number of the packet
     * @return true if the packet is processed successfully, false otherwise
     */
    virtual bool Recv(Ptr<Packet> packet, const Address& dest, uint16_t protocolNumber) = 0;
    /**
     * @brief Process a packet to be sent to the lower layer.
     * @param packet the packet to be sent to the lower layer
     * @param dest the destination address of the packet
     * @param protocolNumber the protocol number of the packet
     * @return true if the packet is processed successfully, false otherwise
     */
    virtual bool TxProcess(Ptr<Packet> packet, const Address& dest, uint16_t protocolNumber) = 0;

    /**
     * @return the number of packets sent up to upper layers
     */
    int SendUpPktCount()
    {
        return m_sendUpPktCount;
    }

    /**
     * @return the number of packets received from lower layers
     * ! Useless now
     */
    int TrafficInPkts()
    {
        return trafficPktsTrace.Get();
    }

    /**
     * @return the number of bytes received from lower layers
     * ! Useless now
     */
    int TrafficInBytes()
    {
        return trafficBytesTrace.Get();
    }

    // int TrafficInBytes(bool trafficBytesTrace);

    /**
     * @brief Unknown, maybe for DDoS
     * @param collection a vector of strings representing the internal data to assign
     */
    virtual void AssignInternalData(std::vector<std::string> collection);
    /**
     * @brief Unknown, maybe for DDoS
     * @param collection a vector of strings representing the known data paths to assign
     */
    virtual void AssignInternalDataPath(std::vector<std::string> collection);

    /**
     * Assign a fixed random variable stream number to the random variables
     * used by this model.  Return the number of streams (possibly zero) that
     * have been assigned.
     *
     * @param stream first stream index to use
     * @return the number of stream indices assigned by this model
     */
    virtual int64_t AssignStreams(int64_t stream) = 0;

  public:
    /**
     * @brief send packet p to the lower layer
     * @param p the packet to be sent down
     * @param nextHop the next hop to route the packet p, useless currently
     * @return true if is sent successfully, false otherwise
     */
    bool SendDown(Ptr<Packet> p, AquaSimAddress nextHop=AquaSimAddress());

  protected:
    /**
     * @brief send packet p to the upper layer, i.e., port dmux
     * TODO: demux not implemented yet.
     * @param p the packet to be sent up
     * @return true if is sent successfully, false otherwise
     */
    virtual bool SendUp(Ptr<Packet> p);
    /**
     * @brief check if packet is received because of a dead loop
     * @param p the packet to be checked
     * @return true if p experienced a dead loop, false for not
     */
    virtual bool IsDeadLoop(Ptr<Packet> p);
    /**
     * @brief check if this node is the next hop of packet p
     * @param p the packet to be checked
     * @return true if this node is the next hop, false otherwise
     */
    virtual bool AmINextHop(const Ptr<Packet> p);
    /**
     * @brief check if this node is the destination of packet p
     * @param p the packet to be checked
     * @return true if this node is the destination, false otherwise
     */
    virtual bool AmIDst(const Ptr<Packet> p);
    /**
     * @brief check if this node is the source of packet p
     * @param p the packet to be checked
     * @return true if this node is the source, false otherwise
     */
    virtual bool AmISrc(const Ptr<Packet> p);

    typedef void (*RxCallback)(std::string path, Ptr<Packet> p);
    typedef void (*TxCallback)(std::string path, Ptr<Packet> p, AquaSimAddress nextHop, Time delay);
    /**
     * @brief Emit the routing receive trace and pass the packet upward.
     * @param path Trace context path.
     * @param p Packet associated with the event.
     */
    void NotifyRx(std::string path, Ptr<Packet> p);
    /**
     * @brief Emit the routing transmit trace and pass the packet downward.
     * @param path Trace context path.
     * @param p Packet associated with the event.
     * @param nextHop Next-hop used for transmission.
     * @param delay Scheduled transmission delay; currently ignored.
     */
    void NotifyTx(std::string path, Ptr<Packet> p, AquaSimAddress nextHop, Time delay);

    void DoDispose() override;

  protected:
    Ptr<AquaSimNetDevice> m_device;
    // NsObject *ll;			//pointer to link layer object
    // NsObject *port_dmux;

    // DDoS Routing usage:
    std::vector<std::string> m_data;
    std::vector<std::string> m_knownDataPath; // low key FIB, known path for certain data name.

    TracedValue<uint32_t> trafficPktsTrace;
    TracedValue<uint32_t> trafficBytesTrace;

  private:
    Ptr<AquaSimMac> m_mac;
    TracedValue<Ptr<const Packet>> m_routingRxTrace;
    TracedValue<Ptr<const Packet>> m_routingTxTrace;

    int m_sendUpPktCount;
    double averageDelay;

}; // AquaSimRouting class

} // namespace ns3

#endif /* AQUA_SIM_ROUTING_H */
