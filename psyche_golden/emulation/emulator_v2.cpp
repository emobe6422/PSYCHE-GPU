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
#define VCC          59
//#define EXEC         60


/**
 * Scalar General Purpose File. Represents a read-only
 * L1 cache. Coherency point (whatever that means idek yet)
 * is the R/W L2 cache shared by it and the Vector L1 cache.
 * 59 sGPRs that can serve as operands or SDSTs and 59-63 are
 * reserved for VCC, EXEC, VCCZ, EXECZ and SCC respectively. 59 and 60
 * are R/W, 61 and 62 are R/O and 63 is source only. It is up to the user 
 * to ensure nothing besides VCC and EXEC are written into VCC and EXEC
 * (ex: if you use s59 instead of vcc)
 */
uint32_t sgpr_file[SGPR_COUNT+1] = {}; //+1 for VCC since it's R/W (0->59)
uint32_t vccz = (sgpr_file[VCC] == 0) ? 1 : 0;

uint32_t instruction_memory[16] = {};



//EXEC should be a standalone register
uint32_t exec = 0xFFFFFFFF;
uint32_t execz = (exec == 0) ? 1 : 0;

uint32_t scc; //0 or 1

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


int main () {
    uint32_t instruction = 0x8000C101;
    /*----SOP2----*/ 
    //0x8000C101 s_add_u32 s3, s1, s2
    //
    /*----SOPK----*/ 
    //0x88070080 s_addk_i32 s7 128
    //0x8896FF2C s_cbranch_i_fork s22, -212
    /*----SOP1----*/ 
    //0x97E00285 s_cbranch_join s5
    //0x97E18004 s_cmov_b32 s3, s4
    /*----SOPC----*/ 
    //0x9FE04101 s_cmp_lt_i32 s1, s2
    /*----SOPP----*/ 
    //0xA78D000A s_cbranch_execnz 10
    DecodeSOP2 sop2_object = decodeSOP2(instruction);
    DecodeSOPK sopk_object = decodeSOPK(instruction);
    DecodeSOP1 sop1_object = decodeSOP1(instruction);
    DecodeSOPC sopc_object = decodeSOPC(instruction);
    DecodeSOPP sopp_object = decodeSOPP(instruction);
    DecodeSMEM smem_object = decodeSMEM(instruction);
    //BRANCH

    //Populate the sGPR file here


    //instruction[31] = 1 ? scalar : vector;
    uint32_t a_u;
    uint32_t b_u;
     switch ((instruction >> 31) & 0x1) {
        case 1:
            printf("scalar, ");
            switch ((instruction >> 27) & 0x7) {
                case SOP2: 
                    printf("SOP2\n");
                    printf("sdst: %d\n",   sop2_object.sdst);
                    printf("ssrc0: %d\n",  sop2_object.ssrc0);
                    printf("ssrc1: %d\n",  sop2_object.ssrc1);
                    printf("opcode: %d\n\n", sop2_object.opcode);
                    switch (sop2_object.opcode) {
                        case 0b0000000: //s_add_u32
                            printf("s_add_u32\n");
                            a_u = sgpr_file[sop2_object.ssrc0];
                            b_u = sgpr_file[sop2_object.ssrc1]; 
                            sgpr_file[sop2_object.sdst] = a_u + b_u;
                            printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000001: //s_sub_u32
                            printf("s_sub_u32\n");
                            a_u = sgpr_file[sop2_object.ssrc0];
                            b_u = sgpr_file[sop2_object.ssrc1]; 
                            sgpr_file[sop2_object.sdst] = a_u - b_u;
                            printf("Generated value: %d", sgpr_file[sop2_object.sdst]);

                        break;
                        case 0b0000010: //s_mul_i32
                            printf("s_mul_i32\n");
                            a_u = sgpr_file[sop2_object.ssrc0];
                            b_u = sgpr_file[sop2_object.ssrc1]; 
                            sgpr_file[sop2_object.sdst] = a_u * b_u;
                            printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000011: //s_xor_b32
                            printf("s_xor_b32\n");
                            a_u = sgpr_file[sop2_object.ssrc0];
                            b_u = sgpr_file[sop2_object.ssrc1]; 
                            sgpr_file[sop2_object.sdst] = a_u ^ b_u;
                            printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000100: //s_lshl_b32
                            printf("s_lshl_b32\n");
                            a_u = sgpr_file[sop2_object.ssrc0];
                            b_u = sgpr_file[sop2_object.ssrc1]; 
                            sgpr_file[sop2_object.sdst] = a_u << (b_u & 0x1F);
                            printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000101: //s_lshr_b32
                            printf("s_lshr_b32\n");
                            a_u = sgpr_file[sop2_object.ssrc0];
                            b_u = sgpr_file[sop2_object.ssrc1]; 
                            sgpr_file[sop2_object.sdst] = a_u >> (b_u & 0x1F);
                            printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000110: //s_ashr_i32
                        printf("s_ashr_i32\n");
                            a_u = sgpr_file[sop2_object.ssrc0];
                            b_u = sgpr_file[sop2_object.ssrc1]; 
                            sgpr_file[sop2_object.sdst] = (uint32_t)((int32_t)a_u >> (b_u & 0x1F));
                            printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        case 0b0000111: //s_and_b32
                        printf("s_and_b32\n");
                            a_u = sgpr_file[sop2_object.ssrc0];
                            b_u = sgpr_file[sop2_object.ssrc1]; 
                            sgpr_file[sop2_object.sdst] = a_u & b_u;
                            printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                        default: //s_or_b32
                            printf("s_or_b32\n");
                            a_u = sgpr_file[sop2_object.ssrc0];
                            b_u = sgpr_file[sop2_object.ssrc1]; 
                            sgpr_file[sop2_object.sdst] = a_u | b_u;
                            printf("Generated value: %d", sgpr_file[sop2_object.sdst]);
                        break;
                    }
                break;
                
                case SOPK: 
                    if (!(((instruction >> 22) & 0x1F) == 0b00010)) { //if it's not cbranch_i_fork
                        printf("SOPK\n");
                        printf("simm16: %d\n", sopk_object.simm16);
                        printf("sdst: %d\n",   sopk_object.sdst);
                        printf("opcode: %d\n", sopk_object.opcode);
                    } else {
                        printf("BRANCH"); //cbranch_i_fork
                    }
                break;
                
                case SOP1:
                    if (!(((instruction >> 7) & 0xFF) == 0b00000101)) { //if it's not cbranch_join
                        printf("SOP1\n");
                        printf("ssrc0: %d\n",  sop1_object.ssrc0);
                        printf("opcode: %d\n", sop1_object.opcode);
                        printf("sdst: %d\n",   sop1_object.sdst);
                    } else {
                        printf("BRANCH"); //cbranch_join
                    }
                break;
                case SOPC:
                    printf("SOPC\n");
                    printf("ssrc0: %d\n",  sopc_object.ssrc0);
                    printf("ssrc1: %d\n",  sopc_object.ssrc1);
                    printf("opcode: %d\n", sopc_object.opcode);

                break;
                case SOPP:
                    printf("SOPP\n");
                    printf("opcode: %d\n", sopp_object.opcode);
                    printf("simm16: %d\n", sopp_object.simm16);
                break;
            }
        break;

        case 0:
            printf("vector");
        break;
    }


    
    return 0;
}
