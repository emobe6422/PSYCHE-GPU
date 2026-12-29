#include "assembler_v2.h"
#include <cstdio>
#include <iostream>
#include <stdexcept>

using namespace std;

// Usage: ./assembler_v2 s_add_u32 s3, s1, s2   -> prints the type and hex word(s)
//        ./assembler_v2                         -> prompts for one instruction
int main(int argc, char** argv) {
    string line;
    if (argc > 1) {
        // Rejoin the arguments, since the shell splits the instruction on spaces.
        for (int i = 1; i < argc; i++) {
            if (i > 1) line += ' ';
            line += argv[i];
        }
    } else {
        printf("instruction: ");
        if (!getline(cin, line)) return 1;
    }

    try {
        Assembled a = assemble_line(line);
        if (a.words.empty()) { fprintf(stderr, "no instruction given\n"); return 1; }
        printf("type: %s\n", a.format.c_str());
        for (uint32_t w : a.words) printf("hex:  0x%08X\n", w);
    } catch (const exception& e) {
        fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }
    return 0;
}