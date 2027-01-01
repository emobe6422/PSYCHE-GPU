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
    wire k_mux;

    // ---- sgpr_file wires ---- //
    //wire        clk;
    //wire [6:0]  ssrc0;
    //wire [6:0]  ssrc1;
    //wire [5:0]  sdst;
   // wire [31:0] sgpr_in;
    wire        sgpr_write;
    wire [31:0] sgpr_out_0;
    wire [31:0] sgpr_out_1;
    
    // ---- scalar_alu wires ---- //
    //wire [7:0]  opcode;
    //wire [31:0] s_operand_0; THESE DONT DO ANYTHING
    //wire [31:0] s_operand_1; THESE DONT DO ANYTHING
    wire [31:0] salu_out;
    
    // ---- scalar_hazard_unit wires ---- //
    //wire clk, rst;
    //wire [6:0] opcode;
    wire out_valid;
    wire stall;
    wire in_valid;
    
    // ---- scalar_multiplier wires ---- //
    //wire clk, rst;
    //wire in_valid;
    //wire [31:0] d_in_0, d_in_1; unused
    //wire out_valid;
    wire [31:0] out;
    
    // ---- immediate_generator wires ---- //
    //wire [31:0] instruction;
    wire [31:0] sk_imm;
    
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
        .sgpr_write(sgpr_write),
        .k_mux(k_mux)
    );
    
    wire [31:0] mux_output;
    assign mux_output = (out_valid) ? out : salu_out;
    
    //sgpr _write shouldn't write for garbage mul stuff
    
    wire wb_en;
    assign wb_en = (sgpr_write && !stall) || out_valid;
    
    // ---- sgpr_file ---- //
    sgpr_file sgpr_file(
        .clk(clk),
        .ssrc0(ssrc0),
        .ssrc1(ssrc1),
        .sdst(sdst),
        .sgpr_in(mux_output), //WIRE THE ALU OUT TO SGPR IN
        .sgpr_write(wb_en),
        .sgpr_out_0(sgpr_out_0),
        .sgpr_out_1(sgpr_out_1)
    );
    
    immediate_generator immediate_generator(
        .instruction(instruction),
        .sk_imm(sk_imm)
    );
    
    //mux here for SOPK arithmetic operation
    wire [31:0] constant_mux_out;
    assign constant_mux_out = (k_mux) ? sk_imm : sgpr_out_1;
    
    
    // ---- scalar_alu ---- //
    scalar_alu scalar_alu(
        .opcode(opcode),
        .s_operand_0(sgpr_out_0), //PAY ATTN HERE
        .s_operand_1(constant_mux_out), //PAY ATTN HERE
        .salu_out(salu_out),
        .scalar_type(scalar_type)
    );  
    
    // ---- scalar_hazard_unit ---- //
    scalar_hazard_unit scalar_hazard_unit(
        .clk(clk),
        .rst(rst),
        .opcode(opcode),
        .out_valid(out_valid),
        .stall(stall),
        .in_valid(in_valid)
    );
    
    // ---- scalar_multiplier ---- //
    scalar_multiplier scalar_multiplier(
        .clk(clk), 
        .rst(rst),
        .in_valid(in_valid),
        .d_in_0(sgpr_out_0),
        .d_in_1(constant_mux_out),
        .out_valid(out_valid),
        .out(out)
    );
    
    
    
    
    /**   
     * the PC and other pipelining reigsters don't exist yet, so
     * stall only exists to inform the testbench to not issue another
     * instructio yet. In its final form, stall would remain a "internal"
     * signal the tb wouldn't have access to.
     */
endmodule
