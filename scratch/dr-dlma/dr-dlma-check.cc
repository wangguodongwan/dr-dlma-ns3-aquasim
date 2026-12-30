// SPDX-License-Identifier: GPL-2.0-only

// PHY integration check. Default slots: learner, TDMA, collision, idle.
// --q=1 --x=0 --actions=0 tests ALOHA. --tdmaRange=195 --noise=10
// separates the two DATA arrivals in slot 2 without changing either MAC.
// Cross-slot round trip: --range=12000 --frequency=10 --x=0 --actions=10000000000000000
// Runtime controls: --actions=1111 --active=1010 --mask=2 --nextMask=8 --changeAt=2
#include "ns3/aqua-sim-header.h"
#include "ns3/aqua-sim-helper.h"
#include "ns3/aqua-sim-mac-dr-tdma.h"
#include "ns3/aqua-sim-net-device.h"
#include "ns3/aqua-sim-propagation.h"
#include "ns3/aqua-sim-rl-bridge.h"
#include "ns3/aqua-sim-trailer.h"
#include "ns3/constant-position-mobility-model.h"
#include "ns3/core-module.h"
#include "ns3/dr-dlma-header.h"
#include "ns3/node-container.h"

#include <cmath>
#include <iomanip>
#include <map>
#include <numbers>
#include <vector>

using namespace ns3;

namespace
{
struct Measurement
{
    Time start;
    Vector position;
    Time phyDuration;
};

struct Slot
{
    unsigned dataTx{0};
    unsigned apDecoded{0};
    unsigned ackTx{0};
    bool learnerTx{false};
    bool learnerActive{true};
    uint32_t decodedId{};
    std::optional<uint32_t> receivedTarget;
};

std::map<uint64_t, Measurement> transmissions;
std::vector<Slot> slots;
Time slotLen;
uint32_t apId;
uint32_t learnerId;
uint32_t modeId = 2;

void
Tx(Ptr<AquaSimNetDevice> dev, Ptr<Packet> packet, double)
{
    auto frame = packet->Copy();
    AquaSimPacketStamp stamp;
    frame->RemoveHeader(stamp);
    DrDlmaHeader h;
    NS_ABORT_MSG_IF(!frame->PeekHeader(h), "Missing TX header");
    auto& slot = slots.at(h.txSlotSeq);
    const bool ack = h.pktType == DrDlmaHeader::ACK;
    const auto now = Simulator::Now();
    NS_ABORT_MSG_IF(now != slotLen * h.txSlotSeq + (ack ? slotLen / 2 : Time()),
                    "TX outside slot boundary");
    NS_ABORT_MSG_IF(h.srcNodeId != dev->GetNode()->GetId(), "Wrong source");
    if (ack)
    {
        ++slot.ackTx;
        NS_ABORT_MSG_IF(h.srcNodeId != apId || slot.apDecoded != 1 ||
                            h.ackTargetId != slot.decodedId || !h.GetDA().IsBroadcast(),
                        "Invalid broadcast ACK");
    }
    else
    {
        ++slot.dataTx;
        slot.learnerTx |= h.srcNodeId == learnerId;
    }
    AquaSimTrailer trailer;
    frame->PeekTrailer(trailer);
    NS_ABORT_MSG_IF(trailer.GetModeId() != modeId, "Unexpected OFDM mode");
    auto duration = dev->GetPhy()->calcTxTime(frame);
    NS_ABORT_MSG_IF(duration <= Time() || duration > MilliSeconds(150), "Bad PHY duration");
    auto pos = dev->GetNode()->GetObject<MobilityModel>()->GetPosition();
    transmissions[packet->GetUid()] = {now, pos, duration};
    std::cout << "PHY_TX t=" << now.GetSeconds() << " uid=" << packet->GetUid() << " " << h
              << " mode=" << modeId << " txTime=" << duration.GetSeconds() << "\n";
}

void
Rx(Ptr<Node> node, Ptr<Packet> packet, double)
{
    DrDlmaHeader h;
    NS_ABORT_MSG_IF(!packet->PeekHeader(h), "Missing RX header");
    const auto arrival = Simulator::Now().GetTimeStep() / slotLen.GetTimeStep();
    const auto phase = Simulator::Now() - slotLen * arrival;
    if ((h.pktType == DrDlmaHeader::DATA) != (phase < slotLen / 2))
    {
        return; // MAC accepts DATA in the first half and ACK in the second half.
    }
    auto& slot = slots.at(arrival);
    const auto& tx = transmissions.at(packet->GetUid());
    auto pos = node->GetObject<MobilityModel>()->GetPosition();
    auto delay = Seconds(CalculateDistance(pos, tx.position) / SOUND_SPEED_IN_WATER);
    auto duration = Simulator::Now() - tx.start - delay;
    NS_ABORT_MSG_IF(duration != tx.phyDuration, "RX duration differs from the sender PHY");
    if (node->GetId() == apId && h.pktType == DrDlmaHeader::DATA)
    {
        ++slot.apDecoded;
        slot.decodedId = h.srcNodeId;
    }
    else if (node->GetId() == learnerId && h.pktType == DrDlmaHeader::ACK)
    {
        slot.receivedTarget = h.ackTargetId;
    }
    else
    {
        return;
    }
    AquaSimTrailer tr;
    packet->PeekTrailer(tr);
    std::cout << "PHY_RX t=" << Simulator::Now().GetSeconds() << " uid=" << packet->GetUid()
              << " " << h << " arrivalSlot=" << arrival << " delay=" << delay.GetSeconds() << " measuredTx="
              << duration.GetSeconds() << " sinrDb=" << tr.GetSinr() << "\n";
}

void
Report(Ptr<AquaSimRlBridge> bridge, size_t k)
{
    auto stats = bridge->GetStepStats();
    auto& s = slots.at(k);
    NS_ABORT_MSG_IF((!s.learnerActive && s.learnerTx) || (s.learnerTx && !bridge->GetAction()) ||
                        s.learnerTx != stats.dataSent || s.ackTx != unsigned(s.apDecoded == 1) ||
                        stats.slotSeq != k || stats.ackReceived != s.receivedTarget.has_value() ||
                        stats.ackTargetId != s.receivedTarget ||
                        stats.selfSuccess != (s.receivedTarget == learnerId) ||
                        (stats.ackReceived && !stats.lastSinrDb) ||
                        (stats.dataSent && stats.energyJ <= 0),
                    "Slot/ACK/bridge invariant failed at " << k);
    if (k > 0)
    {
        auto prev = bridge->GetPreviousStepStats();
        NS_ABORT_MSG_IF(!prev || prev->slotSeq != k - 1 ||
                            prev->ackTargetId != slots.at(k - 1).receivedTarget,
                        "Invalid previous observation");
    }
    std::cout << "SLOT " << k << " dataTx=" << s.dataTx << " decoded=" << s.apDecoded
              << " ackTx=" << s.ackTx << " ackRx=" << stats.ackReceived
              << " self=" << stats.selfSuccess << " energyJ=" << stats.energyJ;
    if (auto previous = bridge->GetPreviousStepStats())
    {
        // The PHY may have posted another idle-energy debit at the last boundary.
        std::cout << " previousEnergyJ=" << previous->energyJ;
    }
    std::cout << "\n";
}
} // namespace

int
main(int argc, char** argv)
{
    uint32_t learners = 1, x = 2, frameLen = 10, offset = 1, dataBytes = 48, ackBytes = 0;
    uint32_t mask = 0, nextMask = 0, changeAt = UINT32_MAX;
    bool explicitAp = false, detachedAp = false;
    std::string active;
    double preTime = 0.05, frequency = 25, txRange = 15000;
    double q = 0, slot = 1, noise = 65, range = 15, tdmaRange = 15;
    std::string actions = "1010";
    CommandLine cmd(__FILE__);
    cmd.AddValue("learners", "RL node count, first active and remaining listeners", learners);
    cmd.AddValue("actions", "One binary action per slot for the first learner", actions);
    cmd.AddValue("frameLen", "TDMA frame size", frameLen);
    cmd.AddValue("offset", "First TDMA slot", offset);
    cmd.AddValue("x", "TDMA occupied slots", x);
    cmd.AddValue("q", "ALOHA probability", q);
    cmd.AddValue("slot", "Slot duration (s)", slot);
    cmd.AddValue("dataBytes", "DATA payload (bytes)", dataBytes);
    cmd.AddValue("ackBytes", "ACK payload (bytes)", ackBytes);
    cmd.AddValue("mode", "AquaSimPhyCmn ModeId (1..5)", modeId);
    cmd.AddValue("preTime", "OFDM preamble (s)", preTime);
    cmd.AddValue("frequency", "Acoustic frequency (kHz)", frequency);
    cmd.AddValue("txRange", "PHY transmission range (m)", txRange);
    cmd.AddValue("active", "Optional learner active flag per slot", active);
    cmd.AddValue("mask", "Initial TDMA slot mask", mask);
    cmd.AddValue("changeAt", "Slot at which to apply nextMask", changeAt);
    cmd.AddValue("nextMask", "Replacement TDMA slot mask", nextMask);
    cmd.AddValue("explicitAp", "Set ApAddress and ApNodeId explicitly", explicitAp);
    cmd.AddValue("detachedAp", "Test explicit addressing without AP on channel", detachedAp);
    cmd.AddValue("noise", "Constant noise level (dB)", noise);
    cmd.AddValue("range", "AP to learner/ALOHA distance (m)", range);
    cmd.AddValue("tdmaRange", "AP to TDMA distance (m)", tdmaRange);
    cmd.Parse(argc, argv);
    NS_ABORT_MSG_IF(!learners || actions.empty() || actions.find_first_not_of("01") !=
                        std::string::npos || range <= 0 || tdmaRange <= 0, "Invalid scenario");
    NS_ABORT_MSG_IF(!active.empty() && (active.size() != actions.size() ||
                        active.find_first_not_of("01") != std::string::npos), "Invalid active flags");
    // Native MODE=2 with default OFDM parameters has an 80-byte block.
    // A MAC frame strictly below 80 bytes uses preTime alone (48 + 22 = 70).
    Config::SetDefault("ns3::AquaSimModulation::preTime", DoubleValue(preTime));
    std::cout << std::fixed << std::setprecision(9);
    slotLen = Seconds(slot);
    slots.resize(actions.size());

    NodeContainer rl;
    rl.Create(learners);
    auto ap = CreateObject<Node>();
    auto tdma = CreateObject<Node>();
    auto aloha = CreateObject<Node>();
    apId = ap->GetId();
    learnerId = rl.Get(0)->GetId();

    AquaSimChannelHelper ch;
    ch.SetPropagation("ns3::AquaSimSimplePropagation");
    ch.SetNoiseGenerator("ns3::AquaSimConstNoiseGen", "Noise", DoubleValue(noise));
    AquaSimHelper helper;
    auto channel = ch.Create();
    helper.SetChannel(channel);
    helper.SetPhy("ns3::DrDlmaPhyCmn", "Frequency", DoubleValue(frequency),
                  "transRange", DoubleValue(txRange));
    helper.SetSignalCache("ns3::AquaSimSignalCacheSINR");
    std::vector<Ptr<AquaSimMacDrSlotted>> macs;
    auto install = [&](Ptr<Node> node, std::string role, double radius, uint32_t index) {
        double angle = 2 * std::numbers::pi * index / (learners + 2);
        auto mobility = CreateObject<ConstantPositionMobilityModel>();
        mobility->SetPosition(Vector(radius * std::cos(angle), radius * std::sin(angle), 0));
        node->AggregateObject(mobility);
        helper.SetMac("ns3::AquaSimMacDr" + role,
                      "SlotLen", TimeValue(slotLen), "ModeId", UintegerValue(modeId),
                      "DataBytes", UintegerValue(dataBytes), "AckBytes", UintegerValue(ackBytes));
        auto dev = DynamicCast<AquaSimNetDevice>(helper.Install(node).Get(0));
        auto phy = dev->GetPhy();
        NS_ABORT_MSG_IF(!phy->TraceConnectWithoutContext("Tx", MakeBoundCallback(&Tx, dev)) ||
                            !phy->TraceConnectWithoutContext("Rx", MakeBoundCallback(&Rx, node)),
                        "Failed to attach PHY observers");
        macs.push_back(DynamicCast<AquaSimMacDrSlotted>(dev->GetMac()));
        return macs.back();
    };

    auto bridge = CreateObject<AquaSimRlBridge>();
    rl.Get(0)->AggregateObject(bridge);
    for (uint32_t i = 0; i < learners; ++i)
    {
        install(rl.Get(i), "Dlma", range, i);
    }
    auto apMac = install(ap, "Ap", 0, 0);
    auto fixed = DynamicCast<AquaSimMacDrTdma>(install(tdma, "Tdma", tdmaRange, learners));
    fixed->SetAttribute("SlotMask", UintegerValue(mask));
    fixed->SetAttribute("FrameLen", UintegerValue(frameLen));
    fixed->SetAttribute("X", UintegerValue(x));
    fixed->SetAttribute("Offset", UintegerValue(offset));
    auto random = install(aloha, "Aloha", range, learners + 1);
    random->SetAttribute("Q", DoubleValue(q));
    random->AssignStreams(7);

    if (explicitAp || detachedAp)
    {
        const auto addr = AquaSimAddress::ConvertFrom(apMac->GetAddress()).GetAsInt();
        for (auto mac : macs)
        {
            mac->SetAttribute("ApAddress", UintegerValue(addr));
            mac->SetAttribute("ApNodeId", UintegerValue(apId));
        }
    }
    if (detachedAp)
    {
        channel->RemoveDevice(apMac->GetDevice());
    }
    auto learner = macs.front();
    learner->SetAttribute("Active", BooleanValue(active.empty() || active.front() == '1'));
    bridge->SetAction(actions.front() - '0');
    for (size_t k = 0; k < actions.size(); ++k)
    {
        const auto end = slotLen * (k + 1);
        slots[k].learnerActive = active.empty() || active[k] == '1';
        if (k == changeAt)
        {
            Simulator::Schedule(k ? slotLen * k - TimeStep(1) : Time(),
                                &AquaSimMacDrTdma::SetSlotMask, fixed, nextMask);
        }
        Simulator::Schedule(end - TimeStep(1), &Report, bridge, k);
        if (k + 1 < actions.size())
        {
            if (!active.empty())
            {
                Simulator::Schedule(end - TimeStep(1), &AquaSimMacDrSlotted::SetActive,
                                    learner, active[k + 1] == '1');
            }
            Simulator::Schedule(end - TimeStep(1), &AquaSimRlBridge::SetAction,
                                bridge, int(actions[k + 1] - '0'));
        }
    }
    Simulator::Stop(slotLen * actions.size());
    Simulator::Run();
    Simulator::Destroy();
    return 0;
}
