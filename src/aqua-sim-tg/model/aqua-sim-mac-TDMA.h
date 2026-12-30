/*
 * Copyright (c) 2021 The City University of New York
 * Copyright (c) 2021, 2025 Jilin University
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: Dmitrii Dugaev <ddugaev@gradcenter.cuny.edu>
 *         chenhao <chenhao2118@mails.jlu.edu.cn>
 * 	   	   SpinachAn <anbn22@mails.jlu.edu.cn>
 */

#ifndef AQUA_SIM_MAC_TDMA_H
#define AQUA_SIM_MAC_TDMA_H

#include "aqua-sim-mac.h"

#include <queue>

namespace ns3
{

/**
 * @ingroup aqua-sim
 *
 * @brief Classic TDMA MAC implementation
 */

class AquaSimTDMA : public AquaSimMac
{
  public:
    /**
     * @brief get the type ID
     * @return the object TypeId
     */
    static TypeId GetTypeId();

    AquaSimTDMA();
    ~AquaSimTDMA() override;

    // Delete copy constructor and assignment operator to avoid misuse
    AquaSimTDMA(const AquaSimTDMA&) = delete;
    AquaSimTDMA& operator=(const AquaSimTDMA&) = delete;

    // Inherited methods
    bool TxProcess(Ptr<Packet> pkt) override;
    bool RecvProcess(Ptr<Packet> pkt) override;
    int64_t AssignStreams(int64_t stream) override;

    using PacketQueue = std::queue<Ptr<Packet>>;

  protected:
    /**
     * @brief Try to send a packet from the queue at this time slot
     *
     * This function is called at the beginning of sending slot each frame
     */
    void SendingSlot();
    /**
     * @brief Get the number of frames passed since simulation start
     * @return Number of frames
     */
    uint GetFrameNum();

    // Inherited methods
    void DoInitialize() override;
    void DoDispose() override;

  private:
    /**
     * @brief Send a packet from the queue
     */
    void SendPkt();
    /**
     * @brief Calculate duration until sending slot
     * @param nextSendingslot If true, calculate duration until next sending slot
     * @return Time duration
     */
    Time calTime2Send(bool nextSendingslot = false);
    
    PacketQueue pktQue; //!< Queue to store packets waiting to be sent
    uint m_slotNum;     //!< Number of slots in one TDMA frame
    Time m_slotLen;     //!< Length of one TDMA slot
    uint m_token;       //!< Node's token to identify its sending slot

}; // class AquaSimTDMA

} // namespace ns3

#endif /* AQUA_SIM_MAC_TDMA_H */
