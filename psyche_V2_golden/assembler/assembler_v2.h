#pragma once
#include <cstdint>
#include <string>
#include <vector>

struct Tokens {
    std::string mnemonic;
    std::vector<std::string> operands;
    std::vector<std::string> modifiers;
};

// Strips comments, trims, lowercases.
std::string clean_line(const std::string& raw);

// Splits a cleaned line into mnemonic, operands and modifiers.
Tokens tokenize(const std::string& line);

// Encode one instruction of each format.
std::vector<uint32_t> assemble_sop2(const Tokens& t);
std::vector<uint32_t> assemble_sopk(const Tokens& t);
std::vector<uint32_t> assemble_sop1(const Tokens& t);
std::vector<uint32_t> assemble_sopc(const Tokens& t);
std::vector<uint32_t> assemble_sopp(const Tokens& t);

// Result of assembling one line.
struct Assembled {
    std::string           format;   // "SOP2", "SOPK", "SOP1", "SOPC", "SOPP"
    std::vector<uint32_t> words;    // encoded instruction word(s)
};

// Assembles one source line; returns no words for blank/comment lines.
Assembled assemble_line(const std::string& raw);
