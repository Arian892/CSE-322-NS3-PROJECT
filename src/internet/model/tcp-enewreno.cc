#include "tcp-enewreno.h"
#include "ns3/log.h"

namespace ns3 {

NS_OBJECT_ENSURE_REGISTERED(TcpEnewReno);

TypeId
TcpEnewReno::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::TcpEnewReno")
            .SetParent<TcpNewReno>()
            .AddConstructor<TcpEnewReno>();
    return tid;
}

TcpEnewReno::TcpEnewReno() : TcpNewReno() {}
TcpEnewReno::TcpEnewReno(const TcpEnewReno& sock)
    : TcpNewReno(sock), m_rttHistory(sock.m_rttHistory) {}
TcpEnewReno::~TcpEnewReno() {}

std::string
TcpEnewReno::GetName() const
{
    return "TcpEnewReno";
}

void
TcpEnewReno::PktsAcked(Ptr<TcpSocketState> tcb, uint32_t segmentsAcked,
                       const Time& rtt)
{
    TcpNewReno::PktsAcked(tcb, segmentsAcked, rtt);

    // Continuously monitor RTT from received ACKs (as per paper)
    if (!rtt.IsZero())
    {
        if (m_rttHistory.size() >= RTT_HISTORY_SIZE)
            m_rttHistory.erase(m_rttHistory.begin());
        m_rttHistory.push_back(rtt);
    }
}

uint32_t
TcpEnewReno::GetSsThresh(Ptr<const TcpSocketState> tcb,
                         uint32_t bytesInFlight)
{
    // If no RTT history yet, fall back to NewReno
    if (m_rttHistory.size() < 2)
        return TcpNewReno::GetSsThresh(tcb, bytesInFlight);

    // RTTn = the latest RTT measured just before detecting congestion
    Time rttN = m_rttHistory.back();

    // RTTavg = average of last n RTT measurements
    Time sum = Seconds(0);
    for (auto r : m_rttHistory)
        sum += r;
    Time rttAvg = sum / m_rttHistory.size();

    // ΔRTT = RTTn - RTTavg
    Time deltaRtt = rttN - rttAvg;

    // Factor = cwnd / RTTavg
    double rttAvgSec = rttAvg.GetSeconds();
    if (rttAvgSec <= 0.0)
        rttAvgSec = 0.001;

    double cwndBytes = static_cast<double>(tcb->m_cWnd);
    double factor = cwndBytes / rttAvgSec;

    // Avgnum = Factor * ΔRTT
    double avgnum = factor * deltaRtt.GetSeconds();

    // cwndn = max{2, cwnd - Avgnum}
    double cwndn = cwndBytes - avgnum;

    uint32_t minWin = 2 * tcb->m_segmentSize;
    if (cwndn < static_cast<double>(minWin))
        cwndn = static_cast<double>(minWin);

    // ssthresh = max{2, cwndn}
    uint32_t ssthresh = std::max(minWin, static_cast<uint32_t>(cwndn));

    return ssthresh;
}
Ptr<TcpCongestionOps>
TcpEnewReno::Fork()
{
    return CopyObject<TcpEnewReno>(this);
}

} // namespace ns3