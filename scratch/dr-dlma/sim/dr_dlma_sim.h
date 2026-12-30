// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { DR = 1, TDMA = 2, ALOHA = 3 };
typedef struct {
    int role, active;
    double x, y, z;
    uint32_t frame_len, x_slots, offset, slot_mask;
    double q;
} SimNode;

// AP is node 0, stations are numbered from 1 in array order.
// DR arrays in sim_step use the order of DR entries only.
typedef struct {
    int count, channel_mode;
    const SimNode* nodes;
    double slot_len, frequency_khz, tx_power_w, range_m, noise_db;
    double ap_x, ap_y, ap_z;
    uint32_t seed;
} SimConfig;

typedef struct {
    uint64_t slots, phy_tx, phy_rx, collisions, sinr_drops;
    uint64_t ap_collisions, ap_sinr_drops, data_tx, ap_data_rx, ack_tx, ack_rx;
    uint64_t beacons, beacon_rx;
    double time_s, energy_j, ap_last_sinr_db;
    int last_ack_target;
} SimStats;

int sim_create(const SimConfig* cfg);
int sim_step(const int* actions, int num_dr, int* obs_out, double* sinr_out, double* energy_out);
int sim_set_node_position(int node_id, double x, double y, double z);
int sim_set_tdma_mask(int node_id, int mask_bits);
int sim_set_node_active(int node_id, int active);
// Synchronous maintenance interval: advances full slots with regular TX gated.
// Returns the measured one-way slot delay, or a negative error on timeout.
int sim_measure_delay_slots(int dr_idx);
int sim_get_stats(SimStats* out);
typedef struct {
    uint64_t tx, rx;
    double energy_j, sinr_sum_db, last_uplink_delay_s;
} SimNodeStats;
int sim_get_node_stats(int node_id, SimNodeStats* out);
int sim_get_address(int node_id);
int sim_get_ack_target(int dr_idx);
void sim_close(void);

#ifdef __cplusplus
}
#endif
