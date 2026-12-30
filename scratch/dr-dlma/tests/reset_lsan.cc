// Standalone LeakSanitizer check, including close with in-flight acoustic frames.
#include "../sim/dr_dlma_sim.h"
#include <cassert>
#include <cstdio>

int main()
{
    SimNode nodes[] = {{DR, 1, 7500, 0, 0}, {TDMA, 1, -12000, 0, 0, 10, 9},
                       {ALOHA, 1, 0, 4500, 0, 0, 0, 0, 0, 0.25}};
    for (int r = 0; r < 100; ++r)
    {
        SimConfig c = {3, r % 2, nodes, 1, 8, 80, 15000, 65, 0, 0, 0, 1};
        assert(!sim_create(&c));
        for (int i = 0; i < 26; ++i)
        {
            int action = i % 2, obs;
            double sinr, energy;
            assert(!sim_step(&action, 1, &obs, &sinr, &energy));
        }
        sim_close();
    }
    std::puts("100 create/step/destroy cycles complete.");
}
