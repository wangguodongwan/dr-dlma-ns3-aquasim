// SPDX-License-Identifier: GPL-2.0-only
// Saturated sources. Only the stock MAC generates control packets or retries.
#include "ns3/aqua-sim-helper.h"
#include "ns3/aqua-sim-header.h"
#include "ns3/aqua-sim-header-mac.h"
#include "ns3/aqua-sim-mac-sfama.h"
#include "ns3/aqua-sim-net-device.h"
#include "ns3/aqua-sim-routing.h"
#include "ns3/aqua-sim-trailer.h"
#include "ns3/core-module.h"
#include "ns3/mobility-helper.h"
#include "ns3/node-container.h"
#include <array>
#include <iomanip>
#include <map>
#include <set>
using namespace ns3;
namespace {
using H = SFamaHeader;
std::array<Ptr<AquaSimNetDevice>, 5> dev;
std::array<unsigned, 4> tx{}, rx{}, success{};
std::array<double, 5> lastData{}, lastRts{}, lastDecoded{};
std::array<uint64_t, 5> uid{};
std::set<uint64_t> acked, delivered;
double latency{}, handshake{}, controlTime{}, dataTime{}, sinrSum{};
std::map<int, int> ids;
double Now() { return Simulator::Now().GetSeconds(); }
AquaSimAddress Addr(int id) { return AquaSimAddress::ConvertFrom(dev[id]->GetAddress()); }

// Receive only the MAC's genuine SendUp calls at the sink.
class Endpoint : public AquaSimRouting {
 public:
    static TypeId GetTypeId() {
        static TypeId tid = TypeId("ns3::SfamaEndpoint").SetParent<AquaSimRouting>()
                                .AddConstructor<Endpoint>();
        return tid;
    }
    bool Recv(Ptr<Packet> p, const Address&, uint16_t) override {
        delivered.insert(p->GetUid());
        return true;
    }
    bool TxProcess(Ptr<Packet>, const Address&, uint16_t) override { return false; }
    int64_t AssignStreams(int64_t) override { return 0; }
};
NS_OBJECT_ENSURE_REGISTERED(Endpoint);

void Offer(int i) {
    AquaSimTrailer tr;
    tr.SetSAddr(Addr(i));
    tr.SetDAddr(Addr(0));
    tr.SetNextHop(Addr(0));
    tr.SetModeId(2);
    tr.SetBandId(0);
    tr.SetSinr(0);
    tr.SetRouteTxTime(Simulator::Now());
    auto p = Create<Packet>(48);
    p->AddTrailer(tr);
    DynamicCast<AquaSimSFama>(dev[i]->GetMac())->TxProcess(p);
}
void Tx(int i, Ptr<Packet> pkt, double) {
    auto p = pkt->Copy();
    AquaSimPacketStamp stamp;
    p->RemoveHeader(stamp);
    H h;
    p->PeekHeader(h);
    int type = h.getPktType();
    ++tx.at(type);
    auto duration = dev[i]->GetPhy()->calcTxTime(p).GetSeconds();
    if (type == H::RTS) {
        controlTime = duration;
        lastRts[i] = Now();
    } else if (type == H::DATA) {
        dataTime = duration;
        lastData[i] = Now();
    } else if (type == H::ACK) {
        int j = ids.at(h.GetDA().GetAsInt());
        NS_ABORT_MSG_IF(i || lastDecoded[j] <= lastData[j], "ACK without decoded DATA");
        if (acked.insert(uid[j]).second) {
            ++success[j-1];
            latency += Now() - lastData[j];
            handshake += Now() - lastRts[j];
        }
    }
}
void Rx(int i, Ptr<Packet> p, double) {
    H h;
    p->PeekHeader(h);
    if (h.GetDA() != Addr(i)) return;
    int type = h.getPktType();
    ++rx.at(type);
    if (type == H::DATA && i == 0) {
        int j = ids.at(h.GetSA().GetAsInt());
        uid[j] = p->GetUid();
        lastDecoded[j] = Now();
        AquaSimTrailer tr;
        p->PeekTrailer(tr);
        sinrSum += tr.GetSinr();
    }
    if (type == H::ACK && i) Simulator::ScheduleNow(&Offer, i);
}
template <class T> void Print(const T& list) {
    std::cout << "[";
    bool first = true;
    for (auto x : list) {
        if (!first) std::cout << ",";
        std::cout << x;
        first = false;
    }
    std::cout << "]";
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 4) return 1;
    int seed = std::stoi(argv[1]), seconds = std::stoi(argv[2]), single = std::stoi(argv[3]);
    RngSeedManager::SetSeed(seed);
    RngSeedManager::SetRun(1);
    Config::SetDefault("ns3::AquaSimModulation::preTime", DoubleValue(.05));
    AquaSimChannelHelper ch;
    ch.SetPropagation("ns3::AquaSimSimplePropagation");
    ch.SetNoiseGenerator("ns3::AquaSimConstNoiseGen","Noise",DoubleValue(65));
    auto up = ch.Create(), down = single ? up : ch.Create();
    NodeContainer nodes;
    nodes.Create(5);
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(nodes);
    Vector pos[] = {{0,0,0},{1500,0,0},{0,3000,0},{-4500,0,0},{0,-6000,0}};
    for (int i=0; i<5; ++i) {
        auto node = nodes.Get(i);
        node->GetObject<MobilityModel>()->SetPosition(pos[i]);
        AquaSimHelper helper;
        helper.SetChannel(i ? down : up);
        helper.SetPhy("ns3::DrDlmaPhyCmn", "Frequency", DoubleValue(8),
                      "txPower", DoubleValue(80), "transRange", DoubleValue(22000));
        helper.SetSignalCache(single ? "ns3::AquaSimSignalCacheSINR" : "ns3::AquaSimSignalCacheRange");
        helper.SetMac("ns3::AquaSimSFama");
        helper.SetRouting("ns3::SfamaEndpoint");
        dev[i] = DynamicCast<AquaSimNetDevice>(helper.Install(node).Get(0));
        ids[Addr(i).GetAsInt()] = i;
        auto phy = dev[i]->GetPhy();
        phy->SetChannel({i ? up : down});
        phy->TraceConnectWithoutContext("Tx", MakeBoundCallback(&Tx,i));
        phy->TraceConnectWithoutContext("Rx", MakeBoundCallback(&Rx,i));
        dev[i]->GetEnergyModel()->SetInitialEnergy(1e7);
        dev[i]->GetEnergyModel()->SetEnergy(1e7);
        if (i) for (int k=0; k<3; ++k) Simulator::Schedule(Seconds(.1), &Offer, i);
    }
    Simulator::Stop(Seconds(seconds));
    Simulator::Run();
    std::array<double,5> energies;
    for (int i=0; i<5; ++i) energies[i]=dev[i]->GetEnergyModel()->GetTotalEnergyConsumption();
    auto n = acked.size();
    unsigned matched=0;
    for (auto u : acked) matched += delivered.count(u);
    std::cout << std::setprecision(13) << R"({"tx":)";
    Print(tx);
    std::cout << R"(,"rx":)";
    Print(rx);
    std::cout << R"(,"success":)";
    Print(success);
    std::cout << R"(,"energy":)";
    Print(energies);
    std::cout << R"(,"delivered":)" << matched << R"(,"delay":)" << (n ? latency/n : 0)
              << R"(,"rts_to_ack":)" << (n ? handshake/n : 0)
              << R"(,"ctrl_s":)" << controlTime << R"(,"data_s":)" << dataTime
              << R"(,"sinr":)" << (rx[H::DATA] ? sinrSum/rx[H::DATA] : 0)
              << R"(,"sfama_slot_s":)" << .01+22000./1500+controlTime << "}" << std::endl;
    Simulator::Destroy();
    for (auto& d : dev) d=nullptr;
    return n && matched && rx[H::ACK] ? 0 : 2;
}
