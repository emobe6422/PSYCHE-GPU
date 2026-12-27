/**
 * Randomly generates SOP2 values with a bias towards edge cases,
 * then round-trips each instruction through the assembler:
 *   fields -> assembly text -> assemble_line() -> word
 * and compares that word against this file's own shift-and-OR encoding.
 *
 * Usage: generator [count] [seed]
 */

#include <random>
#include <iterator>
#include <bitset>
#include <iostream>
#include <string>
#include <unordered_map>
#include <stdexcept>
#include "assembler_v2.h"
#include "emulator_v2.h"
using namespace std;



//humanslop (more on that below)
static const unordered_map<uint32_t, string> SOP2_NAMES = {
    {0b0000000, "s_add_u32"},
    {0b0000001, "s_sub_u32"},
    {0b0000010, "s_mul_i32"},
    {0b0000011, "s_xor_b32"},
    {0b0000100, "s_lshl_b32"},
    {0b0000101, "s_lshr_b32"},
    {0b0000110, "s_ashr_i32"},
    {0b0000111, "s_and_b32"},
    {0b0001000, "s_or_b32"},
};

class BiasedRng {
    public:
        explicit BiasedRng(uint32_t seed) : gen(seed) {}
        //uniform rolling of a value
        uint32_t uniform(uint32_t low, uint32_t high) {
            return uniform_int_distribution<uint32_t>(low, high)(gen);
        }
        uint32_t data() {
            static const uint32_t edges[] = {
                0x00000000, 0x00000001, 0xFFFFFFFF, 0xFFFFFFFE,   // 0, 1, -1, -2
                0x7FFFFFFF, 0x80000000, 0x7FFFFFFE, 0x80000001,   // INT_MAX, INT_MAX+1, INT_MAX-1, INT_MAX+2
                0xAAAAAAAA, 0x55555555, 0x0000FFFF, 0xFFFF0000    // bit patterns
            };
            uint32_t roll = uniform(0, 99); //Use a uniform probability to generate weighted probabilities
            if (roll < 40)                                   // 40%: exactly an edge
                return edges[uniform(0, std::size(edges) - 1)];
            if (roll < 60) {                                 // 20%: near an edge (±16)
                uint32_t base  = edges[uniform(0, size(edges) - 1)];
                int32_t  delta = (int32_t)uniform(0, 32) - 16;
                return base + (uint32_t)delta;               // wraps naturally
            }
            return uniform(0, 0xFFFFFFFF);                   // 40%: anything
        }
        uint32_t shamt() {
            static const uint32_t edges[] = {0, 1, 15, 16, 30, 31, 32, 33, 63, 0xFFFFFFFF};
            if (uniform(0, 99) < 50) return edges[uniform(0, size(edges) - 1)];
            return uniform(0, 0xFFFFFFFF);
        }
        uint32_t reg_idx(){
            uint32_t roll = uniform(0, 99);
            if (roll < 10) return 0;      // s0: writes must be discarded
            if (roll < 20) return 58;     // top register
            if (roll < 25) return 1;      // bottom of the writable range
            return uniform(1, 58);
        }
        uint32_t SOP2_mnemonic() {
            //0->8
            return uniform(0,8); //4, 5, 6 are shifts
        }
    private:
        mt19937 gen;
};

//literally all just for verifying the correctness of the assembler
int main(int argc, char** argv) {
    int      count = (argc > 1) ? stoi(argv[1]) : 1000;
    uint32_t seed  = (argc > 2) ? (uint32_t)stoul(argv[2]) : std::random_device{}();
    printf("seed: %u, cases: %d\n", seed, count);   // print it so a failure can be reproduced
    BiasedRng rng(seed);

    int failures = 0;

    for (int i = 0; i < count; i++) {
        uint32_t mnemonic = rng.SOP2_mnemonic();
        uint32_t ssrc0 = rng.reg_idx();
        uint32_t ssrc1 = rng.uniform(0, 99) < 15 ? ssrc0 : rng.reg_idx();   // 15%: same register
        uint32_t sdst  = rng.uniform(0, 99) < 15 ? ssrc0 : rng.reg_idx();   // 15%: overwrite a source
        uint32_t a    = rng.data();

        uint32_t b    = ((mnemonic == 4) ||
                         (mnemonic == 5) ||
                         (mnemonic == 6)) ? rng.shamt() : rng.data();
        if (ssrc1 == ssrc0) b = a;                    // one register can't hold two values
        (void)b;                                      // a and b are for the RTL vectors later

        // This file's own encoding of the fields
        uint32_t random_instr_b = (0b10000u << 27) | (mnemonic << 20) | (sdst << 14) | (ssrc1 << 7) | ssrc0;

        // AMD assembly order is sdst, ssrc0, ssrc1 (bit layout is SDST | SSRC1 | SSRC0)
        string random_instr_r = SOP2_NAMES.at(mnemonic)
                              + " s" + to_string(sdst)
                              + ", s" + to_string(ssrc0)
                              + ", s" + to_string(ssrc1);

        // Round trip through the assembler
        uint32_t assembled = 0;
        string   error;
        try {
            Assembled out = assemble_line(random_instr_r);
            if (out.words.size() != 1 || out.format != "SOP2")
                error = "unexpected format/word count";
            else
                assembled = out.words[0];
        } catch (const exception& e) {
            error = e.what();
        }

        if (!error.empty() || assembled != random_instr_b) {
            failures++;
            printf("FAIL case %d: %s\n", i, random_instr_r.c_str());
            if (!error.empty()) printf("  assembler error: %s\n", error.c_str());
            else                printf("  assembler 0x%08X, generator 0x%08X\n", assembled, random_instr_b);
            cout << "  mnemonic: " << bitset<7>(mnemonic)
                 << ", sdst: "     << bitset<6>(sdst)
                 << ", ssrc1: "    << bitset<7>(ssrc1)
                 << ", ssrc0: "    << bitset<7>(ssrc0) << '\n';
            if (failures >= 10) { printf("stopping after 10 failures\n"); break; }
        }
    }

    if (failures == 0) printf("PASS: %d cases\n", count);
    else               printf("FAIL: %d failing cases (seed %u)\n", failures, seed);
    return failures == 0 ? 0 : 1;
}
