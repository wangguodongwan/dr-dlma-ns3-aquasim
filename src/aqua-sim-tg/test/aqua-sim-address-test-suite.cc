// Include a header file from your module to test.
// #include "ns3/aqua-sim-tg.h"
#include "ns3/aqua-sim-address.h"
#include "ns3/header.h"
#include "ns3/ipv4-address.h"
#include "ns3/packet.h"
#include "ns3/test.h"

#include <iostream>
#include <type_traits>

using namespace ns3;

/**
 * @defgroup aqua-sim-address-tests Tests for aqua-sim-address
 * @ingroup aqua-sim-address
 * @ingroup tests
 */

/**
 * @ingroup aqua-sim-address-tests
 * Test case for AquaSimAddress initialization, copy, comparison, and conversion.
 */
class TestAquaSimAddressBasic : public TestCase
{
  public:
    TestAquaSimAddressBasic();
    ~TestAquaSimAddressBasic() override;

  private:
    void DoRun() override;
};

TestAquaSimAddressBasic::TestAquaSimAddressBasic()
    : TestCase("Test basic initialization, copy, comparison and type conversion")
{
}

TestAquaSimAddressBasic::~TestAquaSimAddressBasic()
{
}

void
TestAquaSimAddressBasic::DoRun()
{
    // 测试构造函数
    AquaSimAddress addr1(10);
    AquaSimAddress addr2(20);
    AquaSimAddress addr3(10);
    NS_TEST_ASSERT_MSG_EQ(addr1.GetAsInt(), 10, "Constructor or GetAsInt failed");

    // 测试比较运算符
    NS_TEST_ASSERT_MSG_EQ(addr1 == addr3, true, "Equality(==) operator failed");
    NS_TEST_ASSERT_MSG_EQ(addr1 != addr2, true, "Inequality(!=) operator failed");
    NS_TEST_ASSERT_MSG_EQ(addr1 < addr2, true, "Less-than(<) operator failed");

    // 测试内存拷贝
    uint8_t buffer[2];
    addr2.CopyTo(buffer);
    AquaSimAddress addrfrom;
    addrfrom.CopyFrom(buffer);
    NS_TEST_ASSERT_MSG_EQ(addr2, addrfrom, "CopyTo or CopyFrom failed");

    // 测试类型转换
    Address genericAddr = addr1.ConvertTo();
    NS_TEST_ASSERT_MSG_EQ(AquaSimAddress::IsMatchingType(genericAddr),
                          true,
                          "ConvertTo or IsMatchingType failed");
    auto addrFromGeneric = AquaSimAddress::ConvertFrom(genericAddr);
    NS_TEST_ASSERT_MSG_EQ(addr1, addrFromGeneric, "ConvertFrom failed");

    // 测试Ipv4转换
    // ! -- 当前仅支持8位地址
    if constexpr (std::is_same_v<AquaSimAddress, AquaSim8Address>)
    {
        Ipv4Address ip("10.1.1.5");
        AquaSimAddress aquaFromIp = AquaSimAddress::IpToAquaAddress(ip);
        NS_TEST_ASSERT_MSG_EQ(aquaFromIp.GetAsInt(), 5, "IpToAquaAddress failed");
        Ipv4Address ipFromAqua = AquaSimAddress::AquaAddressToIp(aquaFromIp);
        NS_TEST_ASSERT_MSG_EQ(ipFromAqua.Get() & 0xff, ip.Get() & 0xff, "AquaAddressToIp failed");
    }

    // 测试广播地址
    AquaSimAddress broadcastAddr = AquaSimAddress::GetBroadcast();
    NS_TEST_ASSERT_MSG_EQ(broadcastAddr.IsBroadcast(), true, "GetBroadcast or IsBroadcast failed");
    AquaSimAddress manuallyBroadcastAddr((sizeof(AquaSimAddress) == 1) ? 0xff : 0x01ff);
    NS_TEST_ASSERT_MSG_EQ(manuallyBroadcastAddr.IsBroadcast(),
                          true,
                          "Broadcast address value incorrect");
}

/**
 * @ingroup aqua-sim-address-tests
 * Test case for AquaSimAddress I/O operations.
 */
class TestAquaSimAddressIO : public TestCase
{
  public:
    TestAquaSimAddressIO();
    ~TestAquaSimAddressIO() override;

  private:
    void DoRun() override;
};

TestAquaSimAddressIO::TestAquaSimAddressIO()
    : TestCase("Test formatted output (operator<<),  (operator>>) is not implemented")
{
}

TestAquaSimAddressIO::~TestAquaSimAddressIO()
{
}

void
TestAquaSimAddressIO::DoRun()
{
    const auto fmt = AquaSimAddressFormat::GetFormat();
    AquaSimAddress addr(171); // 0xAB
    std::stringstream ss;

    // 测试输出操作符
    ss << addr;
    std::string result = ss.str();
    if (fmt == AquaSimAddressFormat::DEC)
    {
        NS_TEST_ASSERT_MSG_NE(result.find("171"),
                              std::string::npos,
                              "DEC output should contain '171'");
    }
    else if (fmt == AquaSimAddressFormat::HEX)
    {
        // 不强制要求是否带 0x / 是否补零 / 大小写，仅要求包含 AB
        const bool hasAb =
            (result.find("ab") != std::string::npos) || (result.find("AB") != std::string::npos);
        NS_TEST_ASSERT_MSG_EQ(hasAb, true, "HEX output should contain 'AB' for 0xAB");
    }
    else
    {
        NS_TEST_ASSERT_MSG_EQ(true, false, "Unknown AquaSimAddressFormat");
    }

    // TODO: 测试输入操作符 -- 实现输入操作符后启用此测试
}

/**
 * @ingroup aqua-sim-address-tests
 * Test case for Allocation
 */
class TestAquaSimAddressAllocation : public TestCase
{
  public:
    TestAquaSimAddressAllocation();
    ~TestAquaSimAddressAllocation() override;

  private:
    void DoRun() override;
};

TestAquaSimAddressAllocation::TestAquaSimAddressAllocation()
    : TestCase("Test automatic allocation and space exhaustion")
{
}

TestAquaSimAddressAllocation::~TestAquaSimAddressAllocation()
{
}

void
TestAquaSimAddressAllocation::DoRun()
{
    // 重置分配索引，确保测试环境纯净
    AquaSim8Address::ResetAllocationIndex();

    // 连续分配地址直到耗尽
    if constexpr (std::is_same_v<AquaSimAddress, AquaSim16Address>)
    {
        for (uint i = 1; i < 0x01ff; ++i)
        {
            if (i % 0xff == 0)
            {
                // 跳过广播地址
                continue;
            }
            AquaSim16Address addr = AquaSim16Address::Allocate();
            NS_TEST_ASSERT_MSG_EQ(static_cast<uint>(addr.GetAsInt()),
                                  i,
                                  "Allocated address does not match expected value");
        }
    }
    else
    {
        for (uint i = 1; i < 0xff; ++i)
        {
            AquaSim8Address addr = AquaSim8Address::Allocate();
            NS_TEST_ASSERT_MSG_EQ(static_cast<uint>(addr.GetAsInt()),
                                  i,
                                  "Allocated address does not match expected value");
        }
    }
}

/**
 * @ingroup aqua-sim-address-tests
 * Test case for Serialization and Deserialization
 */
class TestAquaSimAddressSerialize : public TestCase
{
  public:
    TestAquaSimAddressSerialize();
    ~TestAquaSimAddressSerialize() override;

  private:
    void DoRun() override;
};

class AquaSimAddressHeaderTest : public Header
{
  public:
    AquaSimAddressHeaderTest() = default;
    ~AquaSimAddressHeaderTest() override = default;

    static TypeId GetTypeId()
    {
        static TypeId tid =
            TypeId("ns3::AquaSimAddressHeaderTest").SetParent<Header>().SetGroupName("AquaSim");
        return tid;
    }

    TypeId GetInstanceTypeId() const override
    {
        return GetTypeId();
    }

    void SetBitWidth(uint32_t bits)
    {
        NS_ASSERT_MSG(bits == 8 || bits == 16, "Bit width must be 8 or 16");
        m_bits = bits;
    }

    uint32_t GetBitWidth() const
    {
        return m_bits;
    }

    uint32_t GetSerializedSize() const override
    {
        return (m_bits == 16) ? 4 : 2;
    }

    void Serialize(Buffer::Iterator start) const override
    {
        if (m_bits == 16)
        {
            start.WriteU16(static_cast<uint16_t>(m_src.GetAsInt()));
            start.WriteU16(static_cast<uint16_t>(m_dst.GetAsInt()));
        }
        else
        {
            start.WriteU8(static_cast<uint8_t>(m_src.GetAsInt()));
            start.WriteU8(static_cast<uint8_t>(m_dst.GetAsInt()));
        }
    }

    uint32_t Deserialize(Buffer::Iterator start) override
    {
        if (m_bits == 16)
        {
            const uint16_t srcInt = start.ReadU16();
            const uint16_t dstInt = start.ReadU16();
            m_src = AquaSimAddress(srcInt);
            m_dst = AquaSimAddress(dstInt);
            return 4;
        }
        else
        {
            const uint8_t srcInt = start.ReadU8();
            const uint8_t dstInt = start.ReadU8();
            m_src = AquaSimAddress(srcInt);
            m_dst = AquaSimAddress(dstInt);
            return 2;
        }
    }

    void Print(std::ostream& os) const override
    {
        os << "Src: " << m_src << " Dst: " << m_dst;
    }

    void SetAddr(const AquaSimAddress& src, const AquaSimAddress& dst)
    {
        m_src = src;
        m_dst = dst;
    }

    AquaSimAddress GetSrc() const
    {
        return m_src;
    }

    AquaSimAddress GetDst() const
    {
        return m_dst;
    }

  private:
    uint32_t m_bits{(std::is_same_v<AquaSimAddress, AquaSim16Address> ? 16 : 8)};
    AquaSimAddress m_src{0};
    AquaSimAddress m_dst{0};
};

TestAquaSimAddressSerialize::TestAquaSimAddressSerialize()
    : TestCase("Test serialization and deserialization")
{
}

TestAquaSimAddressSerialize::~TestAquaSimAddressSerialize()
{
}

void
TestAquaSimAddressSerialize::DoRun()
{
    AquaSimAddressHeaderTest header1;
    AquaSimAddressHeaderTest header2;
    Ptr<Packet> packet = Create<Packet>();
    header1.SetBitWidth(8);
    header1.SetAddr(AquaSimAddress(22), AquaSimAddress(24));
    packet->AddHeader(header1);
    header2.SetBitWidth(16);
    header2.SetAddr(AquaSimAddress(23), AquaSimAddress::GetBroadcast());
    packet->AddHeader(header2);
    // 反序列化第一个头
    packet->RemoveHeader(header2);
    NS_TEST_ASSERT_MSG_EQ(header2.GetSrc().GetAsInt(),
                          23,
                          "Deserialized source address does not match expected value");
    NS_TEST_ASSERT_MSG_EQ(header2.GetDst().GetAsInt(),
                          AquaSimAddress::GetBroadcast().GetAsInt(),
                          "Deserialized destination address does not match expected value");
    // 反序列化第二个头
    packet->PeekHeader(header1);
    NS_TEST_ASSERT_MSG_EQ(header1.GetSrc().GetAsInt(),
                          22,
                          "Deserialized source address does not match expected value");
    NS_TEST_ASSERT_MSG_EQ(header1.GetDst().GetAsInt(),
                          24,
                          "Deserialized destination address does not match expected value");
}

/**
 * @ingroup aqua-sim-address-tests
 * TestSuite for module aqua-sim-address
 */
class AquaSimAddressTestSuite : public TestSuite
{
  public:
    AquaSimAddressTestSuite();
};

AquaSimAddressTestSuite::AquaSimAddressTestSuite()
    : TestSuite("aqua-sim-address", Type::UNIT)
{
    // TestDuration for TestCase can be QUICK, EXTENSIVE or TAKES_FOREVER
    AquaSimAddressFormat::SetFormat(AquaSimAddressFormat::DEC);
    AddTestCase(new TestAquaSimAddressBasic, TestCase::Duration::QUICK);
    AddTestCase(new TestAquaSimAddressIO, TestCase::Duration::QUICK);
    AddTestCase(new TestAquaSimAddressAllocation, TestCase::Duration::QUICK);
    AddTestCase(new TestAquaSimAddressSerialize, TestCase::Duration::QUICK);
}

// Do not forget to allocate an instance of this TestSuite
/**
 * @ingroup aqua-sim-address-tests
 * Static variable for test initialization
 */
static AquaSimAddressTestSuite saquaSimAddressTestSuite;
