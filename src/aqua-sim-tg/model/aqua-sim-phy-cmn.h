/* -*- Mode:C++; c-file-style:"gnu"; indent-tabs-mode:nil; -*- */
/*
 * Copyright (c) 2016 University of Connecticut
 *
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
 * Author: Robert Martin <robert.martin@engr.uconn.edu>
 */

#ifndef AQUA_SIM_PHY_CMN_H
#define AQUA_SIM_PHY_CMN_H

#include "aqua-sim-energy-model.h"
#include "aqua-sim-modulation.h"
#include "aqua-sim-phy.h"

#include "ns3/nstime.h"
#include "ns3/object.h"
#include "ns3/traced-callback.h"

#include <list>
#include <map>
#include <string>
#include <vector>

// Aqua Sim Phy Cmn
namespace ns3
{

class Packet;

/**
 * \ingroup aqua-sim
 *
 * \brief Common phy layer class. Currently only supports a single phy component per node.
 */
class AquaSimPhyCmn : public AquaSimPhy
{
  public:
    AquaSimPhyCmn();
    ~AquaSimPhyCmn() override;
    static TypeId GetTypeId();

    void addModulation(Ptr<AquaSimModulation> modulation, int modulationNum) override;
    Time calcTxTime(Ptr<Packet> pkt) override;
    Time calcTxTime(uint32_t pktSize) override;
    Time calcTxTime(uint32_t pktSize, int modulationNum) override;
    double CalcPktSize(double txtime, int modulationNum) override;

    std::vector<double> getBandWidth() override;
    std::vector<double> getFreq() override;

    int64_t AssignStreams(int64_t stream) override;

  protected:
    Ptr<Packet> StampTxInfo(Ptr<Packet> p) override;
    bool matchPkt(Ptr<Packet> p) override;
    void initmodulations() override;
    std::map<int, Ptr<AquaSimModulation>> modulations;
    int modulationNum; // default modulation
    double freq;       // frequency

    friend class AquaSimEnergyModel;

    void DoDispose() override;

}; // AquaSimPhyCmn

} // namespace ns3

#endif /* AQUA_SIM_PHY_CMN_H */
