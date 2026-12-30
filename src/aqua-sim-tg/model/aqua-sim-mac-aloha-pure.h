/*
 * Copyright (c) 2021, 2026 Jilin University
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 *         SpinachAn <anbn22@mails.jlu.edu.cn>
 */

#ifndef AQUA_SIM_MAC_P_ALOHA_H
#define AQUA_SIM_MAC_P_ALOHA_H

#include "aqua-sim-header-mac.h"
#include "aqua-sim-mac.h"

#include "ns3/event-id.h"

#include <deque>
#include <map>
#include <optional>
#include <queue>

namespace ns3
{

class AquaSimTrailer;
class UniformRandomVariable;

// [ ]: 压力测试
// TODO: 指数递增的退避策略
// TODO: ACK的延迟回送

/**
 * @ingroup aqua-sim
 *
 * @brief Pure ALOHA MAC protocol for underwater acoustic networks.
 *
 * Packets are transmitted immediately when the channel is sensed idle.
 * DATA packets require ACK from the receiver; if no ACK arrives before 
 * timeout, sender backs off randomly and retransmits up to MaxRetransmissions 
 * times. Broadcast packets are sent without ACK or retransmission.
 *
 * The receiver replies with an ACK only when its PHY is idle (not
 * transmitting or receiving); otherwise the ACK is silently skipped
 * and the sender will retry.
 *
 * State machine:
 *
 *   PASSIVE --[send unicast]--> WAITACK --[ACK rx]--> PASSIVE
 *                                       --[timeout, retry < max]--> BACKOFF
 *                                       --[timeout, retry >= max]--> PASSIVE (drop)
 *   BACKOFF --[timer expires]--> PASSIVE
 *           --[late ACK rx]--> PASSIVE
 *   PASSIVE --[send broadcast]--> PASSIVE (after txTime)
 */
class AquaSimPAloha;

class PAlohaHeader : public MacHeader
{
  public:
    /**
     * Create an empty Pure ALOHA header.
     */
    PAlohaHeader();
    /**
     * Destroy the Pure ALOHA header.
     */
    ~PAlohaHeader() override;

    /**
     * Get the runtime type information for this header.
     * @return The TypeId of PAlohaHeader.
     */
    static TypeId GetTypeId();

    /// Packet types for ALOHA
    enum PacketType
    {
        DATA = 0,
        ACK = 1
    };

    TypeId GetInstanceTypeId() const override;
    void Print(std::ostream& os) const override;
    uint32_t GetSerializedSize() const override;
    void Serialize(Buffer::Iterator start) const override;
    uint32_t Deserialize(Buffer::Iterator start) override;

    /**
     * Set the packet type (DATA or ACK).
     * @param pktType The packet type to set (0 for DATA, 1 for ACK).
     */
    void SetPktType(uint8_t pktType);
    /**
     * Set the packet sequence number (0-127).
     * @param pktSeq The packet sequence number to set.
     */
    void SetPktSeq(uint8_t pktSeq);
    /**
     * Get the packet type.
     * @return The packet type (0 for DATA, 1 for ACK).
     */
    uint8_t GetPktType() const;
    /**
     * Get the packet sequence number.
     * @return The packet sequence number (0-127).
     */
    uint8_t GetPktSeq() const;

  private:
    uint8_t m_pktType; //!< DATA or ACK, occupies 1 bit
    uint8_t m_pktSeq;  //!< Packet sequence number, occupies 7 bits (0-127)
};

class AquaSimPAloha : public AquaSimMac
{
  public:
    /**
     * Get the runtime type information for this MAC.
     * @return The TypeId of AquaSimPAloha.
     */
    static TypeId GetTypeId();

    /**
     * Construct a Pure ALOHA MAC instance.
     */
    AquaSimPAloha();
    /**
     * Destroy the Pure ALOHA MAC instance.
     */
    ~AquaSimPAloha() override;

    // Delete copy constructor and assignment operator
    AquaSimPAloha(const AquaSimPAloha&) = delete;
    AquaSimPAloha& operator=(const AquaSimPAloha&) = delete;

    // Inherited methods
    bool TxProcess(Ptr<Packet> pkt) override;
    bool RecvProcess(Ptr<Packet> pkt) override;
    int64_t AssignStreams(int64_t stream) override;

    enum class PAlohaStatus
    {
        PASSIVE, //!< Idle state
        BACKOFF,
        WAITACK
    };

  protected:
    // Inherited methods
    void DoInitialize() override;
    void DoDispose() override;

  private:
    using SequenceCache = std::deque<uint8_t>;

    /**
     * Enter idle state and attempt to send the next queued packet.
     */
    void EnterPassiveAndTrySend();
    /**
     * Retry queue-head transmission after a short local-busy delay.
     */
    void HandlePassiveRetry();
    /**
     * Schedule a passive-state retry when the local PHY is temporarily busy.
     */
    void SchedulePassiveRetry();
    /**
     * Transmit the queue-head DATA packet when the local PHY is idle.
     * @return True if the packet transmission started successfully.
     */
    bool SendDataPacket();
    /**
     * Reply with an ACK immediately if the local PHY is idle.
     * @param receiver The DATA sender that should receive this ACK.
     * @param seq The sequence number acknowledged by this ACK.
     * @param receivedTrailer The trailer copied from the received DATA packet.
     * @return True if the ACK transmission started successfully.
     */
    bool ReplyAck(AquaSimAddress receiver, uint8_t seq, const AquaSimTrailer& receivedTrailer);
    /**
     * Create an ACK packet that matches a received DATA packet.
     * @param receiver The DATA sender that should receive this ACK.
     * @param seq The sequence number acknowledged by this ACK.
     * @param receivedTrailer The trailer copied from the received DATA packet.
     * @return A freshly created ACK packet.
     */
    Ptr<Packet> MakeAck(AquaSimAddress receiver, uint8_t seq, const AquaSimTrailer& receivedTrailer);
    /**
     * Handle the timeout of the current ACK wait period.
     */
    void HandleAckTimeout();
    /**
     * Leave backoff state and retry the queue-head transmission.
     */
    void HandleBackoffTimeout();
    /**
     * Start a random backoff for the current queue-head unicast packet.
     */
    void StartBackoff();
    /**
     * Clear the current ACK wait context and cancel the ACK timer.
     */
    void ResetAckWait();
    /**
     * Allocate the next unicast sequence number in the range [1, 127].
     * @param receiver The unicast receiver associated with this sequence space.
     * @return The sequence number assigned to the new DATA packet.
     */
    uint8_t AllocateSequenceNumber(AquaSimAddress receiver);
    /**
     * Check whether an ACK matches the current queue-head unicast packet.
     * @param sender The sender address stored in the ACK packet.
     * @param seq The sequence number stored in the ACK packet.
     * @return True if the ACK matches the current WAITACK or BACKOFF context.
     */
    bool IsExpectedAck(AquaSimAddress sender, uint8_t seq) const;
    /**
     * Check whether a received DATA packet has been accepted recently.
     * @param sender The source address of the received DATA packet.
     * @param seq The sequence number of the received DATA packet.
     * @return True if the packet is a recent duplicate.
     */
    bool IsDuplicatePacket(AquaSimAddress sender, uint8_t seq) const;
    /**
     * Record a newly accepted DATA packet for duplicate suppression.
     * @param sender The source address of the accepted DATA packet.
     * @param seq The sequence number of the accepted DATA packet.
     */
    void RememberPacket(AquaSimAddress sender, uint8_t seq);
    /**
     * Calculate the ACK timeout for a transmitted unicast DATA packet.
     * @param pkt The transmitted DATA packet.
     * @return The timeout duration for waiting on its ACK.
     */
    Time GetAckTimeout(Ptr<Packet> pkt);
    /**
     * Return the small positive delay used for local busy retries.
     * @return A strictly positive retry delay.
     */
    Time GetPassiveRetryDelay() const;

    uint32_t getHeaderSize() override;

    std::queue<Ptr<Packet>> m_pktQue;
    std::map<AquaSimAddress, uint8_t> m_nextPktSeq;
    std::map<AquaSimAddress, SequenceCache> m_recentRxSeqs;

    PAlohaStatus m_alohaStatus{PAlohaStatus::PASSIVE}; //!< Current MAC state.
    std::optional<AquaSimAddress> m_waitAckDest; //!< Destination of the DATA packet awaiting ACK.
    uint8_t m_waitAckSeq{0};           //!< Sequence number of the DATA packet awaiting ACK.
    uint32_t m_retryCount{0};          //!< Retransmissions attempted for the current packet.
    Time m_maxBackoff{"0s"};           //!< Maximum random backoff duration.
    double m_maxPropDelay{0.0};        //!< Maximum one-way propagation delay (seconds).
    uint32_t m_maxRetransmissions{0};  //!< Retry limit for DATA.
    uint32_t m_seqCacheSize{0};        //!< Duplicate-suppression cache size per sender.
    Ptr<UniformRandomVariable> m_rand; //!< Random variable for backoff generation.
    EventId m_ackTimeoutEvent;         //!< ACK wait timeout event.
    EventId m_backoffEvent;            //!< Backoff timeout event.
    EventId m_passiveRetryEvent;       //!< Passive-state retry event for PHY-busy cases.
};

} // namespace ns3

#endif // AQUA_SIM_MAC_P_ALOHA_H
