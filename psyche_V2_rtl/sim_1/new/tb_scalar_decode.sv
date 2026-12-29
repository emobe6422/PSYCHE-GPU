`timescale 1ns / 1ps

module tb_scalar_decode();
    logic [31:0] instruction;
    logic [7:0]  opcode;
    logic [6:0]  ssrc0;
    logic [6:0]  ssrc1;
    logic [5:0]  sdst;
    logic [15:0] simm16;

    scalar_decode dut(
        .instruction(instruction),
        .opcode(opcode),
        .ssrc0(ssrc0),
        .ssrc1(ssrc1),
        .sdst(sdst),
        .simm16(simm16)
    );
    
    
    /*----SOP2----*/ 
    //0x8000C101 s_add_u32 s3, s1, s2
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
    
    //for checking combinational inputs, throw in a small delay so u can check a diff value each cycle
    initial begin
        instruction = 32'h8000C101; //s_add_u32 s3, s1, s2
        #1;
        $display("#1 | opcode: %d, source 0: %d, source 1: %d, source dest: %d, signed immediate: %d", dut.opcode, dut.ssrc0, dut.ssrc1, dut.sdst, dut.simm16);
        
        
        instruction = 32'h88070080; //s_addk_i32 s7 128
        #1;
        $display("#2 | opcode: %d, source 0: %d, source 1: %d, source dest: %d, signed immediate: %d", dut.opcode, dut.ssrc0, dut.ssrc1, dut.sdst, dut.simm16);
          
        instruction = 32'h8896FF2C; //s_cbranch_i_fork s22, -212
        #1;
        $display("#3 | opcode: %d, source 0: %d, source 1: %d, source dest: %d, signed immediate: %d", dut.opcode, dut.ssrc0, dut.ssrc1, dut.sdst, $signed(dut.simm16));
        
        instruction = 32'h97E00285; //s_cbranch_join s5
        #1;
        $display("#4 | opcode: %d, source 0: %d, source 1: %d, source dest: %d, signed immediate: %d", dut.opcode, dut.ssrc0, dut.ssrc1, dut.sdst, dut.simm16);
       
        instruction = 32'h97E18004; //s_cmov_b32 s3, s4
        #1;
        $display("#5 | opcode: %d, source 0: %d, source 1: %d, source dest: %d, signed immediate: %d", dut.opcode, dut.ssrc0, dut.ssrc1, dut.sdst, dut.simm16);
        
        instruction = 32'h9FE04101; //s_cmp_lt_i32 s1, s2
        #1;
        $display("#6 | opcode: %d, source 0: %d, source 1: %d, source dest: %d, signed immediate: %d", dut.opcode, dut.ssrc0, dut.ssrc1, dut.sdst, dut.simm16);
        
        instruction = 32'hA78D000A; //s_cbranch_execnz 10
        #1;
        $display("#7 | opcode: %d, source 0: %d, source 1: %d, source dest: %d, signed immediate: %d", dut.opcode, dut.ssrc0, dut.ssrc1, dut.sdst, dut.simm16);
        $finish;
    end   
endmodule
