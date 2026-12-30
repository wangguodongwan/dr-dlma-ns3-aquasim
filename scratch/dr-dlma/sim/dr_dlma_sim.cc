// SPDX-License-Identifier: GPL-2.0-only
#include "dr_dlma_sim.h"

#include "ns3/aqua-sim-channel.h"
#include "ns3/aqua-sim-header.h"
#include "ns3/aqua-sim-helper.h"
#include "ns3/aqua-sim-mac-dr-tdma.h"
#include "ns3/aqua-sim-net-device.h"
#include "ns3/aqua-sim-propagation.h"
#include "ns3/aqua-sim-rl-bridge.h"
#include "ns3/aqua-sim-signal-cache.h"
#include "ns3/aqua-sim-trailer.h"
#include "ns3/core-module.h"
#include "ns3/mobility-helper.h"
#include "ns3/node-container.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <set>
#include <type_traits>
#include <vector>

using namespace ns3;

namespace
{
struct Learner
{
    Ptr<AquaSimRlBridge> bridge;
    int id;
    int delay;
    std::set<uint64_t> pending;
    int ackTarget{-1};
};

struct State
{
    Time slot;
    double range;
    std::vector<Ptr<AquaSimNetDevice>> devices;
    std::vector<Learner> dr;
    SimStats stats{};
    std::vector<SimNodeStats> metrics;
    std::optional<uint64_t> beaconUid;
    int probeTarget{-1};
    Time probeStart, probeDuration;
    int measured{-1};

    Ptr<AquaSimMacDrSlotted> Mac(size_t id)
    {
        return DynamicCast<AquaSimMacDrSlotted>(devices[id]->GetMac());
    }

    bool Valid(int id) const
    {
        return id >= 0 && static_cast<size_t>(id) < devices.size();
    }

    int Delay(Time travel) const
    {
        return static_cast<int>(std::llround(travel.GetSeconds() / slot.GetSeconds()));
    }
};

// ns-3 has one process-global Simulator. The ABI allows one live session.
std::unique_ptr<State> sim;

void
OnTx(uint32_t id, Ptr<Packet> packet, double)
{
    auto& s = *sim;
    ++s.stats.phy_tx;
    ++s.metrics.at(id).tx;
    if (s.beaconUid == packet->GetUid())
    {
        ++s.stats.beacons;
        s.probeStart = Simulator::Now();
        return;
    }
    if (id == 0)
    {
        auto copy = packet->Copy();
        AquaSimPacketStamp stamp;
        DrDlmaHeader h;
        copy->RemoveHeader(stamp);
        copy->PeekHeader(h);
        ++s.stats.ack_tx;
        s.stats.last_ack_target = h.ackTargetId;
    }
    else
    {
        ++s.stats.data_tx;
    }
}

void
OnRx(uint32_t id, Ptr<Packet> packet, double)
{
    auto& s = *sim;
    ++s.stats.phy_rx;
    AquaSimTrailer tr;
    packet->PeekTrailer(tr);
    ++s.metrics.at(id).rx;
    s.metrics.at(id).sinr_sum_db += tr.GetSinr();
    if (s.beaconUid == packet->GetUid())
    {
        if (static_cast<int>(id) == s.probeTarget)
        {
            s.measured = s.Delay(Simulator::Now() - s.probeStart - s.probeDuration);
            ++s.stats.beacon_rx;
        }
        return;
    }
    DrDlmaHeader h;
    if (packet->GetSize() < h.GetSerializedSize() + AquaSimTrailer().GetSerializedSize() ||
        !packet->PeekHeader(h))
    {
        return;
    }
    if (id == 0 && h.pktType == DrDlmaHeader::DATA)
    {
        // DATA starts at its slot boundary. Measure the actual one-way flight
        // time after successful decoding, excluding OFDM transmission time.
        auto duration = s.devices.at(0)->GetPhy()->calcTxTime(packet);
        s.metrics.at(h.srcNodeId).last_uplink_delay_s =
            (Simulator::Now() - s.slot * h.txSlotSeq - duration).GetSeconds();
        ++s.stats.ap_data_rx;
        s.stats.ap_last_sinr_db = tr.GetSinr();
    }
    if (h.pktType == DrDlmaHeader::ACK)
    {
        ++s.stats.ack_rx;
    }
}

// Keep the original collision decisions and BER path. A RECEPTION enters
// SignalCacheCallback synchronously; only a BER rejection omits the Rx trace.
template <typename Cache>
class CountedCache : public Cache
{
  public:
    static TypeId GetTypeId()
    {
        const char* name = std::is_same_v<Cache, AquaSimSignalCacheRange>
                               ? "ns3::DrDlmaCountedRange" : "ns3::DrDlmaCountedSinr";
        static TypeId tid = TypeId(name).SetParent<Cache>().template AddConstructor<CountedCache>();
        return tid;
    }

    void SubmitPkt(Ptr<IncomingPacket> pkt) override
    {
        auto& stats = sim->stats;
        const bool ap = this->m_phy->GetDevice()->GetNode()->GetId() == 0;
        const auto status = pkt->status;
        const auto before = stats.phy_rx;
        Cache::SubmitPkt(pkt);
        if (status == AquaSimPacketStamp::COLLISION)
        {
            ++stats.collisions;
            stats.ap_collisions += ap;
        }
        else if (status == AquaSimPacketStamp::RECEPTION && before == stats.phy_rx)
        {
            ++stats.sinr_drops;
            stats.ap_sinr_drops += ap;
        }
    }
};
using CountedRange = CountedCache<AquaSimSignalCacheRange>;
using CountedSinr = CountedCache<AquaSimSignalCacheSINR>;
NS_OBJECT_ENSURE_REGISTERED(CountedRange);
NS_OBJECT_ENSURE_REGISTERED(CountedSinr);

bool
Coords(double x, double y, double z)
{
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(z) &&
           std::max({std::abs(x), std::abs(y), std::abs(z)}) <= 1e7;
}

bool
Validate(const SimConfig& c)
{
    if (c.count < 0 || c.count > 65000 || (c.count && !c.nodes) ||
        (c.channel_mode != 0 && c.channel_mode != 1) ||
        !(c.slot_len > 0.10000001 && c.slot_len <= 3600) ||
        !(c.frequency_khz >= 0.001 && c.frequency_khz < 1000) ||
        !(c.tx_power_w > 0 && c.tx_power_w <= 1e6) ||
        !(c.range_m >= 15000 && c.range_m <= 1e6) || !std::isfinite(c.noise_db) ||
        !Coords(c.ap_x, c.ap_y, c.ap_z) || !c.seed || c.seed >= 4294944443u)
    {
        return false;
    }
    for (int i = 0; i < c.count; ++i)
    {
        const auto& n = c.nodes[i];
        if (!Coords(n.x, n.y, n.z) || n.role < DR || n.role > ALOHA ||
            (n.active != 0 && n.active != 1) ||
            (n.role == TDMA && (!n.frame_len || n.offset >= n.frame_len ||
                                n.x_slots > n.frame_len)) ||
            (n.role == ALOHA && !(n.q >= 0 && n.q <= 1)))
        {
            return false;
        }
    }
    return true;
}

void
Install(const SimConfig& c)
{
    auto& s = *sim;
    s.slot = Seconds(c.slot_len);
    s.range = c.range_m;
    s.metrics.resize(c.count + 1, SimNodeStats{0, 0, 0, 0, -1});
    s.stats.last_ack_target = -1;
    s.stats.ap_last_sinr_db = NAN;
    RngSeedManager::SetSeed(c.seed);
    RngSeedManager::SetRun(1);
    RngSeedManager::ResetNextStreamIndex();
    Config::SetDefault("ns3::AquaSimModulation::preTime", DoubleValue(0.05));
    AquaSimChannelHelper ch;
    ch.SetPropagation("ns3::AquaSimSimplePropagation");
    ch.SetNoiseGenerator("ns3::AquaSimConstNoiseGen", "Noise", DoubleValue(c.noise_db));
    auto up = ch.Create();
    auto down = c.channel_mode == 0 ? ch.Create() : up;
    NodeContainer nodes;
    nodes.Create(c.count + 1);
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(nodes);

    for (int i = 0; i <= c.count; ++i)
    {
        const SimNode n = i == 0 ? SimNode{} : c.nodes[i - 1];
        const char* role = i == 0 ? "Ap" : n.role == DR ? "Dlma" : n.role == TDMA ? "Tdma" : "Aloha";
        auto node = nodes.Get(i);
        const auto pos = i ? Vector(n.x, n.y, n.z) : Vector(c.ap_x, c.ap_y, c.ap_z);
        node->GetObject<MobilityModel>()->SetPosition(pos);
        if (n.role == DR)
        {
            auto bridge = CreateObject<AquaSimRlBridge>();
            node->AggregateObject(bridge);
            const auto dist = CalculateDistance(pos, Vector(c.ap_x, c.ap_y, c.ap_z));
            s.dr.push_back({bridge, i, s.Delay(Seconds(dist / SOUND_SPEED_IN_WATER)), {}, -1});
        }

        AquaSimHelper helper;
        // Install registers the receiver on the incoming channel. SetChannel on
        // the PHY selects its outbound channel without adding any more receivers.
        helper.SetChannel(i == 0 ? up : down);
        helper.SetPhy("ns3::DrDlmaPhyCmn", "Frequency", DoubleValue(c.frequency_khz),
                      "txPower", DoubleValue(c.tx_power_w), "transRange", DoubleValue(c.range_m));
        helper.SetSignalCache(c.channel_mode == 0 ? "ns3::DrDlmaCountedRange"
                                                  : "ns3::DrDlmaCountedSinr");
        helper.SetMac(std::string("ns3::AquaSimMacDr") + role, "SlotLen", TimeValue(s.slot),
                      "ModeId", UintegerValue(2), "DataBytes", UintegerValue(48),
                      "AckBytes", UintegerValue(0), "Active", BooleanValue(i == 0 || n.active));
        auto dev = DynamicCast<AquaSimNetDevice>(helper.Install(node).Get(0));
        s.devices.push_back(dev);
        auto phy = dev->GetPhy();
        phy->SetChannel({i == 0 ? down : up});
        phy->TraceConnectWithoutContext("Tx", MakeBoundCallback(&OnTx, node->GetId()));
        phy->TraceConnectWithoutContext("Rx", MakeBoundCallback(&OnRx, node->GetId()));
        // Enough capacity for long episodes. Energy debits remain PHY-controlled.
        dev->GetEnergyModel()->SetInitialEnergy(1e7);
        dev->GetEnergyModel()->SetEnergy(1e7);
        auto mac = s.Mac(i);
        mac->SetAttribute("ApNodeId", UintegerValue(nodes.Get(0)->GetId()));
        mac->SetAttribute("ApAddress", UintegerValue(sim_get_address(0)));
        if (n.role == TDMA)
        {
            mac->SetAttribute("FrameLen", UintegerValue(n.frame_len));
            mac->SetAttribute("X", UintegerValue(n.x_slots));
            mac->SetAttribute("Offset", UintegerValue(n.offset));
            mac->SetAttribute("SlotMask", UintegerValue(n.slot_mask));
        }
        if (n.role == ALOHA)
        {
            mac->SetAttribute("Q", DoubleValue(n.q));
            mac->AssignStreams(i);
        }
    }
}

// Schedule Stop before Run so the next MAC tick remains pending at the boundary.
int
Advance(int* obs, double* sinr, double* energy)
{
    auto& s = *sim;
    auto k = s.stats.slots;
    Simulator::Stop(s.slot);
    Simulator::Run();
    if (Simulator::Now() != s.slot * (k + 1))
    {
        return -3;
    }
    for (size_t j = 0; j < s.dr.size(); ++j)
    {
        auto& dr = s.dr[j];
        const auto st = dr.bridge->GetStepStats();
        if (st.slotSeq != k)
        {
            return -4;
        }
        // Only actual transmissions create a pending observation. Retain their
        // original deadline if a later ranging transaction changes D.
        if (st.dataSent)
        {
            dr.pending.insert(k + 2ULL * dr.delay);
        }
        const bool sent = dr.pending.erase(k) != 0;
        dr.ackTarget = st.ackReceived ? static_cast<int>(*st.ackTargetId) : -1;
        if (obs)
        {
            obs[j] = sent ? (st.selfSuccess ? 1 : -1)
                          : (st.ackReceived && !st.selfSuccess ? 2 : -2);
            sinr[j] = st.lastSinrDb.value_or(NAN);
            energy[j] = st.energyJ;
        }
    }
    ++s.stats.slots;
    return 0;
}

void
SendBeacon()
{
    auto& s = *sim;
    auto ap = s.devices[0];
    auto src = AquaSimAddress::ConvertFrom(ap->GetAddress());
    auto dst = AquaSimAddress::ConvertFrom(s.devices[s.probeTarget]->GetAddress());
    // A short control frame is too small for a DrDlmaHeader, so cannot be
    // mistaken for a DATA or ACK. The receiver timestamps the PHY Rx trace.
    MacHeader h;
    h.SetSA(src);
    h.SetDA(dst);
    h.SetDemuxPType(MacHeader::UWPTYPE_OTHER);
    AquaSimTrailer tr;
    tr.SetSAddr(src);
    tr.SetDAddr(dst);
    tr.SetNextHop(dst);
    tr.SetModeId(2);
    tr.SetBandId(0);
    tr.SetSinr(0);
    tr.SetRouteTxTime(Simulator::Now());
    auto p = Create<Packet>(4);
    p->AddHeader(h);
    p->AddTrailer(tr);
    s.beaconUid = p->GetUid();
    s.probeDuration = ap->GetPhy()->calcTxTime(p);
    if (!ap->GetMac()->SendDown(p))
    {
        s.beaconUid.reset();
    }
}
} // namespace

extern "C" void
sim_close()
{
    if (!sim)
    {
        return;
    }
    Simulator::Destroy();
    sim.reset();
}

extern "C" int
sim_create(const SimConfig* cfg)
{
    if (!cfg || !Validate(*cfg))
    {
        return -1;
    }
    sim_close();
    try
    {
        sim = std::make_unique<State>();
        Install(*cfg);
        return 0;
    }
    catch (...)
    {
        sim_close();
        return -2;
    }
}

extern "C" int
sim_step(const int* actions, int count, int* obs, double* sinr, double* energy)
{
    if (!sim || count != static_cast<int>(sim->dr.size()) ||
        (count && (!actions || !obs || !sinr || !energy)))
    {
        return -1;
    }
    for (int j = 0; j < count; ++j)
    {
        if (actions[j] != 0 && actions[j] != 1)
        {
            return -1;
        }
    }
    for (int j = 0; j < count; ++j)
    {
        sim->dr[j].bridge->SetAction(actions[j]);
    }
    return Advance(obs, sinr, energy);
}

extern "C" int
sim_set_node_position(int id, double x, double y, double z)
{
    if (!sim || !sim->Valid(id) || !Coords(x, y, z))
    {
        return -1;
    }
    sim->devices[id]->GetNode()->GetObject<MobilityModel>()->SetPosition(Vector(x, y, z));
    return 0;
}

extern "C" int
sim_set_tdma_mask(int id, int bits)
{
    if (!sim || !sim->Valid(id))
    {
        return -1;
    }
    auto mac = DynamicCast<AquaSimMacDrTdma>(sim->Mac(id));
    if (!mac)
    {
        return -1;
    }
    mac->SetSlotMask(static_cast<uint32_t>(bits));
    return 0;
}

extern "C" int
sim_set_node_active(int id, int active)
{
    if (!sim || !sim->Valid(id) || (active != 0 && active != 1))
    {
        return -1;
    }
    sim->Mac(id)->SetActive(active != 0);
    return 0;
}

extern "C" int
sim_measure_delay_slots(int idx)
{
    if (!sim || idx < 0 || static_cast<size_t>(idx) >= sim->dr.size())
    {
        return -1;
    }
    auto& s = *sim;
    if (!s.Mac(0)->IsActive())
    {
        return -5;
    }
    std::vector<bool> active;
    for (size_t i = 0; i < s.devices.size(); ++i)
    {
        active.push_back(s.Mac(i)->IsActive());
        s.Mac(i)->SetActive(false);
    }
    s.probeTarget = s.dr[idx].id;
    s.measured = -1;
    Simulator::ScheduleNow(&SendBeacon);
    const int limit = 2 + static_cast<int>(s.range / SOUND_SPEED_IN_WATER / s.slot.GetSeconds());
    int rc = 0;
    for (int i = 0; i < limit && s.measured < 0; ++i)
    {
        rc = Advance(nullptr, nullptr, nullptr);
        if (rc || !s.beaconUid)
        {
            break;
        }
    }
    for (size_t i = 0; i < active.size(); ++i)
    {
        s.Mac(i)->SetActive(active[i]);
    }
    s.beaconUid.reset();
    if (rc || s.measured < 0)
    {
        return rc ? rc : -5;
    }
    s.dr[idx].delay = s.measured;
    return s.measured;
}

extern "C" int
sim_get_address(int id)
{
    if (!sim || !sim->Valid(id))
    {
        return -1;
    }
    return AquaSimAddress::ConvertFrom(sim->devices[id]->GetAddress()).GetAsInt();
}

extern "C" int
sim_get_ack_target(int idx)
{
    return sim && idx >= 0 && static_cast<size_t>(idx) < sim->dr.size()
               ? sim->dr[idx].ackTarget : -1;
}

extern "C" int
sim_get_node_stats(int id, SimNodeStats* out)
{
    if (!sim || !sim->Valid(id) || !out)
    {
        return -1;
    }
    *out = sim->metrics[id];
    out->energy_j = sim->devices[id]->GetEnergyModel()->GetTotalEnergyConsumption();
    return 0;
}

extern "C" int
sim_get_stats(SimStats* out)
{
    if (!sim || !out)
    {
        return -1;
    }
    *out = sim->stats;
    out->time_s = Simulator::Now().GetSeconds();
    out->energy_j = 0;
    for (auto dev : sim->devices)
    {
        out->energy_j += dev->GetEnergyModel()->GetTotalEnergyConsumption();
    }
    return 0;
}
