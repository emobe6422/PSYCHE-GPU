`timescale 1ns / 1ps

module scalar_alu #(
    parameter SOP2 = 3'b000,
    parameter SOPK = 3'b001,
    parameter SOP1 = 3'b010,
    parameter SOPC = 3'b011,
    parameter SOPP = 3'b100,
    parameter SMEM = 3'b101
    )(
    input logic  [6:0]  opcode,
    input logic  [2:0]  scalar_type,
    input logic  [31:0] s_operand_0,
    input logic  [31:0] s_operand_1,
    output logic [31:0] salu_out
    );
    
    //The multiplication should not be allowed to be routed here
    always_comb begin
        case (scalar_type)
            SOP2: begin
                case (opcode[3:0])
                    4'b0000: salu_out = s_operand_0 + s_operand_1;
                    4'b0001: salu_out = s_operand_0 - s_operand_1;
                    4'b0010: begin
                    //multiplier - produce something random; it'll be multiplexed away anyway
                        salu_out = 32'd42;
                    end
                    4'b0011: salu_out = s_operand_0 ^ s_operand_1;
                    4'b0100: salu_out = s_operand_0 << s_operand_1[4:0];
                    4'b0101: salu_out = s_operand_0 >> s_operand_1[4:0];
                    4'b0110: salu_out = $signed(s_operand_0) >>> s_operand_1[4:0];
                    4'b0111: salu_out = s_operand_0 & s_operand_1;
                    default: salu_out = s_operand_0 | s_operand_1;
                endcase
            end
            SOPK: begin
                case (opcode[4:0])
                5'b00000: salu_out = s_operand_0 + s_operand_1; //s_addk_i32
                5'b00001: salu_out = s_operand_0 + s_operand_1; //s_movk_i32
                5'b00010: salu_out = 32'd42; //s_mulk_i32
                endcase
            
            end 
        endcase
    end
endmodule
