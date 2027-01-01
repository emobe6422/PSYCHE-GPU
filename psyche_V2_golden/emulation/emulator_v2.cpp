/**
 * Reference model for RTL. Goal is to NOT model execution states
 * but monitor input and outputs only. If the two models diverge
 * then it's more likely a bug lies in the RTL but who knows.
 */
#include "emulator_v2.h"
#include <cstdio>
#include <vector>
#include <iostream>
#include <algorithm>
#include <bitset>
#include <stdexcept>


/**
 * Notes:
 * #1. Should the sgpr file go there if it is global to all vgpr's?
 * #2. Vector decode needs refining
 * #3. Im gonna need to switch to <= 128 sGPRs but not yet
 * #4. s0 should be tied to zero
 */

//Scalar indicators
#define SOP2 0b000
#define SOPK 0b001
#define SOP1 0b010
#define SOPC 0b011
#define SOPP 0b100
#define SMEM 0b101
//Vector indicators #2
#define VOP2 0b00
#define VOP1 0b01
#define VOPC 0b10
#define VMEM 0b11

#define THREAD_COUNT 32
#define SGPR_COUNT   59
//#define VCC          59???
//#define EXEC         60


/**
 * Instruction memory is global to the ENTIRE
 * GPU, not only a part of it
 */
uint32_t instruction_memory[32] = {};


/*
struct DecodeVOP2 {
    uint32_t instruction;
    uint8_t opcode;
};

struct DecodeVOP1 {
    uint32_t instruction;
    uint8_t opcode;
};

struct DecodeVOPC {
    uint32_t instruction;
    uint8_t opcode;
};

struct DecodeVMEM {
    uint32_t instruction;
    uint8_t opcode;
};
*/

/**
 * A wavefront is a single group of 32/64 threads executing
 * in lockstep. A single SIMD usually launches 10, but I am 
 * still determining a good amount of wavefronts/SIMD for my
 * own design.
 * 
 * Allocated an exec register, PC, SCC, SGPRs, VGPRs and more idk yet 
 */
Wavefront wave() {
    Wavefront w = {};
    //sgpr_file is present in the .h file
    w.exec = 0xFFFFFFFF;
    w.pc = 0;
    w.scc = 0;
    //0 and VCC are edge cases
    //execz, vccz, scc0/1
    return w;

}

DecodeSOP2 decodeSOP2 (uint32_t instr) {
    DecodeSOP2 decSOP = {};
    decSOP.instruction = instr;
    decSOP.opcode = (instr >> 20) & 0x7F;
    decSOP.sdst   = (instr >> 14) & 0x3F;
    decSOP.ssrc0  = instr & 0x7F;
    decSOP.ssrc1  = (instr >> 7) & 0x7F;
    return decSOP;
}

DecodeSOPK decodeSOPK (uint32_t instr) {
    DecodeSOPK decSOP = {};
    decSOP.instruction = instr;
    decSOP.opcode = (instr >> 22) & 0x1F;
    decSOP.sdst   = (instr >> 16) & 0x3F;
    //sign extend to be 32 bits long
    decSOP.simm16 = (int32_t)(int16_t)(instr & 0xFFFF);
    return decSOP;
}

DecodeSOP1 decodeSOP1 (uint32_t instr) {
    DecodeSOP1 decSOP = {};
    decSOP.instruction = instr;
    decSOP.sdst   = (instr >> 15) & 0x3F;
    decSOP.opcode = (instr >>  7) & 0xFF;
    decSOP.ssrc0  = instr & 0x7F;
    return decSOP;
}

DecodeSOPC decodeSOPC (uint32_t instr) {
    DecodeSOPC decSOP = {};
    decSOP.instruction = instr;
    decSOP.opcode = (instr >> 14) & 0x7F;
    decSOP.ssrc0  = instr & 0x7F;
    decSOP.ssrc1  = (instr >> 7) & 0x7F;
    return decSOP;
}

DecodeSOPP decodeSOPP (uint32_t instr) {
    DecodeSOPP decSOP = {};
    decSOP.instruction = instr;
    decSOP.opcode = (instr >> 16) & 0x7F;
    decSOP.simm16 = (int32_t)(int16_t)(instr & 0xFFFF);
    return decSOP;
}

DecodeSMEM decodeSMEM (uint32_t instr) {
    DecodeSMEM decSOP = {};
    decSOP.instruction = instr;
    decSOP.opcode = (instr >> 21) & 0x1F;
    decSOP.sdst =   (instr >> 14) & 0x7F;
    decSOP.sbase =  (instr >> 8)  & 0x3F;
    decSOP.offset =  instr & 0xFF; //unsigned offset?
    return decSOP;
}


//insert the actual 32'b values into the sgpr







/**
 * Read the value in a given register
 */
uint32_t scalar_reg_read(uint8_t idx, uint32_t scalar_registers[]) {
    //register could be rs1 or rs2
    if (idx == 0) {
        return 0;
    } else if (idx > 0 && idx <= SGPR_COUNT-1) {
        return scalar_registers[idx]; //VCC included
    }
    throw out_of_range("scalar_reg_read: index out of bounds for index " + to_string(idx));
}

/**
 * input the register you want to write data to
 */
void scalar_reg_write(uint8_t idx, uint32_t data_in, uint32_t scalar_registers[]) {
    if (idx == 0) {
        scalar_registers[0] = 0;
    } else if (idx > 0 && idx <= SGPR_COUNT-1) {
        scalar_registers[idx] = data_in;
    } else {
        throw out_of_range("scalar_reg_write: index out of bounds for index " + to_string(idx));
    }
}

void execute(uint32_t instruction, uint32_t sgpr_file[]) { 

    //DecodeSMEM smem_object = decodeSMEM(instruction);

    //instruction[31] = 1 ? scalar : vector;
    uint32_t a;
    uint32_t b;
    uint32_t expected;
    switch ((instruction >> 31) & 0x1) {
        case 1:
            switch ((instruction >> 27) & 0x7) {
                case SOP2: 
                    DecodeSOP2 sop2_object = decodeSOP2(instruction);
                    //printf("SOP2\n");
                    //printf("sdst: %d\n",   sop2_object.sdst);
                    //printf("ssrc0: %d\n",  sop2_object.ssrc0);
                    //printf("ssrc1: %d\n",  sop2_object.ssrc1);
                    //printf("opcode: %d\n\n", sop2_object.opcode);
                    a = scalar_reg_read(sop2_object.ssrc0, sgpr_file);
                    b = scalar_reg_read(sop2_object.ssrc1, sgpr_file);
                    
                    
                    switch (sop2_object.opcode) {
                        case 0b0000000: //s_add_u32
                            //printf("s_add_u32\n");
                            expected = a + b;
                            scalar_reg_write(sop2_object.sdst, expected, sgpr_file);
                            //printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000001: //s_sub_u32
                            //printf("s_sub_u32\n"); 
                            expected = a - b;
                            scalar_reg_write(sop2_object.sdst, expected, sgpr_file);
                            //printf("Generated value: %d", sgpr_file[sop2_object.sdst]);

                        break;
                        case 0b0000010: //s_mul_i32
                            //printf("s_mul_i32\n");
                            expected = a * b;
                            scalar_reg_write(sop2_object.sdst, expected, sgpr_file);
                            //printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000011: //s_xor_b32
                            //printf("s_xor_b32\n");
                            expected = a ^ b;
                            scalar_reg_write(sop2_object.sdst, expected, sgpr_file);
                            //printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000100: //s_lshl_b32
                            //printf("s_lshl_b32\n");
                            expected = a << (b & 0x1F);
                            scalar_reg_write(sop2_object.sdst, expected, sgpr_file);
                            //printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000101: //s_lshr_b32
                            //printf("s_lshr_b32\n");
                            expected = a >> (b & 0x1F);
                            scalar_reg_write(sop2_object.sdst, expected, sgpr_file);
                            //printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000110: //s_ashr_i32
                            //printf("s_ashr_i32\n");
                            expected = (uint32_t)((int32_t)a >> (b & 0x1F));
                            scalar_reg_write(sop2_object.sdst, expected, sgpr_file);
                            //printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000111: //s_and_b32
                            //printf("s_and_b32\n");
                            expected = a & b;
                            scalar_reg_write(sop2_object.sdst, expected, sgpr_file);
                            //printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        default: //s_or_b32
                            //printf("s_or_b32\n");
                            expected = a | b;
                            scalar_reg_write(sop2_object.sdst, expected, sgpr_file);
                            //printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                    }
                break;
                
                case SOPK: 
                    if (!(((instruction >> 22) & 0x1F) == 0b00011)) { //if it's not cbranch_i_fork
                        DecodeSOPK sopk_object = decodeSOPK(instruction);
                        //printf("SOPK\n");
                        //printf("simm16: %d\n", sopk_object.simm16);
                        //printf("sdst: %d\n",   sopk_object.sdst);
                        //printf("opcode: %d\n", sopk_object.opcode);

                        a = scalar_reg_read(sopk_object.sdst, sgpr_file);
                        //b right now is of the form uint16_t
                        b = sopk_object.simm16;
                        b = (int32_t)(int16_t)b;
                        

                        switch (sopk_object.opcode) {
                            case 0b0000000: //s_addk_i32
                                expected = (uint32_t)(a + b); //b already s.ext
                                scalar_reg_write(sopk_object.sdst, expected, sgpr_file);
                            break;
                            case 0b0000001: //s_movk_i32
                                expected = (uint32_t)b; //just store the value directly 
                                scalar_reg_write(sopk_object.sdst, expected, sgpr_file);
                            break;
                            case 0b0000010: //s_mulk_i32
                                expected = a * b;
                                scalar_reg_write(sopk_object.sdst, expected, sgpr_file);
                            break;
                        }
                        
                    } else {
                        printf("BRANCH"); //cbranch_i_fork
                    }
                break;
                
                case SOP1:
                    if (!(((instruction >> 7) & 0xFF) == 0b00000101)) { //if it's not cbranch_join
                        DecodeSOP1 sop1_object = decodeSOP1(instruction);
                        printf("SOP1\n");
                        printf("ssrc0: %d\n",  sop1_object.ssrc0);
                        printf("opcode: %d\n", sop1_object.opcode);
                        printf("sdst: %d\n",   sop1_object.sdst);
                    } else {
                        printf("BRANCH"); //cbranch_join
                    }
                break;
                case SOPC:
                    DecodeSOPC sopc_object = decodeSOPC(instruction);
                    printf("SOPC\n");
                    printf("ssrc0: %d\n",  sopc_object.ssrc0);
                    printf("ssrc1: %d\n",  sopc_object.ssrc1);
                    printf("opcode: %d\n", sopc_object.opcode);

                break;
                case SOPP:
                DecodeSOPP sopp_object = decodeSOPP(instruction);
                    printf("SOPP\n");
                    printf("opcode: %d\n", sopp_object.opcode);
                    printf("simm16: %d\n", sopp_object.simm16);
                break;
            }
        break;

        case 0:
            printf("vector\n");
        break;
    }
}