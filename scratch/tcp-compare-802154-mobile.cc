#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/internet-module.h"
#include "ns3/lr-wpan-module.h"
#include "ns3/mobility-module.h"
#include "ns3/network-module.h"
#include "ns3/sixlowpan-module.h"

#include <algorithm>
#include <filesystem>
#include <fstream>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("TcpCompare802154Mobile");

static uint64_t g_txPackets = 0;
static uint64_t g_txBytes = 0;
static uint64_t g_rxPackets = 0;
static uint64_t g_rxBytes = 0;

void
TxTrace(Ptr<const Packet> packet)
{
    g_txPackets++;
    g_txBytes += packet->GetSize();
}

void
RxTrace(Ptr<const Packet> packet, const Address&)
{
    g_rxPackets++;
    g_rxBytes += packet->GetSize();
}

int
main(int argc, char* argv[])
{
    std::string tcpVariant = "TcpNewReno";
    std::string outputCsv = "results/802154-mobile/summary.csv";

    uint32_t nNodes = 20;
    uint32_t nFlows = 10;
    uint32_t packetsPerSecond = 100;
    uint32_t packetSize = 128;
    double speed = 5.0;
    double simTime = 10.0;
    double areaSide = 120.0;
    double txEnergyPerPacketJ = 0.00035;
    double rxEnergyPerPacketJ = 0.00020;

    CommandLine cmd(__FILE__);
    cmd.AddValue("tcpVariant", "Tcp variant (TcpNewReno/TcpEnewReno/TcpModEnewReno)", tcpVariant);
    cmd.AddValue("outputCsv", "Summary output CSV path", outputCsv);
    cmd.AddValue("nodes", "Number of nodes", nNodes);
    cmd.AddValue("flows", "Number of TCP flows", nFlows);
    cmd.AddValue("pps", "Packets per second per flow", packetsPerSecond);
    cmd.AddValue("packetSize", "Packet size in bytes", packetSize);
    cmd.AddValue("speed", "Node speed (m/s)", speed);
    cmd.AddValue("simTime", "Simulation time (s)", simTime);
    cmd.AddValue("areaSide", "Square area side length (m)", areaSide);
    cmd.AddValue("txEnergyPerPacketJ", "Energy proxy per transmitted packet (J)", txEnergyPerPacketJ);
    cmd.AddValue("rxEnergyPerPacketJ", "Energy proxy per received packet (J)", rxEnergyPerPacketJ);
    cmd.Parse(argc, argv);

    g_txPackets = 0;
    g_txBytes = 0;
    g_rxPackets = 0;
    g_rxBytes = 0;

    Config::SetDefault("ns3::TcpL4Protocol::SocketType", StringValue("ns3::" + tcpVariant));
    Config::SetDefault("ns3::TcpSocket::SegmentSize", UintegerValue(460));

    NodeContainer nodes;
    nodes.Create(nNodes);

    Ptr<PositionAllocator> positionAlloc =
        CreateObjectWithAttributes<RandomRectanglePositionAllocator>(
            "X",
            StringValue("ns3::UniformRandomVariable[Min=0.0|Max=" + std::to_string(areaSide) + "]"),
            "Y",
            StringValue("ns3::UniformRandomVariable[Min=0.0|Max=" + std::to_string(areaSide) + "]"));

    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::RandomWaypointMobilityModel",
                              "PositionAllocator",
                              PointerValue(positionAlloc),
                              "Speed",
                              StringValue("ns3::ConstantRandomVariable[Constant=" +
                                          std::to_string(speed) + "]"),
                              "Pause",
                              StringValue("ns3::ConstantRandomVariable[Constant=0.0]"));
    mobility.Install(nodes);

    LrWpanHelper lrwpan;
    NetDeviceContainer lrwpanDevs = lrwpan.Install(nodes);
    lrwpan.CreateAssociatedPan(lrwpanDevs, 0x1234);

    SixLowPanHelper sixlowpan;
    NetDeviceContainer sixDevs = sixlowpan.Install(lrwpanDevs);

    InternetStackHelper internet;
    internet.Install(nodes);

    Ipv6AddressHelper ipv6;
    ipv6.SetBase(Ipv6Address("2001:1::"), Ipv6Prefix(64));
    Ipv6InterfaceContainer ifaces = ipv6.Assign(sixDevs);

    for (uint32_t i = 0; i < nNodes; ++i)
    {
        ifaces.SetForwarding(i, true);
        ifaces.SetDefaultRouteInAllNodes(i);
    }

    uint16_t basePort = 8000;
    uint64_t appBitrate = static_cast<uint64_t>(packetsPerSecond) * packetSize * 8;
    std::string rateStr = std::to_string(appBitrate) + "bps";

    for (uint32_t i = 0; i < nFlows; ++i)
    {
        uint32_t src = i % nNodes;
        uint32_t dst = (i + nNodes / 2 + i) % nNodes;
        if (src == dst)
        {
            dst = (dst + 1) % nNodes;
        }

        uint16_t port = basePort + i;

        PacketSinkHelper sink("ns3::TcpSocketFactory", Inet6SocketAddress(Ipv6Address::GetAny(), port));
        ApplicationContainer sinkApp = sink.Install(nodes.Get(dst));
        sinkApp.Start(Seconds(0.5));
        sinkApp.Stop(Seconds(simTime));
        DynamicCast<PacketSink>(sinkApp.Get(0))
            ->TraceConnectWithoutContext("Rx", MakeCallback(&RxTrace));

        Ipv6Address dstAddr = ifaces.GetAddress(dst, 1);
        OnOffHelper source("ns3::TcpSocketFactory", Inet6SocketAddress(dstAddr, port));
        source.SetAttribute("PacketSize", UintegerValue(packetSize));
        source.SetAttribute("DataRate", DataRateValue(DataRate(rateStr)));
        source.SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=1]"));
        source.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));

        ApplicationContainer srcApp = source.Install(nodes.Get(src));
        srcApp.Start(Seconds(1.0 + 0.01 * i));
        srcApp.Stop(Seconds(simTime));
        srcApp.Get(0)->TraceConnectWithoutContext("Tx", MakeCallback(&TxTrace));
    }

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(simTime));
    Simulator::Run();

    monitor->CheckForLostPackets();
    auto stats = monitor->GetFlowStats();

    double delaySum = 0.0;
    uint64_t delayPkts = 0;
    for (const auto& flow : stats)
    {
        delaySum += flow.second.delaySum.GetSeconds();
        delayPkts += flow.second.rxPackets;
    }

    double throughputKbps = (simTime > 0.0) ? (g_rxBytes * 8.0 / simTime / 1000.0) : 0.0;
    double avgDelayMs = (delayPkts > 0) ? ((delaySum / delayPkts) * 1000.0) : 0.0;
    double pdr = (g_txPackets > 0) ? (static_cast<double>(g_rxPackets) / g_txPackets) : 0.0;
    double dropRatio = (g_txPackets > 0) ? (static_cast<double>(g_txPackets - g_rxPackets) / g_txPackets) : 0.0;

    double energyJ = g_txPackets * txEnergyPerPacketJ + g_rxPackets * rxEnergyPerPacketJ;

    std::filesystem::create_directories(std::filesystem::path(outputCsv).parent_path());
    bool writeHeader = !std::filesystem::exists(outputCsv);
    std::ofstream out(outputCsv, std::ios::app);
    if (writeHeader)
    {
        out << "Variant,Nodes,Flows,Pps,Speed,SimTime,ThroughputKbps,DelayMs,PDR,DropRatio,EnergyJ\n";
    }

    out << tcpVariant << "," << nNodes << "," << nFlows << "," << packetsPerSecond << "," << speed << ","
        << simTime << "," << throughputKbps << "," << avgDelayMs << "," << pdr << "," << dropRatio << ","
        << energyJ << "\n";

    Simulator::Destroy();
    return 0;
}
