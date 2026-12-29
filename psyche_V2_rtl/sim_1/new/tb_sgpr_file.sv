`timescale 1ns / 1ps

module tb_sgpr_file();
    logic        clk;
    logic [6:0]  ssrc0;
    logic [6:0]  ssrc1;
    logic [5:0]  sdst;
    logic [31:0] sgpr_in;
    logic        sgpr_write;
    logic [31:0] sgpr_out_0;
    logic [31:0] sgpr_out_1;
    int errors = 0, checks = 0;

    sgpr_file dut(
        .clk(clk),
        .ssrc0(ssrc0),
        .ssrc1(ssrc1),
        .sdst(sdst),
        .sgpr_in(sgpr_in),
        .sgpr_write(sgpr_write),
        .sgpr_out_0(sgpr_out_0),
        .sgpr_out_1(sgpr_out_1)
    );

    always #5 clk = ~clk;

    //reference model: what each SGPR should hold (s0 is hardwired to zero)
    logic [31:0] model [0:58];

    //drive on the negedge, write lands on the posedge
    task automatic write_reg(input logic [5:0] idx, input logic [31:0] val);
        @(negedge clk);
        sdst       = idx;
        sgpr_in    = val;
        sgpr_write = 1;
        @(negedge clk);
        sgpr_write = 0;
        if (idx != 0) model[idx] = val;
    endtask

    //drive a write with sgpr_write low: nothing should change
    task automatic write_disabled(input logic [5:0] idx, input logic [31:0] val);
        @(negedge clk);
        sdst       = idx;
        sgpr_in    = val;
        sgpr_write = 0;
        @(negedge clk);
    endtask

    //read both ports, wait past a posedge (works for combinational or registered reads), compare
    task automatic read_check(input logic [6:0] idx0, input logic [6:0] idx1);
        @(negedge clk);
        ssrc0 = idx0;
        ssrc1 = idx1;
        @(posedge clk); #1;
        checks += 2;
        if (sgpr_out_0 !== model[idx0]) begin
            $display("FAIL port 0: s%0d = %h, expected %h", idx0, sgpr_out_0, model[idx0]);
            errors++;
        end
        if (sgpr_out_1 !== model[idx1]) begin
            $display("FAIL port 1: s%0d = %h, expected %h", idx1, sgpr_out_1, model[idx1]);
            errors++;
        end
    endtask

    //write to x0 a non-zero value, then read it
    //plant some values in memory + see if they can be recovered out the other end
    //write edge values

    initial begin
        clk        = 0;
        sgpr_write = 0;
        sdst       = '0;
        sgpr_in    = '0;
        ssrc0      = '0;
        ssrc1      = '0;
        model[0]   = '0;

        //write to x0 a non-zero value, then read it
        write_reg(0, 32'hDEADBEEF);
        read_check(0, 0);

        //plant a distinct value in every register, then read them all back on both ports
        for (int i = 1; i <= 58; i++)
            write_reg(i, 32'hA5000000 | i);
        for (int i = 1; i <= 58; i++)
            read_check(i, 59 - i);                 //two different registers at once

        //same register on both ports
        read_check(17, 17);

        //writing s0 again must not disturb anyone else
        write_reg(0, 32'hFFFFFFFF);
        read_check(0, 1);

        //write edge values (top register included)
        write_reg(1,  32'h00000000);
        write_reg(2,  32'hFFFFFFFF);
        write_reg(3,  32'h80000000);
        write_reg(4,  32'h7FFFFFFF);
        write_reg(58, 32'h12345678);
        read_check(1, 2);
        read_check(3, 4);
        read_check(58, 1);

        //sgpr_write low: register must keep its old value
        write_disabled(5, 32'hBADBAD00);
        read_check(5, 0);

        //overwrite: last write wins
        write_reg(6, 32'h11111111);
        write_reg(6, 32'h22222222);
        read_check(6, 6);

        //random writes and reads checked against the model
        for (int i = 0; i < 500; i++) begin
            write_reg($urandom_range(0, 58), $urandom);
            read_check($urandom_range(0, 58), $urandom_range(0, 58));
        end

        if (errors == 0) $display("PASS: %0d checks", checks);
        else             $display("FAIL: %0d errors in %0d checks", errors, checks);
        $finish;
    end
endmodule
