#ifndef TCP_ENEWRENO_H
#define TCP_ENEWRENO_H

#include "tcp-congestion-ops.h"
#include <vector>

namespace ns3 {

class TcpEnewReno : public TcpNewReno
{
public:
    static TypeId GetTypeId();
    TcpEnewReno();
    TcpEnewReno(const TcpEnewReno& sock);
    ~TcpEnewReno() override;

    std::string GetName() const override;
    uint32_t GetSsThresh(Ptr<const TcpSocketState> tcb,
                         uint32_t bytesInFlight) override;
    void PktsAcked(Ptr<TcpSocketState> tcb, uint32_t segmentsAcked,
                   const Time& rtt) override;
    Ptr<TcpCongestionOps> Fork() override;

private:
    std::vector<Time> m_rttHistory;
    static const uint32_t RTT_HISTORY_SIZE = 10;
};

} // namespace ns3

#endif