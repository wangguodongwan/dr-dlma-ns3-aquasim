// SPDX-License-Identifier: GPL-2.0-only

#ifndef AQUA_SIM_RL_BRIDGE_H
#define AQUA_SIM_RL_BRIDGE_H

#include "ns3/aqua-sim-energy-model.h"
#include "ns3/object.h"

#include <cstdint>
#include <optional>

namespace ns3
{
/// Aggregate one bridge on each learning node. An action persists until changed.
class AquaSimRlBridge : public Object
{
  public:
    struct StepStats
    {
        uint64_t slotSeq{0};
        bool dataSent{false};
        bool ackReceived{false};
        bool selfSuccess{false};
        std::optional<uint32_t> ackTargetId;
        std::optional<double> lastSinrDb;
        double energyJ{0}; ///< Energy debited by AquaSimEnergyModel since the step began.
    };

    static TypeId GetTypeId();
    void SetAction(int action);
    int GetAction() const;
    void ResetStepStats();
    void BeginStep(uint64_t slotSeq, Ptr<AquaSimEnergyModel> energy);
    void RecordDataSent();
    void RecordReception(double sinrDb);
    void RecordAck(uint32_t targetId);
    StepStats GetStepStats() const;
    std::optional<StepStats> GetPreviousStepStats() const;

  private:
    void DoDispose() override;
    int m_action{0};
    StepStats m_stats;
    std::optional<StepStats> m_previous;
    Ptr<AquaSimEnergyModel> m_energy;
    double m_startJ{0};
};
} // namespace ns3

#endif
