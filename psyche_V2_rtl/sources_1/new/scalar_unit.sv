`timescale 1ns / 1ps

module scalar_unit(
    input logic clk, rst,
    input logic [31:0] instruction
    );
    // ---- scalar_decode wires ---- //
    //wire [31:0] instruction;
    wire [6:0]  opcode;
    wire [6:0]  ssrc0;
    wire [6:0]  ssrc1;
    wire [5:0]  sdst;
    wire [15:0] simm16;
    wire [2:0]  scalar_type;
    
    // ---- scalar_control wires ---- //
    //wire logic [2:0] scalar_type;
    //wire logic [6:0] opcode;
    //wire sgpr_write;

    // ---- sgpr_file wires ---- //
    //wire        clk;
    //wire [6:0]  ssrc0;
    //wire [6:0]  ssrc1;
    //wire [5:0]  sdst;
    wire [31:0] sgpr_in;
    wire        sgpr_write;
    wire [31:0] sgpr_out_0;
    wire [31:0] sgpr_out_1;
    
    // ---- scalar_alu wires ---- //
    //wire [7:0]  opcode;
    //wire [31:0] s_operand_0; THESE DONT DO ANYTHING
    //wire [31:0] s_operand_1; THESE DONT DO ANYTHING
    wire [31:0] salu_out;
    
    // ---- scalar_decode ---- //
    scalar_decode scalar_decode(
        .instruction(instruction),
        //offset
        //sbase
        .opcode(opcode),
        .ssrc0(ssrc0),
        .ssrc1(ssrc1),
        .sdst(sdst),
        .simm16(simm16),
        .scalar_type(scalar_type)
    );
    
    // ---- scalar control ---- //
    scalar_control scalar_control(
        .scalar_type(scalar_type),
        .opcode(opcode),
        .sgpr_write(sgpr_write)
    );
    
    // ---- sgpr_file ---- //
    sgpr_file sgpr_file(
        .clk(clk),
        .ssrc0(ssrc0),
        .ssrc1(ssrc1),
        .sdst(sdst),
        .sgpr_in(salu_out), //WIRE THE ALU OUT TO SGPR IN
        .sgpr_write(sgpr_write),
        .sgpr_out_0(sgpr_out_0),
        .sgpr_out_1(sgpr_out_1)
    );
    
    // ---- scalar_alu ---- //
    scalar_alu scalar_alu(
        .opcode(opcode),
        .s_operand_0(sgpr_out_0), //PAY ATTN HERE
        .s_operand_1(sgpr_out_1), //PAY ATTN HERE
        .salu_out(salu_out)
    );  
endmodule
