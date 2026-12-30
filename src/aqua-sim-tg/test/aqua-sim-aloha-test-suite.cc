#include "ns3/aqua-sim-net-device.h"
#include "ns3/aqua-sim-routing-static.h"
#include "ns3/aqua-sim-tg-module.h"
#include "ns3/core-module.h"
#include "ns3/double.h"
#include "ns3/enum.h"
#include "ns3/mobility-module.h"
#include "ns3/network-module.h"
#include "ns3/packet.h"
#include "ns3/test.h"

#include <array>
#include <initializer_list>
#include <string>
#include <utility>

using namespace ns3;

/**
 * @defgroup aqua-sim-aloha-tests Tests for ALOHA in aqua-sim
 * @ingroup aqua-sim
 * @ingroup tests
 */

namespace
{

constexpr double nodeDistance = 1000.0;
constexpr double transRange = 1500.0;
constexpr uint32_t payloadSize = 50;
const Time pktSendTime = Seconds(1.0);

using RouteSpec = std::array<uint32_t, 3>;

struct AlohaTestTopology
{
    NodeContainer nodes;
    NetDeviceContainer devices;
};

struct RxCounter
{
    bool Receive(Ptr<NetDevice>,
                 Ptr<const Packet>,
                 uint16_t,
                 const Address&,
                 const Address&,
                 NetDevice::PacketType)
    {
        ++count;
        return true;
    }

    uint32_t count{0};
};

AquaSimAddress
GetAquaSimAddress(Ptr<NetDevice> device)
{
    return AquaSimAddress::ConvertFrom(device->GetAddress());
}

template <typename... Ts>
AlohaTestTopology
CreateChainTopology(uint32_t nodeCount, const std::string& routingType, Ts&&... routingArgs)
{
    AquaSimAddress::ResetAllocationIndex();

    AlohaTestTopology topology;
    topology.nodes.Create(nodeCount);

    MobilityHelper mobility;
    Ptr<ListPositionAllocator> positions = CreateObject<ListPositionAllocator>();
    for (uint32_t i = 0; i < nodeCount; ++i)
    {
        positions->Add(Vector(i * nodeDistance, 0.0, 0.0));
    }
    mobility.SetPositionAllocator(positions);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(topology.nodes);

    AquaSimChannelHelper channel;
    AquaSimHelper helper;
    helper.SetChannel(channel.Create());
    helper.SetPhy("ns3::AquaSimPhyCmn",
                  "RXThresh",
                  DoubleValue(0),
                  "txPower",
                  DoubleValue(80),
                  "transRange",
                  DoubleValue(transRange));
    helper.SetMac("ns3::AquaSimPAloha");
    helper.SetRouting(routingType, std::forward<Ts>(routingArgs)...);

    topology.devices = helper.Install(topology.nodes);
    return topology;
}

AquaSimStaticRouting::RouteTable
BuildRouteTable(const NetDeviceContainer& devices, std::initializer_list<RouteSpec> routes)
{
    AquaSimStaticRouting::RouteTable routeTable;
    routeTable.reserve(routes.size());

    for (const auto& route : routes)
    {
        routeTable.emplace_back(GetAquaSimAddress(devices.Get(route[0])).GetAsInt(),
                                GetAquaSimAddress(devices.Get(route[1])).GetAsInt(),
                                GetAquaSimAddress(devices.Get(route[2])).GetAsInt());
    }

    return routeTable;
}

void
ConfigureStaticRoutes(const NetDeviceContainer& devices, std::initializer_list<RouteSpec> routes)
{
    const auto routeTable = BuildRouteTable(devices, routes);

    for (uint32_t i = 0; i < devices.GetN(); ++i)
    {
        auto device = DynamicCast<AquaSimNetDevice>(devices.Get(i));
        NS_ABORT_MSG_IF(device == nullptr, "Expected AquaSimNetDevice");

        auto routing = DynamicCast<AquaSimStaticRouting>(device->GetRouting());
        NS_ABORT_MSG_IF(routing == nullptr, "Expected AquaSimStaticRouting");

        routing->AddRoutes(routeTable);
    }
}

void
ScheduleSend(Ptr<NetDevice> sender, const Address& receiver)
{
    Ptr<Packet> packet = Create<Packet>(payloadSize);

    AquaSimTrailer trailer;
    trailer.SetSAddr(GetAquaSimAddress(sender));
    trailer.SetDAddr(AquaSimAddress::ConvertFrom(receiver));
    trailer.SetModeId(1);
    packet->AddTrailer(trailer);

    sender->Send(packet, receiver, 0);
}

void
RunSimulation(Time stopTime)
{
    Simulator::Stop(stopTime);
    Simulator::Run();
    Simulator::Destroy();
}

} // namespace

/**
 * @ingroup aqua-sim-aloha-tests
 * Test case for single-hop unicast delivery with ALOHA and static routing.
 */
class TestAlohaUnicastSingleHop : public TestCase
{
  public:
    TestAlohaUnicastSingleHop();
    ~TestAlohaUnicastSingleHop() override;

  private:
    void DoRun() override;
};

TestAlohaUnicastSingleHop::TestAlohaUnicastSingleHop()
    : TestCase("ALOHA unicast single-hop delivery over a two-node chain")
{
}

TestAlohaUnicastSingleHop::~TestAlohaUnicastSingleHop()
{
}

void
TestAlohaUnicastSingleHop::DoRun()
{
    const auto topology = CreateChainTopology(2, "ns3::AquaSimStaticRouting");
    ConfigureStaticRoutes(topology.devices, {{{0, 1, 1}}, {{1, 0, 0}}});

    RxCounter sinkRx;
    topology.devices.Get(1)->SetPromiscReceiveCallback(MakeCallback(&RxCounter::Receive, &sinkRx));

    Simulator::Schedule(pktSendTime,
                        &ScheduleSend,
                        topology.devices.Get(0),
                        topology.devices.Get(1)->GetAddress());

    RunSimulation(Seconds(30.0));

    NS_TEST_ASSERT_MSG_EQ(sinkRx.count, 1u, "Single-hop unicast should be received exactly once");
}

/**
 * @ingroup aqua-sim-aloha-tests
 * Test case for multi-hop unicast delivery with ALOHA and static routing.
 */
class TestAlohaUnicastMultiHop : public TestCase
{
  public:
    TestAlohaUnicastMultiHop();
    ~TestAlohaUnicastMultiHop() override;

  private:
    void DoRun() override;
};

TestAlohaUnicastMultiHop::TestAlohaUnicastMultiHop()
    : TestCase("ALOHA unicast multi-hop delivery over a three-node chain")
{
}

TestAlohaUnicastMultiHop::~TestAlohaUnicastMultiHop()
{
}

void
TestAlohaUnicastMultiHop::DoRun()
{
    const auto topology = CreateChainTopology(3, "ns3::AquaSimStaticRouting");
    ConfigureStaticRoutes(topology.devices,
                          {{{0, 2, 1}}, {{1, 2, 2}}, {{2, 0, 1}}, {{1, 0, 0}}});

    RxCounter sinkRx;
    topology.devices.Get(2)->SetPromiscReceiveCallback(MakeCallback(&RxCounter::Receive, &sinkRx));

    Simulator::Schedule(pktSendTime,
                        &ScheduleSend,
                        topology.devices.Get(0),
                        topology.devices.Get(2)->GetAddress());

    RunSimulation(Seconds(60.0));

    NS_TEST_ASSERT_MSG_EQ(sinkRx.count, 1u, "Multi-hop unicast should be received exactly once");
}

/**
 * @ingroup aqua-sim-aloha-tests
 * Test case for single-hop broadcast-next-hop fallback with ALOHA and static routing.
 *
 * 这里的“广播”指静态路由在没有匹配路由项时，将下一跳回退为广播地址。
 */
class TestAlohaBroadcastSingleHop : public TestCase
{
  public:
    TestAlohaBroadcastSingleHop();
    ~TestAlohaBroadcastSingleHop() override;

  private:
    void DoRun() override;
};

TestAlohaBroadcastSingleHop::TestAlohaBroadcastSingleHop()
    : TestCase("ALOHA static-routing broadcast fallback over a two-node chain")
{
}

TestAlohaBroadcastSingleHop::~TestAlohaBroadcastSingleHop()
{
}

void
TestAlohaBroadcastSingleHop::DoRun()
{
    const auto topology =
        CreateChainTopology(2,
                            "ns3::AquaSimStaticRouting",
                            "MissPolicy",
                            EnumValue(AquaSimStaticRouting::ROUTE_MISS_BROADCAST));

    RxCounter sinkRx;
    topology.devices.Get(1)->SetPromiscReceiveCallback(MakeCallback(&RxCounter::Receive, &sinkRx));

    Simulator::Schedule(pktSendTime,
                        &ScheduleSend,
                        topology.devices.Get(0),
                        topology.devices.Get(1)->GetAddress());

    RunSimulation(Seconds(30.0));

    NS_TEST_ASSERT_MSG_EQ(sinkRx.count,
                          1u,
                          "Single-hop static-routing broadcast fallback should reach the destination "
                          "exactly once");
}

/**
 * @ingroup aqua-sim-aloha-tests
 * Test case for multi-hop broadcast-next-hop fallback with ALOHA and static routing.
 *
 * 这里验证链式拓扑中缺失路由项时，相邻链路能够通过广播逐跳转发到达目的节点。
 */
class TestAlohaBroadcastMultiHop : public TestCase
{
  public:
    TestAlohaBroadcastMultiHop();
    ~TestAlohaBroadcastMultiHop() override;

  private:
    void DoRun() override;
};

TestAlohaBroadcastMultiHop::TestAlohaBroadcastMultiHop()
    : TestCase("ALOHA static-routing broadcast fallback over a three-node chain")
{
}

TestAlohaBroadcastMultiHop::~TestAlohaBroadcastMultiHop()
{
}

void
TestAlohaBroadcastMultiHop::DoRun()
{
    const auto topology =
        CreateChainTopology(3,
                            "ns3::AquaSimStaticRouting",
                            "MissPolicy",
                            EnumValue(AquaSimStaticRouting::ROUTE_MISS_BROADCAST));

    RxCounter sinkRx;
    topology.devices.Get(2)->SetPromiscReceiveCallback(MakeCallback(&RxCounter::Receive, &sinkRx));

    Simulator::Schedule(pktSendTime,
                        &ScheduleSend,
                        topology.devices.Get(0),
                        topology.devices.Get(2)->GetAddress());

    RunSimulation(Seconds(60.0));

    NS_TEST_ASSERT_MSG_EQ(sinkRx.count,
                          1u,
                          "Multi-hop static-routing broadcast fallback should reach the destination "
                          "exactly once");
}

/**
 * @ingroup aqua-sim-aloha-tests
 * TestSuite for aqua-sim ALOHA behavior.
 */
class AquaSimAlohaTestSuite : public TestSuite
{
  public:
    AquaSimAlohaTestSuite();
};

AquaSimAlohaTestSuite::AquaSimAlohaTestSuite()
    : TestSuite("aqua-sim-aloha", Type::UNIT)
{
    AddTestCase(new TestAlohaUnicastSingleHop, TestCase::Duration::QUICK);
    AddTestCase(new TestAlohaUnicastMultiHop, TestCase::Duration::QUICK);
    AddTestCase(new TestAlohaBroadcastSingleHop, TestCase::Duration::QUICK);
    AddTestCase(new TestAlohaBroadcastMultiHop, TestCase::Duration::QUICK);
}

/**
 * @ingroup aqua-sim-aloha-tests
 * Static variable for test initialization.
 */
static AquaSimAlohaTestSuite s_aquaSimAlohaTestSuite;
