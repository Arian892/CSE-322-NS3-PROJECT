/*
 * final-paper-sim.cc  —  3-variant comparison
 *   TcpNewReno  vs  TcpEnewReno  vs  TcpModEnewReno
 *
 * Build and run:
 *   ./ns3 run "scratch/final-paper-sim --tcpVariant=TcpNewReno"
 *   ./ns3 run "scratch/final-paper-sim --tcpVariant=TcpEnewReno"
 *   ./ns3 run "scratch/final-paper-sim --tcpVariant=TcpModEnewReno"
 */

#include "ns3/core-module.h"
#include "ns3/network-module.h"
#include "ns3/internet-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/applications-module.h"
#include "ns3/flow-monitor-module.h"
// #include "tcp-mod-enewreno.h"   // <-- include the new variant
#include <fstream>
#include <vector>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("FinalPaperSim");

std::ofstream throughputFile, cwndFile, lossFile, delayFile;

std::vector<uint64_t> flowRxBytes(4, 0);
uint64_t lastTotalRx = 0;
uint32_t lastDropped  = 0;
double   prevDelaySum  = 0;
uint64_t prevRxPackets = 0;

Ptr<FlowMonitor>           monitor;
Ptr<Queue<Packet>>         bottleneckQueue;

void FlowRxCallback(size_t flowId, Ptr<const Packet> p, const Address&)
{
    flowRxBytes[flowId] += p->GetSize();
}

void CwndTracer(uint32_t, uint32_t newCwnd)
{
    cwndFile << Simulator::Now().GetSeconds()
             << "," << (newCwnd / 1460.0) << "\n";
}

void TracePeriodic()
{
    double time = Simulator::Now().GetSeconds();

    // ── Throughput (KB received this interval) ────────────────────────────
    uint64_t totalRx = 0;
    for (auto b : flowRxBytes) totalRx += b;
    double throughput = (totalRx - lastTotalRx) / 1024.0;
    throughputFile << time << "," << throughput << "\n";
    lastTotalRx = totalRx;

    // ── FlowMonitor stats ─────────────────────────────────────────────────
    monitor->CheckForLostPackets();
    FlowMonitor::FlowStatsContainer stats = monitor->GetFlowStats();

    uint32_t fmLost      = 0;
    double   totalDelay  = 0;
    uint64_t totalPkts   = 0;

    for (auto const& flow : stats)
    {
        fmLost     += flow.second.lostPackets;
        totalDelay += flow.second.delaySum.GetSeconds();
        totalPkts  += flow.second.rxPackets;
    }

    uint32_t totalDropped = bottleneckQueue->GetTotalDroppedPackets();
    totalDropped = std::max(totalDropped, fmLost);

    uint32_t intervalLoss = totalDropped - lastDropped;
    lossFile << time << "," << intervalLoss << "\n";
    lastDropped = totalDropped;

    // ── Per-interval average delay ────────────────────────────────────────
    uint64_t intervalPkts  = totalPkts  - prevRxPackets;
    double   intervalDelay = totalDelay - prevDelaySum;
    if (intervalPkts > 0)
        delayFile << time << "," << (intervalDelay / intervalPkts) << "\n";

    prevDelaySum  = totalDelay;
    prevRxPackets = totalPkts;

    Simulator::Schedule(Seconds(1.0), &TracePeriodic);
}

int main(int argc, char* argv[])
{
    std::string tcpVariant = "TcpNewReno";
    double      simTime    = 10.0;

    CommandLine cmd;
    cmd.AddValue("tcpVariant", "TCP variant (TcpNewReno|TcpEnewReno|TcpModEnewReno)",
                 tcpVariant);
    cmd.Parse(argc, argv);

    // Register TcpModEnewReno so NS-3 can find it by name
    TcpModEnewReno::GetTypeId();

    Config::SetDefault("ns3::TcpL4Protocol::SocketType",
                       StringValue("ns3::" + tcpVariant));
    Config::SetDefault("ns3::TcpSocket::SegmentSize",
                       UintegerValue(1460));

    std::string prefix = "trace-" + tcpVariant + "-";

    throughputFile.open(prefix + "throughput.csv");
    cwndFile      .open(prefix + "cwnd.csv");
    lossFile      .open(prefix + "loss.csv");
    delayFile     .open(prefix + "delay.csv");

    throughputFile << "Time,Throughput\n";
    cwndFile       << "Time,Cwnd\n";
    lossFile       << "Time,Loss\n";
    delayFile      << "Time,Delay\n";

    // ── Topology (same as paper) ──────────────────────────────────────────
    NodeContainer senders, routers, receivers;
    senders  .Create(4);
    routers  .Create(2);
    receivers.Create(4);

    PointToPointHelper senderLink;
    senderLink.SetDeviceAttribute ("DataRate", StringValue("10Mbps"));
    senderLink.SetChannelAttribute("Delay",    StringValue("2ms"));

    PointToPointHelper bottleneck;
    bottleneck.SetDeviceAttribute ("DataRate", StringValue("1.5Mbps"));
    bottleneck.SetChannelAttribute("Delay",    StringValue("50ms"));
    bottleneck.SetQueue("ns3::DropTailQueue",
                        "MaxSize", StringValue("15p"));

    PointToPointHelper receiverLink;
    receiverLink.SetDeviceAttribute ("DataRate", StringValue("10Mbps"));
    receiverLink.SetChannelAttribute("Delay",    StringValue("2ms"));

    NetDeviceContainer senderDevs[4];
    for (int i = 0; i < 4; i++)
        senderDevs[i] = senderLink.Install(senders.Get(i), routers.Get(0));

    NetDeviceContainer bottleneckDevs =
        bottleneck.Install(routers.Get(0), routers.Get(1));

    Ptr<PointToPointNetDevice> btlDev =
        DynamicCast<PointToPointNetDevice>(bottleneckDevs.Get(0));
    bottleneckQueue = btlDev->GetQueue();

    NetDeviceContainer receiverDevs[4];
    for (int i = 0; i < 4; i++)
        receiverDevs[i] = receiverLink.Install(routers.Get(1), receivers.Get(i));

    InternetStackHelper stack;
    stack.InstallAll();

    Ipv4AddressHelper address;

    for (int i = 0; i < 4; i++)
    {
        std::ostringstream sn;
        sn << "10.1." << i + 1 << ".0";
        address.SetBase(sn.str().c_str(), "255.255.255.0");
        address.Assign(senderDevs[i]);
    }

    address.SetBase("10.1.10.0", "255.255.255.0");
    address.Assign(bottleneckDevs);

    for (int i = 0; i < 4; i++)
    {
        std::ostringstream sn;
        sn << "10.1." << i + 21 << ".0";
        address.SetBase(sn.str().c_str(), "255.255.255.0");
        address.Assign(receiverDevs[i]);
    }

    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    uint16_t basePort = 5000;

    for (int i = 0; i < 4; i++)
    {
        PacketSinkHelper sink("ns3::TcpSocketFactory",
            InetSocketAddress(Ipv4Address::GetAny(), basePort + i));
        ApplicationContainer sinkApp = sink.Install(receivers.Get(i));
        sinkApp.Start(Seconds(0.0));
        sinkApp.Stop(Seconds(simTime));

        DynamicCast<PacketSink>(sinkApp.Get(0))->TraceConnectWithoutContext(
            "Rx", MakeBoundCallback(&FlowRxCallback, i));

        BulkSendHelper source("ns3::TcpSocketFactory",
            InetSocketAddress(
                receivers.Get(i)->GetObject<Ipv4>()->GetAddress(1,0).GetLocal(),
                basePort + i));
        source.SetAttribute("MaxBytes", UintegerValue(0));
        ApplicationContainer sourceApp = source.Install(senders.Get(i));
        sourceApp.Start(Seconds(0.5));
        sourceApp.Stop(Seconds(simTime));
    }

    Simulator::Schedule(Seconds(0.6), []() {
        Config::ConnectWithoutContext(
            "/NodeList/0/$ns3::TcpL4Protocol/SocketList/0/CongestionWindow",
            MakeCallback(&CwndTracer));
    });

    FlowMonitorHelper flowmon;
    monitor = flowmon.InstallAll();

    Simulator::Schedule(Seconds(1.0), &TracePeriodic);
    Simulator::Stop(Seconds(simTime));
    Simulator::Run();
    Simulator::Destroy();

    throughputFile.close();
    cwndFile      .close();
    lossFile      .close();
    delayFile     .close();

    return 0;
}