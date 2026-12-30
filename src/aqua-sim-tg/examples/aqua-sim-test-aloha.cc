/*
 * Date:2021
 * Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 */

#include "ns3/applications-module.h"
#include "ns3/aqua-sim-tg-module.h"
#include "ns3/callback.h"
#include "ns3/core-module.h"
#include "ns3/log.h"
#include "ns3/mobility-module.h"
#include "ns3/network-module.h"

#include <fstream>
#include <iostream>
#include <unistd.h>

/*
 * PMAC
 *
 * String topology:
 * S---->  N  -----> N -----> N -----> D
 *
 */

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("Pmac");

int
main(int argc, char* argv[])
{
    double appStop = 1000; // seconds
    double simStop = 3000; // seconds
    int nodes = 3;
    uint32_t m_dataRate = 80;
    uint32_t m_packetSize = 32;
    int Nsend = 1;
    double traffic = 0.01;
    // double range = 20;

    LogComponentEnable("AquaSimPAloha", LOG_DEBUG);
    LogComponentEnable("AquaSimPAloha", LOG_LEVEL_INFO);
    LogComponentEnable("AquaSimPAloha", LOG_PREFIX_ALL);
    LogComponentDisable("AquaSimPAloha", LOG_PREFIX_FUNC);
    LogComponentEnable("AquaSimStaticRouting", LOG_DEBUG);
    LogComponentEnable("AquaSimStaticRouting", LOG_LEVEL_INFO);
    LogComponentEnable("AquaSimStaticRouting", LOG_PREFIX_ALL);
    LogComponentDisable("AquaSimStaticRouting", LOG_PREFIX_FUNC);
    // LogComponentEnable("AquaSimPhyCmn", LOG_LEVEL_DEBUG);
    // LogComponentEnable("AquaSimSimplePropagation", LOG_LEVEL_DEBUG);
    // LogComponentEnable("AquaSimSignalCache", LOG_LEVEL_DEBUG);

    // to change on the fly
    CommandLine cmd;
    cmd.AddValue("simStop", "Length of simulation", simStop);
    cmd.AddValue("nodes", "Amount of regular underwater nodes", nodes);
    cmd.Parse(argc, argv);

    // GlobalValue::Bind ("SimulatorImplementationType", StringValue
    // ("ns3::RealtimeSimulatorImpl"));

    std::cout << "-----------Initializing simulation-----------\n";

    NodeContainer nodesCon;
    nodesCon.Create(nodes);

    AquaSimSocketHelper socketHelper;
    socketHelper.Install(nodesCon);

    AquaSimChannelHelper channel;
    // channel.SetPropagation("ns3::AquaSimSimplePropagation");
    // channel.SetPropagation("ns3::AquaSimBellhopPropagation");

    AquaSimHelper asHelper;
    asHelper.SetChannel(channel.Create());
    // asHelper.SetRouting("ns3::AquaSimStaticRouting", "RouteFile", StringValue("2.txt"));
    // asHelper.SetRouting("ns3::AquaSimStaticRouting",
    //                     "MissPolicy",
    //                     EnumValue(AquaSimStaticRouting::ROUTE_MISS_BROADCAST));
    asHelper.SetRouting("ns3::AquaSimStaticRouting",
                        "MissPolicy",
                        EnumValue(AquaSimStaticRouting::ROUTE_MISS_DROP),
                        "RouteTable",
                        StringValue(
                            "{1, 2, 2};{1, 3, 2};{2, 1, 1};{2, 3, 3};{3, 1, 2};{3, 2, 2}"));
    asHelper.SetMac("ns3::AquaSimPAloha");
    // asHelper.SetSignalCache("ns3::AquaSimSignalCacheSINR");
    // asHelper.SetPhyAttribute("transRange", DoubleValue(2500.0));

    // asHelper.SetPhy("ns3::AquaSimPhyCmn");
    // asHelper.SetPhy("ns3::AquaSimPhyFDM");
    // asHelper.SetPhyAttribute("transRange", DoubleValue(1500.0));

    MobilityHelper mobility;
    NetDeviceContainer devices;
    Ptr<ListPositionAllocator> position = CreateObject<ListPositionAllocator>();

    Vector boundry = Vector((1000), (1010), 100);

    std::cout << "Creating Nodes\n";
    for (uint32_t i = 0; i < nodesCon.GetN(); ++i)
    {
        position->Add(boundry);
        boundry.x = 1000;
        boundry.y += 1000;
    }
    devices = asHelper.Install(nodesCon);
    std::cout << "Creating Nodes End\n";

    mobility.SetPositionAllocator(position);
    mobility.SetMobilityModel("ns3::RandomWalk2dMobilityModel",
                              "Mode",
                              StringValue("Time"),
                              "Time",
                              StringValue("2s"),
                              "Speed",
                              // StringValue("ns3::UniformRandomVariable[Min=0|Max=0]"), "Bounds",
                              StringValue("ns3::UniformRandomVariable[Min=0|Max=0]"),
                              "Bounds",
                              StringValue("0|100000|0|100000"));

    mobility.Install(nodesCon);

    // PacketSocketAddress socket;
    AquaSimSocketAddress socket;
    socket.SetAllDevices();
    socket.SetDestinationAddress(
        devices.Get(2)->GetAddress()); // Set dest to first sink (nodes+1 device)
    socket.SetProtocol(0);

    OnOffNdHelper app("ns3::AquaSimSocketFactory", Address(socket));
    // app.SetAttribute("OnTime",
    // StringValue("ns3::ExponentialRandomVariable[Mean=100|Bound=0.0]"));
    app.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));
    // app.SetAttribute ("Interval", StringValue
    // ("ns3::ExponentialRandomVariable[Mean=0.01|Bound=0.0]"));
    app.SetAttribute("DataRate", DataRateValue(m_dataRate));
    app.SetAttribute("PacketSize", UintegerValue(m_packetSize));
    app.SetAttribute("Nsend", UintegerValue(Nsend));
    app.SetAttribute("traffic", DoubleValue(traffic));
    app.SetAttribute("stopSend", DoubleValue(appStop));

    ApplicationContainer apps = app.Install(nodesCon);
    apps.Start(Seconds(5));
    apps.Stop(Seconds(simStop));

    Packet::EnablePrinting(); // for debugging purposes
    std::cout << "-----------Running Simulation-----------\n";
    Simulator::Stop(Seconds(simStop));
    Simulator::Run();
    Simulator::Destroy();

    std::cout << "fin.\n";
    return 0;
}
