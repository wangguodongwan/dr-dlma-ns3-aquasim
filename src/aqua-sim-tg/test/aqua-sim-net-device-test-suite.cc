// Include a header file from your module to test.
// #include "ns3/aqua-sim-tg.h"
#include "ns3/aqua-sim-helper.h"
#include "ns3/aqua-sim-net-device.h"

// An essential include is test.h
#include "ns3/double.h"
#include "ns3/packet.h"
#include "ns3/test.h"

using namespace ns3;

// Add a doxygen group for tests.
// If you have more than one test, this should be in only one of them.
/**
 * @defgroup aqua-sim-tests Tests for aqua-sim
 * @ingroup aqua-sim
 * @ingroup tests
 */

/**
 * TODO: 大概分这么几种测试
 * 1. 使用helper分别配置各个模块，可成功创建并配置到NetDevice上
 *    --> MAC/PHY/ROUTING/SYNC/LOC/ATTACK等模块
 * 2. 协议栈连通性测试，满足协议栈上下行要求的配置可正确链接
 * 3. AquaSimNetDevice上下行数据发送测试，流程正常，可成功触发统计回调
 */
/**
 * @ingroup aqua-sim-tests
 * Test for basic operations (con/de struction, setters/getters).
 */
class TestAquaSimNetDeviceBasic : public TestCase
{
  public:
    TestAquaSimNetDeviceBasic();
    ~TestAquaSimNetDeviceBasic() override;

    template <typename T>
    void IsConnected(Ptr<T> layer);

  private:
    void DoRun() override;
};

// Add some help text to this case to describe what it is intended to test
TestAquaSimNetDeviceBasic::TestAquaSimNetDeviceBasic()
    : TestCase("Test basic setters/getters of AquaSimNetDevice")
{
}

TestAquaSimNetDeviceBasic::~TestAquaSimNetDeviceBasic()
{
}

template <typename T>
void
TestAquaSimNetDeviceBasic::IsConnected(Ptr<T> layer)
{
    // layer必须有Ptr<AquaSimNetDevice> GetDevice() const方法
    NS_TEST_EXPECT_MSG_NE(layer->GetDevice(),
                          nullptr,
                          "Layer is not connected to AquaSimNetDevice");
}

void
TestAquaSimNetDeviceBasic::DoRun()
{
    // 通过helper创建NetDevice
    // 1. MAC only: 仅包含PHY/MAC
    // 2. Layer pure: 包含PHY/MAC/ROUTING纵向协议栈
    // TODO: 3. Layer full: 包含pure + SYNC/LOC/ATTACK其它模块
    Ptr<Node> nodeDevMACOnly = CreateObject<Node>();
    Ptr<Node> nodeDevLayerPure = CreateObject<Node>();
    Ptr<Node> nodeDevLayerFull = CreateObject<Node>();

    AquaSimChannelHelper channel;
    AquaSimHelper aquaProtocol;
    aquaProtocol.Clear();
    aquaProtocol.SetChannel(channel.Create());
    aquaProtocol.SetPhy("ns3::AquaSimPhyCmn",
                        "RXThresh",
                        DoubleValue(0),
                        "txPower",
                        DoubleValue(80),
                        "transRange",
                        DoubleValue(1500.0));
    aquaProtocol.SetSignalCache("ns3::AquaSimSignalCacheRange");
    aquaProtocol.SetSinrChecker("ns3::AquaSimThresholdSinrChecker");
    aquaProtocol.SetEnergyModel("ns3::AquaSimEnergyModel");
    // 1. MAC only
    aquaProtocol.SetMac("ns3::AquaSimBroadcastMac");
    aquaProtocol.Install(nodeDevMACOnly);
    // 2. Layer pure
    aquaProtocol.SetRouting("ns3::AquaSimStaticRouting");
    aquaProtocol.Install(nodeDevLayerPure);
    // 3. Layer full
    // aquaProtocol.SetSync("ns3::AquaSimSyncBasic");
    // aquaProtocol.SetLocalization("ns3::AquaSimLocBasic");
    // aquaProtocol.SetAttackModel("ns3::AquaSimAttackNull");
    // aquaProtocol.Install(nodeDevLayerFull);

    // 验证各层设置正确 (Loc/Sync/Attack暂不测试)
    auto devMACOnly = DynamicCast<AquaSimNetDevice>(nodeDevMACOnly->GetDevice(0));
    IsConnected(devMACOnly->GetPhy());
    IsConnected(devMACOnly->GetMac());
    NS_TEST_EXPECT_MSG_EQ(devMACOnly->GetRouting(),
                          nullptr,
                          "Routing layer should be null for MAC only device");

    auto devLayerPure = DynamicCast<AquaSimNetDevice>(nodeDevLayerPure->GetDevice(0));
    IsConnected(devLayerPure->GetPhy());
    IsConnected(devLayerPure->GetMac());
    IsConnected(devLayerPure->GetRouting());

    // 验证各层连接正确 (Loc/Sync/Attack暂不测试)
    // TODO: 没想好应该怎么测试
}

/**
 * @ingroup aqua-sim-tests
 * Test for basic operations (con/de struction, setters/getters).
 */
class TestAquaSimNetDevicePktForwardAndTracing : public TestCase
{
  public:
    TestAquaSimNetDevicePktForwardAndTracing();
    ~TestAquaSimNetDevicePktForwardAndTracing() override;

  private:
    void DoRun() override;
};

// Add some help text to this case to describe what it is intended to test
TestAquaSimNetDevicePktForwardAndTracing::TestAquaSimNetDevicePktForwardAndTracing()
    : TestCase("Test AquaSimNetDevice packet forwarding and tracing")
{
}

TestAquaSimNetDevicePktForwardAndTracing::~TestAquaSimNetDevicePktForwardAndTracing()
{
}

void
TestAquaSimNetDevicePktForwardAndTracing::DoRun()
{
}

/**
 * @ingroup aqua-sim-net-device-tests
 * TestSuite for module aqua-sim-net-device
 */
class AquaSimNetDeviceTestSuite : public TestSuite
{
  public:
    AquaSimNetDeviceTestSuite();
};

AquaSimNetDeviceTestSuite::AquaSimNetDeviceTestSuite()
    : TestSuite("aqua-sim-net-device", Type::UNIT)
{
    // TestDuration for TestCase can be QUICK, EXTENSIVE or TAKES_FOREVER
    AddTestCase(new TestAquaSimNetDeviceBasic, TestCase::Duration::QUICK);
}

// Do not forget to allocate an instance of this TestSuite
/**
 * @ingroup aqua-sim-net-device-tests
 * Static variable for test initialization
 */
static AquaSimNetDeviceTestSuite saquaSimNetDeviceTestSuite;
