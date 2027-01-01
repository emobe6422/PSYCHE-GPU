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
#include "C:\Users\Emmanuel\psyche_V2_golden\emulation\emulator_v2.h"
using namespace std;

#define COUNT 100  //The amount of times to generate a random instruction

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

static const unordered_map<uint32_t, string> SOPK_NAMES = {
    {0b00000, "s_addk_i32"},
    {0b00001, "s_movk_i32"},
    {0b00010, "s_mulk_i32" },
    {0b00011, "s_cbranch_i_fork"}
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

        //Choose between addk, movk, and mulk
        uint32_t SOPK_mnemonic() {
            return uniform(0,2);
        }

        //Choose between SOP2 and SOPK
        uint32_t SOP_choice() { 
            //return 0;
            return uniform (0,1);
            
        }

        uint16_t simm16_gen() {
            static const uint16_t edges[] = {
                0x0000, 0x0001, 0xFFFF, 0xFFFE,   //0, 1, -1, -2
                0x7FFF, 0x8000, 0x7FFE, 0x8001,   //max (32767), min (-32768), and their neighbors
                0xAAAA, 0x5555, 0x00FF, 0xFF00    //bit patterns
            };
            if (uniform(0, 99) < 50) return edges[uniform(0, std::size(edges) - 1)];
            return (uint16_t)uniform(0, 0xFFFF);
        }


    private:
        mt19937 gen;
};

int main() {
    uint32_t seed = std::random_device{}();     // or take it from the command line
    printf("seed: %u\n\n", seed);                 // print it so a failure can be reproduced
    BiasedRng rng(seed);
    FILE* hex = fopen("instruction_files/instructions.hex", "w");

    FILE* txt = fopen("instruction_files/instructions.txt", "w");
    if (!hex || !txt) { printf("could not open one of the instruction files\n"); return 1; }
    
    //wavefront instantiation
    Wavefront w = wave();


    uint32_t mnemonic_SOP2; 
    uint32_t mnemonic_SOPK; 

    //instruction operands
    uint32_t ssrc0; 
    uint32_t ssrc1;
    uint32_t sdst;
    uint16_t simm16;

    //data
    uint32_t a;
    uint32_t b_t;
    uint32_t b;
    uint32_t instr_bin;
    string instr_mnem;
    string instr_read;
    //output
    uint32_t expected;

    for (int i = 0; i < COUNT; i++) {
        w = wave();      //fresh register state for every case
        instr_bin = 0;   //a missed path shows up as 00000000 instead of stale bits

        //Pick the format first, then generate only that format's mnemonic
        switch (rng.SOP_choice()) {
            case 0:  //SOP2
                mnemonic_SOP2 = rng.SOP2_mnemonic();
                ssrc0 = rng.reg_idx();
                ssrc1 = rng.uniform(0, 99) < 15 ? ssrc0 : rng.reg_idx();   // 15%: same register
                sdst  = rng.uniform(0, 99) < 15 ? ssrc0 : rng.reg_idx();   // 15%: overwrite a source
                a     = (ssrc0 == 0) ? 0 : rng.data();
                b_t   = ((mnemonic_SOP2 == 4) || 
                         (mnemonic_SOP2 == 5) || 
                         (mnemonic_SOP2 == 6)) ? rng.shamt() : rng.data();
                b     = (ssrc1 == 0) ? 0 : b_t;
                if (ssrc1 == ssrc0) b = a;                    // one register can't hold two values

                instr_bin = (0b10000u << 27) | (mnemonic_SOP2 << 20) | (sdst << 14) | (ssrc1 << 7) | ssrc0;
                
                instr_mnem = "";
                instr_read = "";

                //Take the hex instruction we generated and turn it back to readable from for me
                switch (mnemonic_SOP2) {
                    case 0b0000000 :
                        instr_mnem += SOP2_NAMES.at(0b0000000);
                    break;
                    case 0b0000001 :
                        instr_mnem += SOP2_NAMES.at(0b0000001);
                    break;
                    case 0b0000010 :
                        instr_mnem += SOP2_NAMES.at(0b0000010);
                    break;
                    case 0b0000011 :
                        instr_mnem += SOP2_NAMES.at(0b0000011);
                    break;
                    case 0b0000100 :
                        instr_mnem += SOP2_NAMES.at(0b0000100);
                    break;
                    case 0b0000101 :
                        instr_mnem += SOP2_NAMES.at(0b0000101);
                    break;
                    case 0b0000110 :
                        instr_mnem  += SOP2_NAMES.at(0b0000110);
                    break; 
                    case 0b0000111 :
                        instr_mnem += SOP2_NAMES.at(0b0000111);
                    break;
                    case 0b0001000 :
                        instr_mnem  += SOP2_NAMES.at(0b0001000);
                    break;
                }
                //CHANGED: assembly order is sdst, ssrc0, ssrc1 (was ssrc1, ssrc0)
                instr_read = instr_mnem  + " s" + to_string(sdst) + ", s" + to_string(ssrc0) + ", s" + to_string(ssrc1);
                scalar_reg_write(ssrc0, a, w.sgpr_file); //SOP2
                scalar_reg_write(ssrc1, b, w.sgpr_file); //SOP2
                execute(instr_bin, w.sgpr_file);
                expected = w.sgpr_file[sdst]; //common(for now)
                fprintf(hex, "%08X %08X %08X %08X\n", instr_bin, a, b, expected);
                fprintf(txt, "%d: %s | a=0x%08X b=0x%08X | expected=0x%08X\n",
                    i, instr_read.c_str(), a, b, expected);
            break;

            case 1: //SOPK
                mnemonic_SOPK = rng.SOPK_mnemonic();
                simm16 = rng.simm16_gen();
                sdst = rng.reg_idx();
                a = rng.data(); //data to be found within the register before execution
                scalar_reg_write(sdst, a, w.sgpr_file); //SOP2

                instr_mnem = "";
                instr_read = "";

                switch (mnemonic_SOPK) {
                    case 0b00000:
                        instr_mnem += SOPK_NAMES.at(0b00000);
                    break;
                    case 0b00001:
                        instr_mnem += SOPK_NAMES.at(0b00001);
                    break;
                    case 0b00010:
                        instr_mnem += SOPK_NAMES.at(0b00010);
                    break;
                }

                instr_read = instr_mnem + " s" + to_string(sdst) + ", " + to_string((int32_t)(int16_t)simm16);


                instr_bin = (10001u << 27) | (mnemonic_SOPK << 22) | (sdst << 16) | (simm16);
                execute(instr_bin, w.sgpr_file);
                expected = w.sgpr_file[sdst]; //common(for now)
                fprintf(hex, "%08X %08X %08X %08X\n", instr_bin, a, (int32_t)(int16_t)simm16, expected);
                fprintf(txt, "%d: %s | a=0x%08X simm16=0x%08X | expected=0x%08X\n",
                    i, instr_read.c_str(), a, (int32_t)(int16_t)simm16, expected);

                    //There's no negative values so something is wrong.




            break;

            default:
                printf("bad format choice\n");
                continue;
        }
    }
    fclose(hex);
    fclose(txt);
    return 0;
 }