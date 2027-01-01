Parallelized SIMT-Yielding Computational Hardware Engine (PSYCHE)

AI was strictly used as little as possible for RTL generation/verification to focus on learning. (<10%)

SystemVerilog RTL:

/**/

C++ code:

Emulator - 90%ish my work. Claude helped catch some bugs here and there but I wanted it to be completely my design.

Assembler - Used to take an instruction like s_mul_i32 s1, s2, s3 and convert it to its hex representation like 0x8005CA32 (idk). Completely Clauded.

Generator - Used to create random instructions for testing purposes with a focus on edge cases. Also used to verify the assembler. 60% Claude.

!!Add an MITNC license at some point!!
