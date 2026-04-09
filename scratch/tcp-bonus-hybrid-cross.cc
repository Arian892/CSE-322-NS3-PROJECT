#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/csma-module.h"
#include "ns3/energy-module.h"
#include "ns3/flow-monitor-module.h"
#include "ns3/internet-module.h"
#include "ns3/mobility-module.h"
#include "ns3/network-module.h"
#include "ns3/wifi-module.h"
#include "ns3/wifi-radio-energy-model-helper.h"
#include "ns3/yans-wifi-helper.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <numeric>
#include <vector>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("TcpBonusHybridCross");

double
ComputeJainFairness(const std::vector<double>& values)
{
    if (values.empty())
    {
        return 0.0;
    }
    double sum = std::accumulate(values.begin(), values.end(), 0.0);
    if (sum <= 0.0)
    {
        return 0.0;
    }
    double sumSq = 0.0;
    for (double value : values)
    {
        sumSq += value * value;
    }
    return (sum * sum) / (values.size() * sumSq + 1e-12);
}

int
main(int argc, char* argv[])
{
    std::string tcpVariant = "TcpNewReno";
    std::string outputDir = "results/bonus-hybrid";

    uint32_t nodes = 20;
    uint32_t flowsRequested = 10;
    uint32_t pps = 100;
    uint32_t packetSize = 1024;
    double speed = 5.0;
    double simTime = 10.0;

    CommandLine cmd(__FILE__);
    cmd.AddValue("tcpVariant", "Tcp variant", tcpVariant);
    cmd.AddValue("outputDir", "Output directory for CSV files", outputDir);
    cmd.AddValue("nodes", "Total nodes (wired+wireless, excluding gateway)", nodes);
    cmd.AddValue("flows", "Requested number of flows", flowsRequested);
    cmd.AddValue("pps", "Packets per second per flow", pps);
    cmd.AddValue("packetSize", "Packet size (bytes)", packetSize);
    cmd.AddValue("speed", "Wireless node speed (m/s)", speed);
    cmd.AddValue("simTime", "Simulation time (s)", simTime);
    cmd.Parse(argc, argv);

    Config::SetDefault("ns3::TcpL4Protocol::SocketType", StringValue("ns3::" + tcpVariant));
    Config::SetDefault("ns3::TcpSocket::SegmentSize", UintegerValue(1460));

    uint32_t wiredSenders = std::max(2u, nodes / 2);
    uint32_t wirelessReceivers = std::max(2u, nodes - wiredSenders);
    uint32_t flowsUsed = std::max(1u, flowsRequested);

    NodeContainer gateway;
    gateway.Create(1);

    NodeContainer wiredNodes;
    wiredNodes.Create(wiredSenders);

    NodeContainer wifiStaNodes;
    wifiStaNodes.Create(wirelessReceivers);

    NodeContainer csmaAll;
    csmaAll.Add(gateway.Get(0));
    csmaAll.Add(wiredNodes);

    CsmaHelper csma;
    csma.SetChannelAttribute("DataRate", StringValue("100Mbps"));
    csma.SetChannelAttribute("Delay", TimeValue(MilliSeconds(2)));
    NetDeviceContainer csmaDevs = csma.Install(csmaAll);

    YansWifiChannelHelper wifiChannel = YansWifiChannelHelper::Default();
    YansWifiPhyHelper wifiPhy;
    wifiPhy.SetChannel(wifiChannel.Create());
    wifiPhy.Set("TxPowerStart", DoubleValue(20.0));
    wifiPhy.Set("TxPowerEnd", DoubleValue(20.0));

    WifiHelper wifi;
    wifi.SetStandard(WIFI_STANDARD_80211g);
    wifi.SetRemoteStationManager("ns3::ConstantRateWifiManager",
                                 "DataMode",
                                 StringValue("ErpOfdmRate6Mbps"),
                                 "ControlMode",
                                 StringValue("ErpOfdmRate6Mbps"));

    WifiMacHelper wifiMac;
    Ssid ssid("bonus-hybrid-ssid");

    wifiMac.SetType("ns3::StaWifiMac", "Ssid", SsidValue(ssid), "ActiveProbing", BooleanValue(true));
    NetDeviceContainer staWifiDevs = wifi.Install(wifiPhy, wifiMac, wifiStaNodes);

    wifiMac.SetType("ns3::ApWifiMac", "Ssid", SsidValue(ssid));
    NetDeviceContainer apWifiDev = wifi.Install(wifiPhy, wifiMac, gateway);

    MobilityHelper wiredMobility;
    wiredMobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    wiredMobility.Install(gateway);
    wiredMobility.Install(wiredNodes);

    gateway.Get(0)->GetObject<MobilityModel>()->SetPosition(Vector(30.0, 30.0, 0.0));

    MobilityHelper wifiMobility;
    wifiMobility.SetPositionAllocator("ns3::RandomRectanglePositionAllocator",
                                      "X",
                                      StringValue("ns3::UniformRandomVariable[Min=5.0|Max=55.0]"),
                                      "Y",
                                      StringValue("ns3::UniformRandomVariable[Min=5.0|Max=55.0]"));
    wifiMobility.SetMobilityModel("ns3::RandomWalk2dMobilityModel",
                                  "Bounds",
                                  RectangleValue(Rectangle(0.0, 60.0, 0.0, 60.0)),
                                  "Speed",
                                  StringValue("ns3::ConstantRandomVariable[Constant=" +
                                              std::to_string(speed) + "]"));
    wifiMobility.Install(wifiStaNodes);

    BasicEnergySourceHelper basicSource;
    basicSource.Set("BasicEnergySourceInitialEnergyJ", DoubleValue(5000.0));
    NodeContainer wifiEnergyNodes;
    wifiEnergyNodes.Add(gateway);
    wifiEnergyNodes.Add(wifiStaNodes);
    energy::EnergySourceContainer energySources = basicSource.Install(wifiEnergyNodes);

    NetDeviceContainer wifiAllDevs;
    wifiAllDevs.Add(apWifiDev);
    wifiAllDevs.Add(staWifiDevs);
    WifiRadioEnergyModelHelper radioEnergy;
    energy::DeviceEnergyModelContainer wifiEnergyModels = radioEnergy.Install(wifiAllDevs, energySources);

    InternetStackHelper internet;
    internet.Install(gateway);
    internet.Install(wiredNodes);
    internet.Install(wifiStaNodes);

    Ipv4AddressHelper addr;
    addr.SetBase("10.50.0.0", "255.255.255.0");
    Ipv4InterfaceContainer csmaIf = addr.Assign(csmaDevs);

    addr.SetBase("10.60.0.0", "255.255.255.0");
    Ipv4InterfaceContainer staIf = addr.Assign(staWifiDevs);
    Ipv4InterfaceContainer apIf = addr.Assign(apWifiDev);

    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    uint64_t offeredBps = static_cast<uint64_t>(pps) * packetSize * 8;
    std::string offeredRate = std::to_string(offeredBps) + "bps";

    uint16_t portBase = 11000;
    for (uint32_t i = 0; i < flowsUsed; ++i)
    {
        uint32_t srcNodeIdx = i % wiredSenders;
        uint32_t dstNodeIdx = (i * 3 + 1) % wirelessReceivers;
        uint16_t port = portBase + i;

        PacketSinkHelper sink("ns3::TcpSocketFactory", InetSocketAddress(Ipv4Address::GetAny(), port));
        ApplicationContainer sinkApp = sink.Install(wifiStaNodes.Get(dstNodeIdx));
        sinkApp.Start(Seconds(0.5));
        sinkApp.Stop(Seconds(simTime));

        OnOffHelper source("ns3::TcpSocketFactory", InetSocketAddress(staIf.GetAddress(dstNodeIdx), port));
        source.SetAttribute("PacketSize", UintegerValue(packetSize));
        source.SetAttribute("DataRate", DataRateValue(DataRate(offeredRate)));
        source.SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=1]"));
        source.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0]"));

        ApplicationContainer srcApp = source.Install(wiredNodes.Get(srcNodeIdx));
        srcApp.Start(Seconds(2.0 + 0.03 * i));
        srcApp.Stop(Seconds(simTime));
    }

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    Simulator::Stop(Seconds(simTime));
    Simulator::Run();

    monitor->CheckForLostPackets();
    auto flowStats = monitor->GetFlowStats();

    std::vector<uint64_t> perFlowTxPackets(flowsUsed, 0);
    std::vector<uint64_t> perFlowRxPackets(flowsUsed, 0);
    std::vector<uint64_t> perFlowRxBytes(flowsUsed, 0);

    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());

    uint64_t totalTxPackets = 0;
    uint64_t totalRxPackets = 0;
    uint64_t totalRxBytes = 0;
    double delaySum = 0.0;
    uint64_t delayPkts = 0;

    for (const auto& flowPair : flowStats)
    {
        Ipv4FlowClassifier::FiveTuple tuple = classifier->FindFlow(flowPair.first);
        if (tuple.protocol != 6)
        {
            continue;
        }
        if (tuple.sourceAddress.CombineMask("255.255.255.0") != Ipv4Address("10.50.0.0") ||
            tuple.destinationAddress.CombineMask("255.255.255.0") != Ipv4Address("10.60.0.0"))
        {
            continue;
        }
        if (tuple.destinationPort < portBase || tuple.destinationPort >= portBase + flowsUsed)
        {
            continue;
        }

        uint32_t flowIdx = tuple.destinationPort - portBase;
        const auto& stats = flowPair.second;

        perFlowTxPackets[flowIdx] += stats.txPackets;
        perFlowRxPackets[flowIdx] += stats.rxPackets;
        perFlowRxBytes[flowIdx] += stats.rxBytes;

        totalTxPackets += stats.txPackets;
        totalRxPackets += stats.rxPackets;
        totalRxBytes += stats.rxBytes;
        delaySum += stats.delaySum.GetSeconds();
        delayPkts += stats.rxPackets;
    }

    std::vector<double> perFlowKbps;
    perFlowKbps.reserve(flowsUsed);
    for (uint32_t i = 0; i < flowsUsed; ++i)
    {
        perFlowKbps.push_back(perFlowRxBytes[i] * 8.0 / simTime / 1000.0);
    }

    double fairness = ComputeJainFairness(perFlowKbps);
    double throughputKbps = totalRxBytes * 8.0 / simTime / 1000.0;
    double avgDelayMs = (delayPkts > 0) ? (delaySum / delayPkts * 1000.0) : 0.0;
    double pdr = (totalTxPackets > 0) ? (static_cast<double>(totalRxPackets) / totalTxPackets) : 0.0;
    double dropRatio = (totalTxPackets > 0) ? (static_cast<double>(totalTxPackets - totalRxPackets) / totalTxPackets) : 0.0;

    double energyJ = 0.0;
    for (auto i = wifiEnergyModels.Begin(); i != wifiEnergyModels.End(); ++i)
    {
        energyJ += (*i)->GetTotalEnergyConsumption();
    }

    std::filesystem::create_directories(outputDir);

    std::string summaryPath = outputDir + "/summary.csv";
    bool headerNeeded = !std::filesystem::exists(summaryPath);
    std::ofstream summary(summaryPath, std::ios::app);
    if (headerNeeded)
    {
        summary << "Variant,Nodes,FlowsRequested,FlowsUsed,Pps,Speed,SimTime,ThroughputKbps,DelayMs,PDR,DropRatio,EnergyJ,Fairness\n";
    }
    summary << tcpVariant << "," << nodes << "," << flowsRequested << "," << flowsUsed << "," << pps << ","
            << speed << "," << simTime << "," << throughputKbps << "," << avgDelayMs << "," << pdr << ","
            << dropRatio << "," << energyJ << "," << fairness << "\n";

    std::ofstream perFlow(outputDir + "/perflow-" + tcpVariant + ".csv");
    perFlow << "FlowId,ThroughputKbps,TxPackets,RxPackets\n";
    for (uint32_t i = 0; i < flowsUsed; ++i)
    {
        perFlow << i << "," << perFlowKbps[i] << "," << perFlowTxPackets[i] << "," << perFlowRxPackets[i]
                << "\n";
    }

    Simulator::Destroy();
    return 0;
}
