`timescale 1ns / 1ps

module immediate_generator(
    input logic [31:0] instruction,
    output logic [31:0] sk_imm //scalar constant
    );
    
    assign sk_imm = { {16{instruction[15]}}, instruction[15:0] }; //sign-extend
endmodule
