#ifndef TCP_MOD_ENEWRENO_H
#define TCP_MOD_ENEWRENO_H

#include "tcp-congestion-ops.h"
#include "ns3/nstime.h"

namespace ns3 {

/**
 * TcpModEnewReno — Modified Enhanced NewReno
 *
 * Extends EnewReno by incorporating BOTH RTT variation AND packet loss
 * rate to determine how aggressively to reduce the congestion window.
 *
 * Key idea (from proposal):
 *   "Further enhance the algorithm using packet loss information."
 *
 * Two signals are combined:
 *   1. RTT inflation ratio  = srtt / minRtt
 *      → high ratio means queues are building → reduce more
 *   2. Loss frequency       = loss events per second (recent window)
 *      → frequent losses mean severe congestion → reduce more
 *
 * Combined into one adaptive factor alpha in [0.5, 0.75]:
 *   alpha = 0.75  → mild congestion  → cwnd reduced to 75% (gentle)
 *   alpha = 0.50  → severe congestion→ cwnd halved (same as NewReno)
 *
 * Result: higher throughput and faster recovery than NewReno in mild
 * congestion, while still protecting the network under severe congestion.
 */
class TcpModEnewReno : public TcpNewReno
{
public:
    static TypeId GetTypeId();

    TcpModEnewReno();
    TcpModEnewReno(const TcpModEnewReno& sock);
    ~TcpModEnewReno() override;

    std::string           GetName()    const override;
    uint32_t              GetSsThresh(Ptr<const TcpSocketState> tcb,
                                      uint32_t bytesInFlight) override;
    Ptr<TcpCongestionOps> Fork()             override;

private:
    // --- Loss tracking ---
    uint32_t m_lossEventCount;  // loss events since m_windowStart
    Time     m_windowStart;     // when the current counting window began
    static constexpr double LOSS_WINDOW_SEC = 3.0; // sliding window size (s)
    static constexpr double HIGH_LOSS_RATE  = 2.0; // losses/s treated as severe
};

} // namespace ns3
#endif