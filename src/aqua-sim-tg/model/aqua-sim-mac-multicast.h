/*
 * aqua-sim-mac-multicast.h
 *
 *  Created on: Sep 20, 2022
 *  Author: chenhao <haochen22@mails.jlu.edu.cn>
 */

#ifndef AQUA_SIM_MAC_MULTICAST_H
#define AQUA_SIM_MAC_MULTICAST_H

#include "aqua-sim-mac.h"

namespace ns3
{

/**
 * \ingroup aqua-sim-tg
 *
 * \brief Multicast MAC using basic backoff mechanism
 */
class AquaSimMulticastMac : public AquaSimMac
{
  public:
    AquaSimMulticastMac();
    int64_t AssignStreams(int64_t stream) override;

    static TypeId GetTypeId();

    bool RecvProcess(Ptr<Packet>) override;

    bool TxProcess(Ptr<Packet>) override;
    void sendPkt(Ptr<Packet> pkt);

    uint32_t getHeaderSize() override;

  protected:
    void DoDispose() override;

  private:
    int backoffCounter;
    int type;
    Ptr<UniformRandomVariable> rand;

}; // class AquaSimMulticastMac

} // namespace ns3

#endif /* AQUA_SIM_MAC_MULTICAST_H */
