#include "tcp-mod-enewreno.h"
#include "ns3/log.h"
#include "ns3/simulator.h"
#include <cmath>
#include <algorithm>

namespace ns3 {

NS_OBJECT_ENSURE_REGISTERED(TcpModEnewReno);

TypeId
TcpModEnewReno::GetTypeId()
{
    static TypeId tid =
        TypeId("ns3::TcpModEnewReno")
            .SetParent<TcpNewReno>()
            .AddConstructor<TcpModEnewReno>();
    return tid;
}

TcpModEnewReno::TcpModEnewReno()
    : TcpNewReno(),
      m_lossEventCount(0),
      m_windowStart(Seconds(0))
{}

TcpModEnewReno::TcpModEnewReno(const TcpModEnewReno& sock)
    : TcpNewReno(sock),
      m_lossEventCount(sock.m_lossEventCount),
      m_windowStart(sock.m_windowStart)
{}

TcpModEnewReno::~TcpModEnewReno() {}

std::string
TcpModEnewReno::GetName() const
{
    return "TcpModEnewReno";
}

uint32_t
TcpModEnewReno::GetSsThresh(Ptr<const TcpSocketState> tcb,
                             uint32_t /*bytesInFlight*/)
{
    const uint32_t segSz  = tcb->m_segmentSize;
    const uint32_t minWin = 2 * segSz;

    // Cast TracedValue to plain uint32_t
    uint32_t cwnd = (uint32_t)(tcb->m_cWnd);

    // ── SIGNAL 1: Packet loss rate ─────────────────────────────────────────
    // Count this loss event
    m_lossEventCount++;

    // Time elapsed in current counting window
    double elapsed = (Simulator::Now() - m_windowStart).GetSeconds();

    // Reset window every LOSS_WINDOW_SEC seconds
    if (elapsed >= LOSS_WINDOW_SEC)
    {
        m_lossEventCount = 1;   // this event starts the new window
        m_windowStart    = Simulator::Now();
        elapsed          = 1.0; // avoid divide-by-zero
    }
    if (elapsed <= 0.0) elapsed = 0.1;

    // loss frequency in losses/second
    double lossRate = m_lossEventCount / elapsed;

    // Normalize: 0 = no loss, 1 = HIGH_LOSS_RATE or above
    double lossFactor = std::min(1.0, lossRate / HIGH_LOSS_RATE);

    // ── SIGNAL 2: RTT inflation ratio ──────────────────────────────────────
    double srtt_s   = tcb->m_srtt.Get().GetSeconds();
    double minRtt_s = tcb->m_minRtt.GetSeconds();

    double rttFactor = 0.0;
    if (minRtt_s > 0.0 && srtt_s > minRtt_s)
    {
        double ratio = srtt_s / minRtt_s;   // 1.0 = no inflation
        // Normalize: 0 at ratio=1, saturates at 1 when ratio >= 3
        rttFactor = std::min(1.0, (ratio - 1.0) / 2.0);
    }

    // ── Combine both signals ───────────────────────────────────────────────
    // Take the worse of the two indicators
    double combinedFactor = std::max(lossFactor, rttFactor);

    // alpha: 0.75 (gentle) when combinedFactor=0,
    //        0.50 (NewReno) when combinedFactor=1
    double alpha = 0.75 - 0.25 * combinedFactor;
    if (alpha < 0.5)  alpha = 0.5;
    if (alpha > 0.75) alpha = 0.75;

    uint32_t ssthresh = std::max(minWin,
                         static_cast<uint32_t>(cwnd * alpha));
    return ssthresh;
}

Ptr<TcpCongestionOps>
TcpModEnewReno::Fork()
{
    return CopyObject<TcpModEnewReno>(this);
}

} // namespace ns3