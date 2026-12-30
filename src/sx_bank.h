// Written by tools/bank.py: do not edit.
#pragma once
#include "sx_params.h"
namespace sx {
struct BankValue { int id; float value; };
struct BankProgram { const char* name; int count; BankValue values[16]; };
static const BankProgram factoryBank[] = {
    {"Sample Mayhemz", 1, {{ktrim, 1.8}}},
    {"Four Way Fade", 12, {{kblend, 0}, {kbx, 50}, {kby, 50}, {ksrc1, 5}, {ksrc2, 6}, {ksrc3, 10}, {ksrc4, 8}, {ksrc5, 1}, {ksrc6, 7}, {ksrc7, 9}, {ksrc8, 4}, {ktrim, -0.8}}},
    {"Melt Into Voice", 12, {{kblend, 1}, {kbx, 25}, {kby, 75}, {ksrc1, 2}, {ksrc2, 4}, {ksrc3, 3}, {ksrc4, 9}, {ksrc5, 8}, {ksrc6, 1}, {ksrc7, 6}, {ksrc8, 7}, {ktrim, 1}}},
    {"Robot Drummer", 12, {{kblend, 2}, {kbx, 50}, {kby, 80}, {ksrc1, 8}, {ksrc2, 9}, {ksrc3, 1}, {ksrc4, 4}, {ksrc5, 2}, {ksrc6, 6}, {ksrc7, 7}, {ksrc8, 10}, {ktrim, 2.7}}},
    {"Crumbled Groove", 12, {{kblend, 3}, {kbx, 40}, {kby, 60}, {ksrc1, 8}, {ksrc2, 6}, {ksrc3, 4}, {ksrc4, 10}, {ksrc5, 1}, {ksrc6, 7}, {ksrc7, 9}, {ksrc8, 3}, {ktrim, 0.3}}},
    {"Slice Traders", 12, {{kblend, 4}, {kbx, 50}, {kby, 50}, {ksrc1, 1}, {ksrc2, 8}, {ksrc3, 9}, {ksrc4, 2}, {ksrc5, 5}, {ksrc6, 6}, {ksrc7, 7}, {ksrc8, 10}, {ktrim, -0.9}}},
    {"Band Council", 12, {{kblend, 5}, {kbx, 50}, {kby, 50}, {ksrc1, 8}, {ksrc2, 2}, {ksrc3, 9}, {ksrc4, 6}, {ksrc5, 1}, {ksrc6, 7}, {ksrc7, 10}, {ksrc8, 4}, {ktrim, -0.6}}},
    {"Hand On The Platter", 15, {{kpplays, 1}, {kfxa, 1}, {kx, 50}, {ky, 55}, {kbx, 0}, {kby, 100}, {ksrc1, 5}, {ksrc2, 1}, {ksrc3, 4}, {ksrc4, 9}, {ksrc5, 8}, {ksrc6, 6}, {ksrc7, 7}, {ksrc8, 10}, {ktrim, 2}}},
    {"Pull The Plug", 13, {{kpplays, 2}, {kfxa, 3}, {kaxesa, 2}, {krelease, 20}, {ksrc1, 1}, {ksrc2, 2}, {ksrc3, 9}, {ksrc4, 6}, {ksrc5, 8}, {ksrc6, 7}, {ksrc7, 10}, {ksrc8, 4}, {ktrim, 3.1}}},
    {"Stutter Steps", 12, {{kpplays, 2}, {kfxa, 5}, {kblend, 0}, {ksrc1, 8}, {ksrc2, 1}, {ksrc3, 6}, {ksrc4, 9}, {ksrc5, 2}, {ksrc6, 7}, {ksrc7, 10}, {ksrc8, 4}, {ktrim, -0.3}}},
    {"Worn Out Disc", 12, {{kpplays, 2}, {kfxa, 13}, {kblend, 1}, {ksrc1, 5}, {ksrc2, 2}, {ksrc3, 4}, {ksrc4, 8}, {ksrc5, 1}, {ksrc6, 6}, {ksrc7, 7}, {ksrc8, 10}, {ktrim, 3.2}}},
    {"Left In The Car", 13, {{kpplays, 2}, {kfxa, 14}, {kage, 30}, {kblend, 0}, {ksrc1, 3}, {ksrc2, 1}, {ksrc3, 2}, {ksrc4, 6}, {ksrc5, 8}, {ksrc6, 7}, {ksrc7, 10}, {ksrc8, 9}, {ktrim, -2}}},
    {"Scratched Disc", 12, {{kpplays, 2}, {kfxa, 7}, {kblend, 0}, {ksrc1, 9}, {ksrc2, 5}, {ksrc3, 8}, {ksrc4, 2}, {ksrc5, 1}, {ksrc6, 6}, {ksrc7, 7}, {ksrc8, 10}, {ktrim, -0.1}}},
    {"Held Breath", 14, {{kpplays, 2}, {kfxa, 8}, {ktail, 45}, {krelease, 600}, {kblend, 1}, {ksrc1, 4}, {ksrc2, 10}, {ksrc3, 6}, {ksrc4, 2}, {ksrc5, 8}, {ksrc6, 1}, {ksrc7, 7}, {ksrc8, 9}, {ktrim, 0.8}}},
    {"Slow Dream", 13, {{kpplays, 2}, {kfxa, 10}, {ktail, 30}, {kblend, 1}, {ksrc1, 6}, {ksrc2, 3}, {ksrc3, 4}, {ksrc4, 10}, {ksrc5, 8}, {ksrc6, 1}, {ksrc7, 7}, {ksrc8, 9}, {ktrim, 0.2}}},
    {"Half Light", 12, {{kpplays, 2}, {kfxa, 11}, {ktail, 25}, {ksrc1, 10}, {ksrc2, 5}, {ksrc3, 6}, {ksrc4, 4}, {ksrc5, 8}, {ksrc6, 1}, {ksrc7, 7}, {ksrc8, 9}, {ktrim, 0.4}}},
    {"Talking Backwards", 12, {{kpplays, 2}, {kfxa, 12}, {kblend, 2}, {ksrc1, 4}, {ksrc2, 9}, {ksrc3, 3}, {ksrc4, 8}, {ksrc5, 1}, {ksrc6, 6}, {ksrc7, 7}, {ksrc8, 10}, {ktrim, 0.8}}},
    {"Toy Radio", 15, {{kpplays, 2}, {kfxa, 15}, {kfxb, 17}, {kdepa, 80}, {kdepb, 70}, {kaxesb, 1}, {ksrc1, 9}, {ksrc2, 8}, {ksrc3, 4}, {ksrc4, 2}, {ksrc5, 1}, {ksrc6, 6}, {ksrc7, 7}, {ksrc8, 10}, {ktrim, 2.3}}},
    {"Spin It Back", 13, {{kpplays, 2}, {kfxa, 4}, {ktail, 20}, {kblend, 0}, {ksrc1, 1}, {ksrc2, 3}, {ksrc3, 2}, {ksrc4, 8}, {ksrc5, 5}, {ksrc6, 6}, {ksrc7, 7}, {ksrc8, 10}, {ktrim, -0.5}}},
    {"Chop Shop", 14, {{kpplays, 2}, {kfxa, 21}, {kfxb, 16}, {kaxesb, 1}, {kblend, 4}, {ksrc1, 8}, {ksrc2, 5}, {ksrc3, 6}, {ksrc4, 9}, {ksrc5, 1}, {ksrc6, 7}, {ksrc7, 10}, {ksrc8, 4}, {ktrim, 3.6}}},
    {"Echo Drop", 13, {{kpplays, 2}, {kfxa, 20}, {ktail, 50}, {kttime, 3}, {ksrc1, 4}, {ksrc2, 1}, {ksrc3, 9}, {ksrc4, 6}, {ksrc5, 8}, {ksrc6, 7}, {ksrc7, 10}, {ksrc8, 3}, {ktrim, 5}}},
    {"Ring Of Grains", 14, {{kpplays, 2}, {kfxa, 18}, {kdepa, 60}, {kblend, 3}, {ktail, 35}, {ksrc1, 10}, {ksrc2, 4}, {ksrc3, 6}, {ksrc4, 7}, {ksrc5, 8}, {ksrc6, 1}, {ksrc7, 9}, {ksrc8, 3}, {ktrim, 0.6}}},
    {"Play The Blend", 14, {{kplay, 1}, {kblend, 1}, {kbx, 50}, {kby, 50}, {ktail, 30}, {ksrc1, 9}, {ksrc2, 4}, {ksrc3, 10}, {ksrc4, 3}, {ksrc5, 8}, {ksrc6, 1}, {ksrc7, 6}, {ksrc8, 7}, {ktrim, 3.7}}},
    {"Mayhem Machine", 16, {{kpplays, 2}, {kchaos, 65}, {kfxa, 9}, {kfxb, 15}, {kdepb, 60}, {kblend, 4}, {ktail, 20}, {ksrc1, 7}, {ksrc2, 1}, {ksrc3, 9}, {ksrc4, 5}, {ksrc5, 8}, {ksrc6, 6}, {ksrc7, 10}, {ksrc8, 4}, {ktrim, 7.8}}},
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
