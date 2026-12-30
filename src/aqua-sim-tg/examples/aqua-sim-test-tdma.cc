/**
 * Date:2026
 * Author: SpinachAn <anbn22@mails.jlu.edu.cn>
 */

#include "ns3/applications-module.h"
#include "ns3/aqua-sim-tg-module.h"
#include "ns3/callback.h"
#include "ns3/core-module.h"
#include "ns3/log.h"
#include "ns3/mobility-module.h"
#include "ns3/network-module.h"

#include <iostream>

/*
 * TDMA Example
 *
 * Topology:
 * N ---->  N  -----> N -----> D
 *
 * 链式拓扑, 间距1.5km, 通信距离2km, 地址从左开始依次为 1~4
 *
 * 实例1:
 *      1 Frame 有 3 slots, slot 时长 5s, Device_1 生成数据
 */

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("TDMA");

int
main(int argc, char* argv[])
{
    Time appStart{"5s"};
    Time appStop{"200s"};
    Time simStop{"500s"};

    uint nodeNum = 4;
    uint Nsend = 1;
    uint payloadSize = 50; // bytes
    uint dataRate = 80;    // bps
    double traffic = 0.01; // pps

    LogComponentEnable("AquaSimTDMA", LOG_LEVEL_INFO);
    LogComponentEnable("AquaSimTDMA", LOG_PREFIX_NODE);

    CommandLine cmd;
    cmd.Parse(argc, argv);

    // GlobalValue::Bind("SimulatorImplementationType", StringValue("ns3::RealtimeSimulatorImpl"));

    std::cout << "-----------Initializing simulation-----------\n";

    std::cout << "Creating Nodes\n";
    NodeContainer nodesCon;
    nodesCon.Create(nodeNum);

    std::cout << "Creating Positions\n";
    Ptr<ListPositionAllocator> positions = CreateObject<ListPositionAllocator>();
    Vector pos{100.0, 100.0, 10.0};
    for ([[maybe_unused]] const auto& node : nodesCon)
    {
        positions->Add(pos);
        pos.x += 1500;
    }

    std::cout << "Configuring AquaSim Protocol Stack\n";
    AquaSimChannelHelper channel;
    AquaSimHelper asHelper;
    asHelper.SetChannel(channel.Create());
    asHelper.SetPhy("ns3::AquaSimPhyFDM", "transRange", DoubleValue(2000.0));
    asHelper.SetRouting("ns3::AquaSimStaticRouting");
    asHelper.SetMac("ns3::AquaSimTDMA",
                    "SlotLen",
                    TimeValue(Seconds(5)),
                    "SlotNum",
                    UintegerValue(3));

    std::cout << "Installing AquaSim Devices\n";
    NetDeviceContainer devices;
    devices = asHelper.Install(nodesCon);

    std::cout << "Installing Mobility\n";
    MobilityHelper mobility;
    mobility.SetPositionAllocator(positions);
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(nodesCon);

    std::cout << "Installing AquaSim Sockets\n";
    AquaSimSocketHelper socketHelper;
    socketHelper.Install(nodesCon);

    // PacketSocketAddress socket;
    AquaSimSocketAddress socket;
    socket.SetAllDevices();
    socket.SetDestinationAddress(AquaSimAddress(4));
    socket.SetProtocol(0); // protocol number

    OnOffNdHelper app("ns3::AquaSimSocketFactory", Address(socket));
    app.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));
    app.SetAttribute("DataRate", DataRateValue(dataRate));
    app.SetAttribute("PacketSize", UintegerValue(payloadSize));
    app.SetAttribute("Nsend", UintegerValue(Nsend));
    app.SetAttribute("traffic", DoubleValue(traffic));
    app.SetAttribute("stopSend", DoubleValue(appStop.GetSeconds()));

    ApplicationContainer apps = app.Install(nodesCon);
    apps.Start(appStart);
    apps.Stop(appStop);

    Packet::EnablePrinting(); // for debugging purposes
    std::cout << "-----------Running Simulation-----------\n";
    Simulator::Stop(simStop);
    Simulator::Run();
    Simulator::Destroy();

    std::cout << "fin.\n";
    return 0;
}
