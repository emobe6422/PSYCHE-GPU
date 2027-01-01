`timescale 1ns / 1ps

module scalar_control #(
    parameter SOP2 = 3'b000,
    parameter SOPK = 3'b001,
    parameter SOP1 = 3'b010,
    parameter SOPC = 3'b011,
    parameter SOPP = 3'b100,
    parameter SMEM = 3'b101
    )(
    input logic [2:0] scalar_type,
    input logic [6:0] opcode,
    output logic k_mux,
    output logic sgpr_write
    //output logic something something multiply
    );
    
    always_comb begin
        k_mux = 0;
        sgpr_write = 0;
        case (scalar_type)
            SOP2: begin
                sgpr_write = 1; 
            end
            SOPK: begin
                sgpr_write = 1; 
                k_mux = 1;
                
            end
            SOP1: ;
            SOPC: ;
            SOPP: ;
            SMEM: ;
        endcase
    end
endmodule
