// Written by tools/bank.py: do not edit.
#pragma once
#include "sx_params.h"
namespace sx {
struct BankValue { int id; float value; };
struct BankProgram { const char* name; int count; BankValue values[10]; };
static const BankProgram factoryBank[] = {
    {"Sample Mayhemz", 1, {{ktrim, 1.8}}},
    {"Four Way Fade", 4, {{kblend, 0}, {kbx, 50}, {kby, 50}, {ktrim, -0.6}}},
    {"Melt Into Voice", 8, {{kblend, 1}, {kbx, 25}, {kby, 75}, {kcorna, 2}, {kcornb, 3}, {kcornc, 0}, {kcornd, 1}, {ktrim, 1.2}}},
    {"Robot Drummer", 8, {{kblend, 2}, {kbx, 50}, {kby, 80}, {kcorna, 0}, {kcornb, 2}, {kcornc, 4}, {kcornd, 3}, {ktrim, 2.8}}},
    {"Crumbled Groove", 8, {{kblend, 3}, {kbx, 40}, {kby, 60}, {kcorna, 5}, {kcornb, 2}, {kcornc, 7}, {kcornd, 3}, {ktrim, -3.3}}},
    {"Slice Traders", 8, {{kblend, 4}, {kbx, 50}, {kby, 50}, {kcorna, 0}, {kcornb, 4}, {kcornc, 1}, {kcornd, 2}, {ktrim, -0.9}}},
    {"Band Council", 4, {{kblend, 5}, {kbx, 50}, {kby, 50}, {ktrim, -0.9}}},
    {"Hand On The Platter", 7, {{kpplays, 1}, {kfxa, 1}, {kx, 50}, {ky, 55}, {kbx, 0}, {kby, 100}, {ktrim, -1.5}}},
    {"Pull The Plug", 5, {{kpplays, 2}, {kfxa, 3}, {kaxesa, 2}, {krelease, 20}, {ktrim, 1.7}}},
    {"Stutter Steps", 4, {{kpplays, 2}, {kfxa, 5}, {kblend, 0}, {ktrim, 2.4}}},
    {"Worn Out Disc", 4, {{kpplays, 2}, {kfxa, 13}, {kblend, 1}, {ktrim, 1.5}}},
    {"Left In The Car", 5, {{kpplays, 2}, {kfxa, 14}, {kage, 30}, {kblend, 0}, {ktrim, -2}}},
    {"Scratched Disc", 8, {{kpplays, 2}, {kfxa, 7}, {kblend, 0}, {kcorna, 2}, {kcornb, 0}, {kcornc, 4}, {kcornd, 1}, {ktrim, -0.1}}},
    {"Held Breath", 6, {{kpplays, 2}, {kfxa, 8}, {ktail, 45}, {krelease, 600}, {kblend, 1}, {ktrim, 0.1}}},
    {"Slow Dream", 9, {{kpplays, 2}, {kfxa, 10}, {ktail, 30}, {kblend, 1}, {kcorna, 3}, {kcornb, 5}, {kcornc, 2}, {kcornd, 7}, {ktrim, -0.6}}},
    {"Half Light", 4, {{kpplays, 2}, {kfxa, 11}, {ktail, 25}, {ktrim, 1.2}}},
    {"Talking Backwards", 8, {{kpplays, 2}, {kfxa, 12}, {kblend, 2}, {kcorna, 3}, {kcornb, 2}, {kcornc, 3}, {kcornd, 7}, {ktrim, 0.2}}},
    {"Toy Radio", 7, {{kpplays, 2}, {kfxa, 15}, {kfxb, 17}, {kdepa, 80}, {kdepb, 70}, {kaxesb, 1}, {ktrim, 3.3}}},
    {"Spin It Back", 5, {{kpplays, 2}, {kfxa, 4}, {ktail, 20}, {kblend, 0}, {ktrim, -0.6}}},
    {"Chop Shop", 6, {{kpplays, 2}, {kfxa, 21}, {kfxb, 16}, {kaxesb, 1}, {kblend, 4}, {ktrim, 2.3}}},
    {"Echo Drop", 5, {{kpplays, 2}, {kfxa, 20}, {ktail, 50}, {kttime, 3}, {ktrim, 5.5}}},
    {"Ring Of Grains", 10, {{kpplays, 2}, {kfxa, 18}, {kdepa, 60}, {kblend, 3}, {ktail, 35}, {kcorna, 5}, {kcornb, 3}, {kcornc, 2}, {kcornd, 7}, {ktrim, -1.6}}},
    {"Play The Blend", 10, {{kplay, 1}, {kblend, 1}, {kbx, 50}, {kby, 50}, {ktail, 30}, {kcorna, 2}, {kcornb, 3}, {kcornc, 7}, {kcornd, 5}, {ktrim, 4.5}}},
    {"Mayhem Machine", 8, {{kpplays, 2}, {kchaos, 65}, {kfxa, 9}, {kfxb, 15}, {kdepb, 60}, {kblend, 4}, {ktail, 20}, {ktrim, 1.8}}},
};
static const BankProgram factoryMemory[] = {
    {"1", 3, {{kblend, 1}, {kbx, 0}, {kby, 100}}},
    {"2", 3, {{kblend, 0}, {kbx, 100}, {kby, 100}}},
    {"3", 3, {{kblend, 3}, {kbx, 0}, {kby, 0}}},
    {"4", 3, {{kblend, 4}, {kbx, 50}, {kby, 50}}},
    {"5", 2, {{kfxa, 1}, {kpplays, 1}}},
    {"6", 2, {{kfxa, 5}, {kpplays, 2}}},
    {"7", 3, {{kfxa, 13}, {kage, 45}, {kpplays, 2}}},
    {"8", 4, {{kfxa, 8}, {ktail, 50}, {krelease, 800}, {kpplays, 2}}},
};
}
