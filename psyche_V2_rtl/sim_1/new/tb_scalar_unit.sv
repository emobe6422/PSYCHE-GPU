`timescale 1ns / 1ps

module tb_scalar_unit#(
    parameter NUM_SGPRS = 59
    )();
    logic clk, rst;
    logic [31:0] instruction;
    logic [31:0] a, b;
    logic [31:0] expected, actual;
    int errors = 0, checks = 0;
    int fd, line = 0;
   
    scalar_unit dut(
        .clk(clk),
        .rst(rst),
        .instruction(instruction)
    );
    
    initial begin
        clk = 0;
        forever #5 clk = ~clk;
    end
    
    //reset
    task automatic reset();
        rst = 1;
        instruction = '0;
        a = '0;
        b = '0;
        expected = '0;
        actual = '0;
        repeat (2) @(negedge clk);
        rst = 0;
    endtask
    
    //idle
    task automatic idle (input int n);
        repeat (n) @(posedge clk);
    endtask
 
    
    /**
    * An interesting issue: If i provide the registers declared in sgpr_file as
    * an input, then it creates a copy of the array rather than directly modifying
    * the intended array   
    */
    task automatic inject(input logic [6:0] ssrc0, ssrc1, input logic [31:0] a, b);
        @(negedge clk);
        dut.sgpr_file.registers[ssrc0] = a;
        dut.sgpr_file.registers[ssrc1] = b;
    endtask
    
    //General testing
    logic [31:0] f_instr, f_a, f_b, f_expected;

    initial begin
        fd = $fopen("C:/Users/Emmanuel/psyche_V2_golden/instruction_files/instructions.hex", "r");
        if (fd == 0) $fatal(1, "cannot open instructions.hex");
        reset();
    
        while ($fscanf(fd, "%h %h %h %h\n", f_instr, f_a, f_b, f_expected) == 4) begin
            @(negedge clk);
            instruction = f_instr; //Since instruction has to be parsed before inject makes sense
            a           = f_a;
            b           = f_b;
            expected    = f_expected;
    
            inject(instruction[6:0], instruction[13:7], a, b);
            #1; //let stall update for the new instruction
            wait (!dut.scalar_hazard_unit.stall); //I learned wait was a thing. Thanks claude
            @(posedge clk); 
            #1; 
    
            actual = dut.sgpr_file.registers[instruction[19:14]];
            if (actual !== expected) begin
                $display("MISMATCH line %0d: instruction=%h a=%h b=%h expected=%h got=%h",
                         line, instruction, a, b, expected, actual);
                errors++;
            end
            line++;
        end
        $fclose(fd);
        if (errors == 0) $display("PASS: %0d vectors", line);
        else             $display("FAIL: %0d of %0d vectors", errors, line);
        $finish;
    end
    
    
    //4: s_mul_i32 s27, s17, s58 | a=0x4FF27019 b=0x1F477321 | expected=0x548AAE39
    //2: s_and_b32 s33, s54, s28 | a=0xAD3399EF b=0x55555555 | expected=0x05111145
    //8026DD11 4FF27019 1F477321 548AAE39
    
    /*Directed testing for multiplication, followed by arithmetic instr*/
    /*initial begin
        reset();
        @(negedge clk);
        instruction = 32'h8026DD11; //Since instruction has to be parsed before inject makes snese
        a = 32'h4FF27019;
        b = 32'h1F477321;
        expected = 32'h548AAE39;
        inject(instruction[6:0], instruction[13:7], a, b);
        wait (!dut.scalar_hazard_unit.stall); //Stall's purpose is to ensure the multiply instruction is completed!
        #1;
        @(posedge clk);  
        $finish;
    end*/
    
endmodule

//once stall goes high i dont think it ever goes back low
