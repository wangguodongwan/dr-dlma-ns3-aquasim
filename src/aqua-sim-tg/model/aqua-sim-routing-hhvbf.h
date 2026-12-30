/*
 * aqua-sim-routing-hhvbf.cc
 *
 *  Created on: Mar 22, 2022
 *  Author: chenhao <chenhao2118@mails.jlu.edu.cn>
 */

#ifndef AQUA_SIM_ROUTING_HHVBF_H
#define AQUA_SIM_ROUTING_HHVBF_H

#include "aqua-sim-address.h"
#include "aqua-sim-channel.h"
#include "aqua-sim-header-routing.h"
#include "aqua-sim-routing.h"

#include "ns3/packet.h"
#include "ns3/random-variable-stream.h"
#include "ns3/vector.h"

#include <map>

namespace ns3
{
class HHVBHeader : public RoutingHeader
{
  public:
    HHVBHeader();
    ~HHVBHeader() override;
    static TypeId GetTypeId();

    // Setters
    void SetMessType(uint8_t messType);
    void SetPktNum(uint32_t pkNum);
    void SetRange(double range);
    void SetForward(Vector forward);
    void SetDset(Vector dest);
    void SetSrc(Vector src);

    // Getters
    uint8_t GetMessType();
    uint32_t GetPktNum();
    double GetRange();
    Vector GetForward();
    Vector GetDest();
    Vector GetSrc();

    // inherited methods
    uint32_t GetSerializedSize() const override;
    void Serialize(Buffer::Iterator start) const override;
    uint32_t Deserialize(Buffer::Iterator start) override;
    void Print(std::ostream& os) const override;
    TypeId GetInstanceTypeId() const override;

  private:
    uint8_t messType; // message type
    uint32_t pktNum;  // packet sequence num
    double range;     // target range
    Vector src;
    Vector forward; // the forward's position
    Vector dest;    // the dest's position
}; // class HHVBHeader

class AquaSimHHVBF : public AquaSimRouting
{
  public:
    AquaSimHHVBF();
    static TypeId GetTypeId();
    int64_t AssignStreams(int64_t stream) override;
    bool TxProcess(Ptr<Packet> packet, const Address& dest, uint16_t protocolNumber) override;
    bool Recv(Ptr<Packet> packet, const Address& dest, uint16_t protocolNumber) override;

  protected:
    uint8_t version;
    int hopByHop;
    double priority;
    double beta;
    std::map<std::pair<AquaSimAddress, uint32_t>, std::vector<HHVBHeader>*> pktTable;
    double width;
    uint32_t pktSeq;
    Ptr<UniformRandomVariable> rand;
    std::map<int, Vector> nodePos;

    std::vector<HHVBHeader>* getHash(AquaSimAddress addr, u_int32_t pktNum);
    void putHash(AquaSimAddress addr, uint32_t pktNum, HHVBHeader hhvbfh);
    void initNodePos();

    void ConsiderNew(Ptr<Packet> pkt);
    void SetDelayTimer(Ptr<Packet>, double);
    void Timeout(Ptr<Packet>);
    double calAlpha1(HHVBHeader hhvbfh);
    double calAlpha2(HHVBHeader hhvbfh);
    double calAlpha0(HHVBHeader hhvbfh);
    Vector crossProduct(Vector a, Vector b);
    double calD(Ptr<Packet> pkt);
    void SetMeasureTimer(Ptr<Packet>, double);

    Ptr<Packet> CreatePacket();
    void MACprepare(Ptr<Packet> pkt);

    void DoDispose() override;
}; // class AquaSimHHVBF

} // namespace ns3

#endif /* AQUA_SIM_ROUTING_HHVBF_H */
