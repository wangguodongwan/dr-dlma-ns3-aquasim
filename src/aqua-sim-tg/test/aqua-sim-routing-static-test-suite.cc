#include "ns3/aqua-sim-header-routing.h"
#include "ns3/aqua-sim-helper.h"
#include "ns3/aqua-sim-mac-aloha-pure.h"
#include "ns3/aqua-sim-net-device.h"
#include "ns3/aqua-sim-routing-static.h"
#include "ns3/aqua-sim-trailer.h"
#include "ns3/core-module.h"
#include "ns3/double.h"
#include "ns3/enum.h"
#include "ns3/mobility-module.h"
#include "ns3/network-module.h"
#include "ns3/packet.h"
#include "ns3/string.h"
#include "ns3/test.h"

#include <array>
#include <cstdio>
#include <fstream>
#include <initializer_list>
#include <sstream>
#include <string>
#include <utility>

using namespace ns3;

/**
 * @defgroup aqua-sim-static-routing-tests Tests for static routing in aqua-sim
 * @ingroup aqua-sim
 * @ingroup tests
 */

namespace
{

constexpr double transRange = 1500.0;
constexpr uint32_t payloadSize = 48;

using RouteSpec = std::tuple<int, int, int>;

/**
 * To access node, device and routing objects conveniently during tests.
 */
struct StaticRoutingNodeForTest
{
    Ptr<Node> node;
    Ptr<AquaSimNetDevice> device;
    Ptr<AquaSimStaticRouting> routing;
};

/**
 * Auto Destroy Simulator on scope exit.
 */
struct SimulatorCleanup
{
    ~SimulatorCleanup()
    {
        Simulator::Destroy();
    }
};

/**
 * Remove the temporary route file on scope exit.
 */
struct RouteFileGuard
{
    std::string path;

    ~RouteFileGuard()
    {
        if (!path.empty())
        {
            std::remove(path.c_str());
        }
    }
};

/**
 * Count packets delivered to upper layers.
 */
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

/**
 * Create one static-routing node with ALOHA.
 * @param routingArgs Routing attributes passed to AquaSimHelper::SetRouting.
 * @return One-node test context.
 */
template <typename... Ts>
StaticRoutingNodeForTest
CreateStaticRoutingNode(Ts&&... routingArgs)
{
    AquaSimAddress::ResetAllocationIndex();

    StaticRoutingNodeForTest context;
    context.node = CreateObject<Node>();

    MobilityHelper mobility;
    Ptr<ListPositionAllocator> positions = CreateObject<ListPositionAllocator>();
    positions->Add(Vector(0.0, 0.0, 0.0));
    mobility.SetPositionAllocator(positions);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(context.node);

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
    helper.SetRouting("ns3::AquaSimStaticRouting", std::forward<Ts>(routingArgs)...);

    NetDeviceContainer devices = helper.Install(context.node);
    context.device = DynamicCast<AquaSimNetDevice>(devices.Get(0));
    context.routing = DynamicCast<AquaSimStaticRouting>(context.device->GetRouting());

    NS_ABORT_MSG_IF(context.device == nullptr, "Expected AquaSimNetDevice");
    NS_ABORT_MSG_IF(context.routing == nullptr, "Expected AquaSimStaticRouting");

    return context;
}

/**
 * Run scheduled initialization events.
 */
void
RunInitialization()
{
    Simulator::Stop(Seconds(0));
    Simulator::Run();
}

/**
 * Create a route file with global tuples.
 * @param routes Route tuples in {current, dst, nextHop} form.
 * @return Temporary file handle.
 */
RouteFileGuard
CreateRouteFile(std::initializer_list<RouteSpec> routes)
{
    static uint32_t routeFileId = 0;

    std::ostringstream filename;
    filename << "aqua-sim-static-routing-test-" << routeFileId++ << ".txt";

    std::ofstream ofs(filename.str(), std::ios::trunc);
    NS_ABORT_MSG_IF(!ofs.is_open(), "Failed to create route file");

    for (const auto& route : routes)
    {
        ofs << std::get<0>(route) << " " << std::get<1>(route) << " " << std::get<2>(route) << "\n";
    }

    return {filename.str()};
}

/**
 * Build one payload packet with trailer only.
 * @param src Source address.
 * @param dst Destination address.
 * @return Packet for TxProcess tests.
 */
Ptr<Packet>
MakeUpperPacket(AquaSimAddress src, AquaSimAddress dst)
{
    Ptr<Packet> packet = Create<Packet>(payloadSize);

    AquaSimTrailer trailer;
    trailer.SetSAddr(src);
    trailer.SetDAddr(dst);
    trailer.SetModeId(1);
    packet->AddTrailer(trailer);

    return packet;
}

/**
 * Build one routed packet for Recv tests.
 * @param src Source address in routing header.
 * @param dst Destination address in routing header.
 * @param forwards Forward count in routing header.
 * @return Packet with routing header and trailer.
 */
Ptr<Packet>
MakeRoutedPacket(AquaSimAddress src, AquaSimAddress dst, uint16_t forwards)
{
    Ptr<Packet> packet = MakeUpperPacket(src, dst);

    RoutingHeader routingHeader;
    routingHeader.SetSA(src);
    routingHeader.SetDA(dst);
    routingHeader.SetNumForwards(forwards);
    packet->AddHeader(routingHeader);

    return packet;
}

/**
 * Decode the forwarded packet after MAC enqueue.
 * @param packet Forwarded packet.
 * @param alohaHeader Parsed ALOHA header.
 * @param routingHeader Parsed routing header.
 * @param trailer Parsed trailer.
 */
void
DecodeForwardedPacket(Ptr<Packet> packet,
                      PAlohaHeader& alohaHeader,
                      RoutingHeader& routingHeader,
                      AquaSimTrailer& trailer)
{
    Ptr<Packet> copy = packet->Copy();
    copy->RemoveHeader(alohaHeader);
    copy->RemoveHeader(routingHeader);
    copy->PeekTrailer(trailer);
}

/**
 * Hold one TxProcess result.
 */
struct TxProcessResult
{
    bool ok;
    PAlohaHeader alohaHeader;
    RoutingHeader routingHeader;
    AquaSimTrailer trailer;
};

/**
 * Run TxProcess and decode the forwarded packet.
 * @param routing Static routing instance.
 * @param dst Destination address.
 * @return TxProcess result and decoded headers.
 */
TxProcessResult
RunTxProcess(Ptr<AquaSimStaticRouting> routing, AquaSimAddress dst)
{
    const AquaSimAddress self = AquaSimAddress::ConvertFrom(routing->GetDevice()->GetAddress());
    Ptr<Packet> packet = MakeUpperPacket(self, dst);

    TxProcessResult result;
    result.ok = routing->TxProcess(packet, dst, 0);
    DecodeForwardedPacket(packet, result.alohaHeader, result.routingHeader, result.trailer);
    return result;
}

} // namespace

/**
 * @ingroup aqua-sim-static-routing-tests
 * Test RouteFile attribute initialization.
 */
class StaticRoutingFileAttrInitTest : public TestCase
{
  public:
    StaticRoutingFileAttrInitTest();

  private:
    void DoRun() override;
};

StaticRoutingFileAttrInitTest::StaticRoutingFileAttrInitTest()
    : TestCase("Static routing initializes routes from RouteFile attribute")
{
}

void
StaticRoutingFileAttrInitTest::DoRun()
{
    SimulatorCleanup cleanup;
    RouteFileGuard routeFile = CreateRouteFile({{1, 3, 2}, {9, 3, 8}});

    const auto context = CreateStaticRoutingNode("RouteFile", StringValue(routeFile.path));
    RunInitialization();

    TxProcessResult result = RunTxProcess(context.routing, AquaSimAddress(3));

    NS_TEST_ASSERT_MSG_EQ(result.ok, true, "TxProcess should succeed");
    NS_TEST_ASSERT_MSG_EQ(result.routingHeader.GetSA(),
                          AquaSimAddress(1),
                          "Source address mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.routingHeader.GetDA(),
                          AquaSimAddress(3),
                          "Destination address mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.routingHeader.GetNumForwards(), 1, "Forward count mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.trailer.GetNextHop(), AquaSimAddress(2), "Next hop mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.alohaHeader.GetDA(), AquaSimAddress(2), "MAC next hop mismatch");
}

/**
 * @ingroup aqua-sim-static-routing-tests
 * Test RouteTable attribute initialization.
 */
class StaticRoutingTableAttrInitTest : public TestCase
{
  public:
    StaticRoutingTableAttrInitTest();

  private:
    void DoRun() override;
};

StaticRoutingTableAttrInitTest::StaticRoutingTableAttrInitTest()
    : TestCase("Static routing initializes routes from RouteTable attribute")
{
}

void
StaticRoutingTableAttrInitTest::DoRun()
{
    SimulatorCleanup cleanup;

    const auto context =
        CreateStaticRoutingNode("RouteTable",
                                AquaSimStaticRouting::RouteTableValue(
                                    AquaSimStaticRouting::RouteTable{{1, 3, 2}, {7, 3, 6}}));
    RunInitialization();

    TxProcessResult result = RunTxProcess(context.routing, AquaSimAddress(3));

    NS_TEST_ASSERT_MSG_EQ(result.ok, true, "TxProcess should succeed");
    NS_TEST_ASSERT_MSG_EQ(result.routingHeader.GetSA(),
                          AquaSimAddress(1),
                          "Source address mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.routingHeader.GetDA(),
                          AquaSimAddress(3),
                          "Destination address mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.routingHeader.GetNumForwards(), 1, "Forward count mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.trailer.GetNextHop(), AquaSimAddress(2), "Next hop mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.alohaHeader.GetDA(), AquaSimAddress(2), "MAC next hop mismatch");
}

/**
 * @ingroup aqua-sim-static-routing-tests
 * Test AddRoutes initialization.
 */
class StaticRoutingAddRoutesInitTest : public TestCase
{
  public:
    StaticRoutingAddRoutesInitTest();

  private:
    void DoRun() override;
};

StaticRoutingAddRoutesInitTest::StaticRoutingAddRoutesInitTest()
    : TestCase("Static routing initializes routes from AddRoutes")
{
}

void
StaticRoutingAddRoutesInitTest::DoRun()
{
    SimulatorCleanup cleanup;

    const auto context = CreateStaticRoutingNode();
    context.routing->AddRoutes({{1, 3, 2}, {8, 3, 7}});
    RunInitialization();

    TxProcessResult result = RunTxProcess(context.routing, AquaSimAddress(3));

    NS_TEST_ASSERT_MSG_EQ(result.ok, true, "TxProcess should succeed");
    NS_TEST_ASSERT_MSG_EQ(result.routingHeader.GetSA(),
                          AquaSimAddress(1),
                          "Source address mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.routingHeader.GetDA(),
                          AquaSimAddress(3),
                          "Destination address mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.routingHeader.GetNumForwards(), 1, "Forward count mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.trailer.GetNextHop(), AquaSimAddress(2), "Next hop mismatch");
    NS_TEST_ASSERT_MSG_EQ(result.alohaHeader.GetDA(), AquaSimAddress(2), "MAC next hop mismatch");
}

/**
 * @ingroup aqua-sim-static-routing-tests
 * Test delivery on destination branch.
 */
class StaticRoutingDestRecvTest : public TestCase
{
  public:
    StaticRoutingDestRecvTest();

  private:
    void DoRun() override;
};

StaticRoutingDestRecvTest::StaticRoutingDestRecvTest()
    : TestCase("Static routing delivers packets addressed to this node")
{
}

void
StaticRoutingDestRecvTest::DoRun()
{
    SimulatorCleanup cleanup;
    const auto context = CreateStaticRoutingNode();
    RunInitialization();

    RxCounter counter;
    context.device->SetPromiscReceiveCallback(MakeCallback(&RxCounter::Receive, &counter));

    const AquaSimAddress self = AquaSimAddress::ConvertFrom(context.device->GetAddress());
    Ptr<Packet> packet = MakeRoutedPacket(AquaSimAddress(2), self, 0);

    const bool ok = context.routing->Recv(packet, self, 0);
    NS_TEST_ASSERT_MSG_EQ(ok, true, "Destination packet should be accepted");
    NS_TEST_ASSERT_MSG_EQ(counter.count, 1u, "Destination packet should be sent up once");
    NS_TEST_ASSERT_MSG_EQ(context.routing->SendUpPktCount(), 1, "SendUp count mismatch");
}

/**
 * @ingroup aqua-sim-static-routing-tests
 * Test loop rejection.
 */
class StaticRoutingDeadLoopTest : public TestCase
{
  public:
    StaticRoutingDeadLoopTest();

  private:
    void DoRun() override;
};

StaticRoutingDeadLoopTest::StaticRoutingDeadLoopTest()
    : TestCase("Static routing rejects dead-loop packets")
{
}

void
StaticRoutingDeadLoopTest::DoRun()
{
    SimulatorCleanup cleanup;
    const auto context = CreateStaticRoutingNode();
    RunInitialization();

    const AquaSimAddress self = AquaSimAddress::ConvertFrom(context.device->GetAddress());
    Ptr<Packet> packet = MakeRoutedPacket(self, AquaSimAddress(3), 1);

    const bool ok = context.routing->Recv(packet, AquaSimAddress(3), 0);
    NS_TEST_ASSERT_MSG_EQ(ok, false, "Dead-loop packet should be dropped");
    NS_TEST_ASSERT_MSG_EQ(context.routing->SendUpPktCount(),
                          0,
                          "Dead-loop packet should not go up");
}

/**
 * @ingroup aqua-sim-static-routing-tests
 * Test route-miss drop branch.
 */
class StaticRoutingMissDropTest : public TestCase
{
  public:
    StaticRoutingMissDropTest();

  private:
    void DoRun() override;
};

StaticRoutingMissDropTest::StaticRoutingMissDropTest()
    : TestCase("Static routing drops packets on route miss by default")
{
}

void
StaticRoutingMissDropTest::DoRun()
{
    SimulatorCleanup cleanup;
    const auto context = CreateStaticRoutingNode();
    RunInitialization();

    Ptr<Packet> packet = MakeRoutedPacket(AquaSimAddress(2), AquaSimAddress(3), 0);

    const bool ok = context.routing->Recv(packet, AquaSimAddress(3), 0);
    NS_TEST_ASSERT_MSG_EQ(ok, false, "Route miss should drop by default");
}

/**
 * @ingroup aqua-sim-static-routing-tests
 * Test route-miss broadcast branch.
 */
class StaticRoutingMissBcastTest : public TestCase
{
  public:
    StaticRoutingMissBcastTest();

  private:
    void DoRun() override;
};

StaticRoutingMissBcastTest::StaticRoutingMissBcastTest()
    : TestCase("Static routing broadcasts packets on route miss when configured")
{
}

void
StaticRoutingMissBcastTest::DoRun()
{
    SimulatorCleanup cleanup;
    const auto context =
        CreateStaticRoutingNode("MissPolicy",
                                EnumValue(AquaSimStaticRouting::ROUTE_MISS_BROADCAST));
    RunInitialization();

    Ptr<Packet> packet = MakeRoutedPacket(AquaSimAddress(2), AquaSimAddress(3), 0);

    const bool ok = context.routing->Recv(packet, AquaSimAddress(3), 0);
    NS_TEST_ASSERT_MSG_EQ(ok, true, "Broadcast route miss should be forwarded");

    PAlohaHeader alohaHeader;
    RoutingHeader routingHeader;
    AquaSimTrailer trailer;
    DecodeForwardedPacket(packet, alohaHeader, routingHeader, trailer);

    NS_TEST_ASSERT_MSG_EQ(routingHeader.GetNumForwards(), 1, "Forward count mismatch");
    NS_TEST_ASSERT_MSG_EQ(trailer.GetNextHop(),
                          AquaSimAddress::GetBroadcast(),
                          "Route miss should use broadcast next hop");
    NS_TEST_ASSERT_MSG_EQ(alohaHeader.GetDA(),
                          AquaSimAddress::GetBroadcast(),
                          "MAC should send to broadcast");
}

/**
 * @ingroup aqua-sim-static-routing-tests
 * Test forwarding with a matched route.
 */
class StaticRoutingForwardTest : public TestCase
{
  public:
    StaticRoutingForwardTest();

  private:
    void DoRun() override;
};

StaticRoutingForwardTest::StaticRoutingForwardTest()
    : TestCase("Static routing forwards packets with a matched next hop")
{
}

void
StaticRoutingForwardTest::DoRun()
{
    SimulatorCleanup cleanup;
    const auto context = CreateStaticRoutingNode();
    context.routing->AddRoutes({{1, 3, 2}});
    RunInitialization();

    Ptr<Packet> packet = MakeRoutedPacket(AquaSimAddress(4), AquaSimAddress(3), 0);

    const bool ok = context.routing->Recv(packet, AquaSimAddress(3), 0);
    NS_TEST_ASSERT_MSG_EQ(ok, true, "Matched route should forward packet");

    PAlohaHeader alohaHeader;
    RoutingHeader routingHeader;
    AquaSimTrailer trailer;
    DecodeForwardedPacket(packet, alohaHeader, routingHeader, trailer);

    NS_TEST_ASSERT_MSG_EQ(routingHeader.GetNumForwards(), 1, "Forward count mismatch");
    NS_TEST_ASSERT_MSG_EQ(trailer.GetNextHop(), AquaSimAddress(2), "Next hop mismatch");
    NS_TEST_ASSERT_MSG_EQ(alohaHeader.GetDA(), AquaSimAddress(2), "MAC next hop mismatch");
}

/**
 * @ingroup aqua-sim-static-routing-tests
 * Test source-side TxProcess path.
 */
class StaticRoutingTxProcessTest : public TestCase
{
  public:
    StaticRoutingTxProcessTest();

  private:
    void DoRun() override;
};

StaticRoutingTxProcessTest::StaticRoutingTxProcessTest()
    : TestCase("Static routing TxProcess adds header and forwards from source")
{
}

void
StaticRoutingTxProcessTest::DoRun()
{
    SimulatorCleanup cleanup;
    const auto context = CreateStaticRoutingNode();
    context.routing->AddRoutes({{1, 3, 2}});
    RunInitialization();

    const AquaSimAddress self = AquaSimAddress::ConvertFrom(context.device->GetAddress());
    Ptr<Packet> packet = MakeUpperPacket(self, AquaSimAddress(3));

    const bool ok = context.routing->TxProcess(packet, AquaSimAddress(3), 0);
    NS_TEST_ASSERT_MSG_EQ(ok, true, "TxProcess should forward source packet");

    PAlohaHeader alohaHeader;
    RoutingHeader routingHeader;
    AquaSimTrailer trailer;
    DecodeForwardedPacket(packet, alohaHeader, routingHeader, trailer);

    NS_TEST_ASSERT_MSG_EQ(routingHeader.GetSA(), self, "Source address mismatch");
    NS_TEST_ASSERT_MSG_EQ(routingHeader.GetDA(), AquaSimAddress(3), "Destination address mismatch");
    NS_TEST_ASSERT_MSG_EQ(routingHeader.GetNumForwards(), 1, "Forward count mismatch");
    NS_TEST_ASSERT_MSG_EQ(trailer.GetNextHop(), AquaSimAddress(2), "Next hop mismatch");
    NS_TEST_ASSERT_MSG_EQ(alohaHeader.GetDA(), AquaSimAddress(2), "MAC next hop mismatch");
}

/**
 * @ingroup aqua-sim-static-routing-tests
 * TestSuite for static routing behavior.
 * 1. Route initialization from RouteFile attribute.
 * 2. Route initialization from RouteTable attribute.
 * 3. Route initialization from AddRoutes.
 * 4. Delivery of packets addressed to this node.
 * 5. Rejection of dead-loop packets.
 * 6. Route miss handling with drop.
 * 7. Route miss handling with broadcast.
 * 8. Forwarding of packets with a matched route.
 * 9. Source-side TxProcess path.
 */
class AquaSimStaticRoutingTestSuite : public TestSuite
{
  public:
    AquaSimStaticRoutingTestSuite();
};

AquaSimStaticRoutingTestSuite::AquaSimStaticRoutingTestSuite()
    : TestSuite("aqua-sim-static-routing", Type::UNIT)
{
    AddTestCase(new StaticRoutingFileAttrInitTest, TestCase::Duration::QUICK);
    AddTestCase(new StaticRoutingTableAttrInitTest, TestCase::Duration::QUICK);
    AddTestCase(new StaticRoutingAddRoutesInitTest, TestCase::Duration::QUICK);
    AddTestCase(new StaticRoutingDestRecvTest, TestCase::Duration::QUICK);
    AddTestCase(new StaticRoutingDeadLoopTest, TestCase::Duration::QUICK);
    AddTestCase(new StaticRoutingMissDropTest, TestCase::Duration::QUICK);
    AddTestCase(new StaticRoutingMissBcastTest, TestCase::Duration::QUICK);
    AddTestCase(new StaticRoutingForwardTest, TestCase::Duration::QUICK);
    AddTestCase(new StaticRoutingTxProcessTest, TestCase::Duration::QUICK);
}

/**
 * @ingroup aqua-sim-static-routing-tests
 * Static variable for test initialization.
 */
static AquaSimStaticRoutingTestSuite s_aquaSimStaticRoutingTestSuite;
