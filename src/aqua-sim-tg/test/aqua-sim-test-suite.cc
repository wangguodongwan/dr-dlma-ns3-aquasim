// Include a header file from your module to test.
// #include "ns3/aqua-sim-tg.h"

// An essential include is test.h
#include "ns3/test.h"

// Do not put your test classes in namespace ns3.  You may find it useful
// to use the using directive to access the ns3 namespace directly
using namespace ns3;

// Add a doxygen group for tests.
// If you have more than one test, this should be in only one of them.
/**
 * @defgroup aqua-sim-tests Tests for aqua-sim
 * @ingroup aqua-sim
 * @ingroup tests
 */

// This is an example TestCase.
/**
 * @ingroup aqua-sim-tests
 * Test case for feature 1
 */
class AquaSimTestCase1 : public TestCase
{
  public:
    AquaSimTestCase1();
    ~AquaSimTestCase1() override;

  private:
    void DoRun() override;
};

// Add some help text to this case to describe what it is intended to test
AquaSimTestCase1::AquaSimTestCase1()
    : TestCase("AquaSim test case (does nothing)")
{
}

// This destructor does nothing but we include it as a reminder that
// the test case should clean up after itself
AquaSimTestCase1::~AquaSimTestCase1()
{
}

//
// This method is the pure virtual method from class TestCase that every
// TestCase must implement
//
void
AquaSimTestCase1::DoRun()
{
    // A wide variety of test macros are available in src/core/test.h
    NS_TEST_ASSERT_MSG_EQ(true, true, "true doesn't equal true for some reason");
    // Use this one for floating point comparisons
    NS_TEST_ASSERT_MSG_EQ_TOL(0.01, 0.01, 0.001, "Numbers are not equal within tolerance");
}

// The TestSuite class names the TestSuite, identifies what type of TestSuite,
// and enables the TestCases to be run.  Typically, only the constructor for
// this class must be defined

/**
 * @ingroup aqua-sim-tests
 * TestSuite for module aqua-sim
 */
class AquaSimTestSuite : public TestSuite
{
  public:
    AquaSimTestSuite();
};

AquaSimTestSuite::AquaSimTestSuite()
    : TestSuite("aqua-sim", Type::UNIT)
{
    // TestDuration for TestCase can be QUICK, EXTENSIVE or TAKES_FOREVER
    AddTestCase(new AquaSimTestCase1, TestCase::Duration::QUICK);
}

// Do not forget to allocate an instance of this TestSuite
/**
 * @ingroup aqua-sim-tests
 * Static variable for test initialization
 */
static AquaSimTestSuite saquaSimTestSuite;
