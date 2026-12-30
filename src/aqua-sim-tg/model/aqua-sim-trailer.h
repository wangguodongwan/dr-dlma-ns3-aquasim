/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation;
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 * Author: An Baining <anbn2118@mails.jlu.edu.cn>
 */

#ifndef AQUA_SIM_TRAILER_H
#define AQUA_SIM_TRAILER_H

#include "aqua-sim-address.h"

#include "ns3/address.h"
#include "ns3/nstime.h"
#include "ns3/trailer.h"

namespace ns3
{

class Packet;

/* Structure describing an socket address */
typedef int32_t port32_t;

struct s_addr_t
{
    AquaSimAddress addr; /* underwater netdevice address */
    port32_t port;       /* port address. Currently not used */
};

/**
 * \ingroup aqua-sim-ng
 *
 * \brief Generic Aqua-Sim trailer.
 * Used to store the parameters that each packet passes across layers.
 */
class AquaSimTrailer : public Trailer
{
  public:
    AquaSimTrailer();
    ~AquaSimTrailer() override;
    static TypeId GetTypeId();

    // Getters
    AquaSimAddress GetNextHop() const; // next hop for this packet
    AquaSimAddress GetSAddr() const;
    AquaSimAddress GetDAddr() const;
    int32_t GetSPort() const;
    int32_t GetDPort() const;
    uint8_t GetModeId() const;
    uint8_t GetDemuxPType() const;
    uint8_t GetBandId() const;

    // Setters
    void SetNextHop(AquaSimAddress nextHop);
    void SetSAddr(AquaSimAddress sAddr);
    void SetDAddr(AquaSimAddress dAddr);
    void SetSPort(port32_t sPort);
    void SetDPort(port32_t dPort);
    void SetModeId(uint8_t modeId);
    void SetBandId(uint8_t bandId);
    void SetDemuxPType(uint8_t demuxPType);

    double GetSinr() const;
    void SetSinr(double sinr);
    double GetRouteTxTime() const;
    void SetRouteTxTime(Time t);
    void SetRouteTxTime(double t);

    // inherited by Trailer class
    TypeId GetInstanceTypeId() const override;
    void Print(std::ostream& os) const override;
    void Serialize(Buffer::Iterator start) const override;
    uint32_t Deserialize(Buffer::Iterator start) override;
    uint32_t GetSerializedSize() const override;

  private:
    AquaSimAddress m_nextHop; //<! the next-hop for this packet
    s_addr_t m_src;           //<! Packet source address
    s_addr_t m_dst;           //<! Packet destination address
    uint8_t m_modeId;         //<! Packet transmission mode
    uint8_t m_demuxPType;     //<!
    uint8_t m_bandId;           // FDM bandId, 99 is phy select, 255 is all band.
    double m_sinr;
    double routeTxTime;
}; // class AquaSimTrailer

} // namespace ns3

#endif /* AQUA_SIM_TRAILER_H */
