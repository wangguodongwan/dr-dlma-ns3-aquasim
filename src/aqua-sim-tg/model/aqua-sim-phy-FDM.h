/*
 * aqua-sim-phy-FDM.h
 *
 *  Created on: Mar 15, 2022
 *  Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 */

#ifndef AQUA_SIM_PHY_FDM_H
#define AQUA_SIM_PHY_FDM_H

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
 * \brief FDM phy layer class
 */
class AquaSimPhyFDM : public AquaSimPhy
{
  public:
    AquaSimPhyFDM();
    ~AquaSimPhyFDM() override;
    static TypeId GetTypeId();
    bool txProcess(Ptr<Packet> p) override;
    void setStatus(TransStatus status, uint8_t bandId) override;
    std::vector<double> getBandWidth() override;
    std::vector<double> getFreq() override;

    void addModulation(Ptr<AquaSimModulation> modulation, int modulationNum) override;
    Time calcTxTime(Ptr<Packet> pkt) override;
    Time calcTxTime(uint32_t pktSize) override;
    Time calcTxTime(uint32_t pktSize, int modulationNum) override;
    inline double CalcPktSize(double txtime, int modulationNum) override;
    int64_t AssignStreams(int64_t stream) override;

  protected:
    bool matchPkt(Ptr<Packet> p) override;
    Ptr<Packet> StampTxInfo(Ptr<Packet> p) override;
    void checkPhyStatus(Ptr<Packet> p) override;

    void initmodulations() override;
    std::map<int, Ptr<AquaSimModulation>> modulations;
    int modulationNum; // default modulation

    int bandNum;
    std::vector<double> freqs;
    std::vector<double> bandWidths;
    std::vector<TransStatus> status;

    friend class AquaSimEnergyModel;

    void DoDispose() override;

}; // AquaSimPhyFDM

} // namespace ns3

#endif /* AQUA_SIM_PHY_FDM_H */
