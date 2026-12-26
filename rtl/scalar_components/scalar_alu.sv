`timescale 1ns / 1ps

module scalar_alu(
    input logic  [6:0]  opcode,
    input logic  [31:0] s_operand_0,
    input logic  [31:0] s_operand_1,
    output logic [31:0] salu_out
    );
    
    //The multiplication should not be allowed to be routed here
    always_comb begin
        case (opcode[3:0])
            4'b0000: salu_out = s_operand_0 + s_operand_1;
            4'b0001: salu_out = s_operand_0 - s_operand_1;
            4'b0010: begin
            //multiplier - produce some bs; it'll be multiplexed away anyway
                salu_out = 0;
            end
            4'b0011: salu_out = s_operand_0 ^ s_operand_1;
            4'b0100: salu_out = s_operand_0 >> s_operand_1[4:0];
            4'b0101: salu_out = s_operand_0 << s_operand_1[4:0];
            4'b0110: salu_out = $signed(s_operand_0) >>> s_operand_1[4:0];
            4'b0111: salu_out = s_operand_0 & s_operand_1;
            default: salu_out = s_operand_0 | s_operand_1;
        endcase
    end
endmodule
