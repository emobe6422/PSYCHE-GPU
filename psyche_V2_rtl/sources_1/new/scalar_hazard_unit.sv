`timescale 1ns / 1ps

module scalar_hazard_unit(
    /* later an instruction valid signal to ensure i 
     * dont end up w/ drivel on the 1st cycle for outputs.
     */
    input logic clk, rst,
    input logic [6:0] opcode,
    input logic out_valid,
    output logic stall, //Completely freeze the pipeline(none yet tho)
    output logic in_valid
    );
    
    logic busy;

    always_comb begin
        //stall until the multiply is complete
        stall = ((opcode[3:0] == 4'b0010) && !out_valid);
        in_valid = ((opcode[3:0] == 4'b0010) && !busy);
    end
    
    always_ff @(posedge clk) begin
        if (rst) begin
            busy <= 0;
        end else if (in_valid) begin
            busy <= 1;
        end else if (out_valid) begin
            busy <= 0;
        end
    end
endmodule


