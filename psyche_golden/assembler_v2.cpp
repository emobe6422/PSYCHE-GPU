#include "assembler_v2.h"

//take in S_CBRANCH_VCCZ and spit out 0x yadda yadda yadda
//separate into mnemonic and everything else

/**
 * SMEM ----------------
 *
 * LOAD_DWORD 0b00000
 * DCACHE_INV 0b00001
 *
 * SOP2 ----------------
 *
 * ADD  0b0000000
 * SUB  0b0000001
 * MUL  0b0000010
 * XOR  0b0000011
 * LSHL 0b0000100
 * LSHR 0b0000101
 * ASHR 0b0000110
 * AND  0b0000111
 * OR   0b0001000
 *
 * SOPK ----------------
 *
 * ADDK 0b00000
 * MOVK 0b00001
 * MULK 0b00010
 * CBRANCH_I_FORK 0b00011
 *
 * SOP1 ----------------
 *
 * CMOV 0b0000000
 * NOT 0b0000001
 * getPC 0b0000010
 * setPC 0b0000011
 * swapPC 0b0000100
 * CBRANCH_JOIN 0b0000101
 * ABS 0b0000110
 * MOV 0b0000111
 *
 * SOPC ----------------
 *
 * CMP_{EQ, LT, GE, LTU, GEU}
 * 0b0000000
 * 0b0000001
 * 0b0000010
 * 0b0000011
 * 0b0000100
 *
 * SOPP ----------------
 *
 * NOP -> 0b0000000
 * ENDPGM -> 0b0000001
 * BRANCH -> 0b0000010
 * CBRANCH_SCC0 -> 0b0000011
 * BARRIER -> 0b0000100
 * WAITCNT -> 0b0000101
 * SLEEP -> 0b0000110
 * SETPRIO -> 0b000111
 * ICACHE_INV -> 0b0001000
 * CBRANCH_SCC1 -> 0b0001001
 * CBRANCH_VCCZ -> 0b0001010
 * CBRANCH_VCCNZ -> 0b0001011
 * CBRANCH_EXECZ -> 0b0001100
 * CBRANCH_EXECNZ -> 0b0001101
 */

#include <cstdio>
#include <sstream>
#include <iostream>
#include <unordered_map>
#include <stdexcept>
#include <algorithm>
#include <cctype>

using namespace std;

/**
 * Scalar operand codes (6 bits in SDST, 7 bits in SSRC0/SSRC1)
 *   0 - 58   s0 - s58
 *   59       vcc
 *   60       exec
 *   61       vccz   (source only, read-only status)
 *   62       execz  (source only, read-only status)
 *   63       scc    (source only)
 *   64 - 127 reserved (inline constants / literal later)
 */
constexpr uint32_t NUM_SGPRS  = 59;
constexpr uint32_t CODE_VCC   = 59;
constexpr uint32_t CODE_EXEC  = 60;
constexpr uint32_t CODE_VCCZ  = 61;
constexpr uint32_t CODE_EXECZ = 62;
constexpr uint32_t CODE_SCC   = 63;

/**
 * SOP2 encoding (MSB -> LSB):
 *   [31:27] 10000  [26:20] OP  [19:14] SDST  [13:7] SSRC1  [6:0] SSRC0
 * Assembly order (AMD syntax): s_op sdst, ssrc0, ssrc1
 * The bit layout puts SSRC1 above SSRC0, but AMD assembly writes src0 first.
 */
constexpr uint32_t SOP2_PREFIX = 0b10000;

/**
 * SOPK encoding (MSB -> LSB):
 *   [31:27] 10001  [26:22] OP  [21:16] SDST  [15:0] SIMM16
 * s_addk_i32 sdst, simm16      D = D + sext(SIMM16)       (sdst is also the source)
 * s_mulk_i32 sdst, simm16      D = D * sext(SIMM16)       (low 32 bits)
 * s_movk_i32 sdst, simm16      D = sext(SIMM16)
 * s_cbranch_i_fork smask, off  SDST field holds the lane-mask SGPR (a source);
 *                              target = PC + 4 + sext(SIMM16) * 4
 */
constexpr uint32_t SOPK_PREFIX = 0b10001;

static const unordered_map<string, uint32_t> SOPK_OPS = {
    {"s_addk_i32",       0b00000},
    {"s_movk_i32",       0b00001},
    {"s_mulk_i32",       0b00010},
    {"s_cbranch_i_fork", 0b00011}
};

/**
 * SOP1 encoding (MSB -> LSB):
 *   [31:21] 10010111111  [20:15] SDST  [14:7] OP  [6:0] SSRC0
 * Operand forms (unused fields are encoded as 0):
 *   s_cmov_b32     sdst, ssrc0   if (SCC) D = S0
 *   s_not_b32      sdst, ssrc0   D = ~S0
 *   s_getpc_b32    sdst          D = PC + 4
 *   s_setpc_b32    ssrc0         PC = S0
 *   s_swappc_b32   sdst, ssrc0   D = PC + 4; PC = S0
 *   s_cbranch_join ssrc0         join point for i_fork
 *   s_abs_i32      sdst, ssrc0   D = |S0|
 *   s_mov_b32      sdst, ssrc0   D = S0
 */
constexpr uint32_t SOP1_PREFIX = 0b10010111111;

enum class Sop1Form { DST_SRC, DST_ONLY, SRC_ONLY };

struct Sop1Info {
    uint32_t op;
    Sop1Form form;
    bool     full_reg_src;   // source must be a full register (PC/mask), not a status bit
};

static const unordered_map<string, Sop1Info> SOP1_OPS = {
    {"s_cmov_b32",     {0b00000000, Sop1Form::DST_SRC,  false}},
    {"s_not_b32",      {0b00000001, Sop1Form::DST_SRC,  false}},
    {"s_getpc_b32",    {0b00000010, Sop1Form::DST_ONLY, false}},
    {"s_setpc_b32",    {0b00000011, Sop1Form::SRC_ONLY, true}},
    {"s_swappc_b32",   {0b00000100, Sop1Form::DST_SRC,  true}},
    {"s_cbranch_join", {0b00000101, Sop1Form::SRC_ONLY, true}},
    {"s_abs_i32",      {0b00000110, Sop1Form::DST_SRC,  false}},
    {"s_mov_b32",      {0b00000111, Sop1Form::DST_SRC,  false}},
};

/**
 * SOPC encoding (MSB -> LSB):
 *   [31:21] 10011111111  [20:14] OP  [13:7] SSRC1  [6:0] SSRC0
 * Assembly order (AMD syntax): s_cmp_xx ssrc0, ssrc1     SCC = (S0 op S1)
 */
constexpr uint32_t SOPC_PREFIX = 0b10011111111;

static const unordered_map<string, uint32_t> SOPC_OPS = {
    {"s_cmp_eq_u32", 0b0000000},   // equality ignores signedness,
    {"s_cmp_eq_i32", 0b0000000},   // so both spellings are accepted
    {"s_cmp_lt_i32", 0b0000001},
    {"s_cmp_ge_i32", 0b0000010},
    {"s_cmp_lt_u32", 0b0000011},
    {"s_cmp_ge_u32", 0b0000100},
};

/**
 * SOPP encoding (MSB -> LSB):
 *   [31:23] 101001111  [22:16] OP  [15:0] SIMM16
 * Branch targets: PC + 4 + sext(SIMM16) * 4
 * s_waitcnt SIMM16 layout (AMD SI): vmcnt [3:0], expcnt [6:4], lgkmcnt [12:8];
 *   counters not listed default to their max (= don't wait on them).
 */
constexpr uint32_t SOPP_PREFIX = 0b101001111;

enum class SoppForm {
    NONE,       // no operand, SIMM16 = 0
    OPT_UIMM,   // optional unsigned immediate (default 0)
    UIMM,       // required unsigned immediate
    BRANCH,     // signed branch offset in instructions
    WAITCNT,    // vmcnt(n) expcnt(n) lgkmcnt(n)
};

struct SoppInfo {
    uint32_t op;
    SoppForm form;
    int64_t  max_imm;   // for OPT_UIMM / UIMM
};

static const unordered_map<string, SoppInfo> SOPP_OPS = {
    {"s_nop",            {0b0000000, SoppForm::OPT_UIMM, 15}},
    {"s_endpgm",         {0b0000001, SoppForm::NONE,     0}},
    {"s_branch",         {0b0000010, SoppForm::BRANCH,   0}},
    {"s_cbranch_scc0",   {0b0000011, SoppForm::BRANCH,   0}},
    {"s_barrier",        {0b0000100, SoppForm::NONE,     0}},
    {"s_waitcnt",        {0b0000101, SoppForm::WAITCNT,  0}},
    {"s_sleep",          {0b0000110, SoppForm::UIMM,     127}},
    {"s_setprio",        {0b0000111, SoppForm::UIMM,     3}},
    {"s_icache_inv",     {0b0001000, SoppForm::NONE,     0}},
    {"s_cbranch_scc1",   {0b0001001, SoppForm::BRANCH,   0}},
    {"s_cbranch_vccz",   {0b0001010, SoppForm::BRANCH,   0}},
    {"s_cbranch_vccnz",  {0b0001011, SoppForm::BRANCH,   0}},
    {"s_cbranch_execz",  {0b0001100, SoppForm::BRANCH,   0}},
    {"s_cbranch_execnz", {0b0001101, SoppForm::BRANCH,   0}},
};

static const unordered_map<string, uint32_t> SOP2_OPS = {
    {"s_add_u32",  0b0000000},
    {"s_sub_u32",  0b0000001},
    {"s_mul_i32",  0b0000010}, //i32 and u32 would be the same if u keep the low 32 bits only
    {"s_xor_b32",  0b0000011},
    {"s_lshl_b32", 0b0000100},
    {"s_lshr_b32", 0b0000101},
    {"s_ashr_i32", 0b0000110},
    {"s_and_b32",  0b0000111},
    {"s_or_b32",   0b0001000},
};

// Remove leading/trailing whitespace.
static string trim(const string& s) {
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == string::npos) return "";
    size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

// Split on whitespace, dropping empty pieces.
static vector<string> split_ws(const string& s) {
    vector<string> out;
    istringstream in(s);
    string word;
    while (in >> word) out.push_back(word);
    return out;
}

// Step 1: strip ; and // comments, trim, lowercase.
string clean_line(const string& raw) {
    string s = raw;
    size_t cut = min(s.find(';'), s.find("//"));
    if (cut != string::npos) s = s.substr(0, cut);
    s = trim(s);
    transform(s.begin(), s.end(), s.begin(),
              [](unsigned char ch) { return (char)tolower(ch); });
    return s;
}

// Expects a cleaned line: no comment, no label, already trimmed.
Tokens tokenize(const string& line) {
    Tokens t;

    // Step 2: mnemonic is everything up to the first whitespace.
    size_t sp = line.find_first_of(" \t");
    t.mnemonic = line.substr(0, sp);
    if (sp == string::npos) return t;               // no operands, e.g. s_endpgm

    string rest = trim(line.substr(sp));
    if (rest.empty()) return t;

    // s_waitcnt uses space-separated terms with no commas: vmcnt(0) lgkmcnt(0)
    if (t.mnemonic == "s_waitcnt") {
        t.operands = split_ws(rest);
        return t;
    }

    // Step 3: split operands on commas.
    vector<string> pieces;
    size_t start = 0;
    while (true) {
        size_t comma = rest.find(',', start);
        pieces.push_back(trim(rest.substr(start, comma - start)));
        if (comma == string::npos) break;
        start = comma + 1;
    }

    // The last piece may carry trailing modifiers: "0 offen offset:16"
    vector<string> last = split_ws(pieces.back());
    pieces.pop_back();
    if (!last.empty()) {
        pieces.push_back(last[0]);
        t.modifiers.assign(last.begin() + 1, last.end());
    }

    t.operands = pieces;
    return t;
}

// Parses "sN" (N = 0..58). Returns false if s is not an SGPR name.
static bool parse_sgpr(const string& s, uint32_t& index) {
    if (s.size() < 2 || s[0] != 's') return false;
    for (size_t i = 1; i < s.size(); i++)
        if (!isdigit((unsigned char)s[i])) return false;
    unsigned long n = stoul(s.substr(1));
    if (n >= NUM_SGPRS) throw runtime_error("SGPR out of range: " + s);
    index = (uint32_t)n;
    return true;
}

static uint32_t encode_src(const string& s) {
    uint32_t idx;
    if (parse_sgpr(s, idx)) return idx;
    if (s == "vcc")   return CODE_VCC;
    if (s == "exec")  return CODE_EXEC;
    if (s == "vccz")  return CODE_VCCZ;
    if (s == "execz") return CODE_EXECZ;
    if (s == "scc")   return CODE_SCC;
    throw runtime_error("bad source operand: " + s);
}

static uint32_t encode_dst(const string& s) {
    uint32_t idx;
    if (parse_sgpr(s, idx)) return idx;
    if (s == "vcc")  return CODE_VCC;
    if (s == "exec") return CODE_EXEC;
    if (s == "vccz" || s == "execz" || s == "scc")
        throw runtime_error(s + " is read-only and cannot be a destination");
    throw runtime_error("bad destination operand: " + s);
}

// Full-register source (lane mask, PC): SGPR, vcc or exec, not the 1-bit status codes.
static uint32_t encode_mask(const string& s) {
    uint32_t idx;
    if (parse_sgpr(s, idx)) return idx;
    if (s == "vcc")  return CODE_VCC;
    if (s == "exec") return CODE_EXEC;
    throw runtime_error("expected a full register (sN, vcc or exec): " + s);
}

// Parses a decimal, hex (0x..) or negative integer into [lo, hi].
static int64_t parse_imm(const string& s, int64_t lo, int64_t hi) {
    int64_t v;
    size_t used = 0;
    try {
        v = stoll(s, &used, 0);
    } catch (...) {
        throw runtime_error("bad immediate: " + s);
    }
    if (used != s.size()) throw runtime_error("bad immediate: " + s);
    if (v < lo || v > hi)
        throw runtime_error("immediate out of range [" + to_string(lo) + ", "
                            + to_string(hi) + "]: " + s);
    return v;
}

vector<uint32_t> assemble_sopk(const Tokens& t) {
    if (t.operands.size() != 2)
        throw runtime_error(t.mnemonic + " expects 2 operands");
    if (!t.modifiers.empty())
        throw runtime_error(t.mnemonic + " takes no modifiers");

    uint32_t op = SOPK_OPS.at(t.mnemonic);
    uint32_t sdst;
    int64_t  imm;

    if (t.mnemonic == "s_cbranch_i_fork") {
        // Branch offset in instructions (dwords); labels come with two-pass assembly.
        sdst = encode_mask(t.operands[0]);
        imm  = parse_imm(t.operands[1], -32768, 32767);
    } else {
        // Signed values, or a raw 16-bit pattern written in hex (e.g. 0xFFFF = -1).
        sdst = encode_dst(t.operands[0]);
        imm  = parse_imm(t.operands[1], -32768, 65535);
    }

    uint32_t word = (SOPK_PREFIX << 27)
                  | (op          << 22)
                  | (sdst        << 16)
                  | ((uint32_t)imm & 0xFFFF);
    return {word};
}

vector<uint32_t> assemble_sop1(const Tokens& t) {
    if (!t.modifiers.empty())
        throw runtime_error(t.mnemonic + " takes no modifiers");

    const Sop1Info& info = SOP1_OPS.at(t.mnemonic);
    uint32_t sdst  = 0;
    uint32_t ssrc0 = 0;

    switch (info.form) {
    case Sop1Form::DST_SRC:
        if (t.operands.size() != 2)
            throw runtime_error(t.mnemonic + " expects 2 operands: sdst, ssrc0");
        sdst  = encode_dst(t.operands[0]);
        ssrc0 = info.full_reg_src ? encode_mask(t.operands[1]) : encode_src(t.operands[1]);
        break;
    case Sop1Form::DST_ONLY:
        if (t.operands.size() != 1)
            throw runtime_error(t.mnemonic + " expects 1 operand: sdst");
        sdst = encode_dst(t.operands[0]);
        break;
    case Sop1Form::SRC_ONLY:
        if (t.operands.size() != 1)
            throw runtime_error(t.mnemonic + " expects 1 operand: ssrc0");
        ssrc0 = info.full_reg_src ? encode_mask(t.operands[0]) : encode_src(t.operands[0]);
        break;
    }

    uint32_t word = (SOP1_PREFIX << 21)
                  | (sdst        << 15)
                  | (info.op     << 7)
                  |  ssrc0;
    return {word};
}

vector<uint32_t> assemble_sopc(const Tokens& t) {
    if (t.operands.size() != 2)
        throw runtime_error(t.mnemonic + " expects 2 operands: ssrc0, ssrc1");
    if (!t.modifiers.empty())
        throw runtime_error(t.mnemonic + " takes no modifiers");

    uint32_t op    = SOPC_OPS.at(t.mnemonic);
    uint32_t ssrc0 = encode_src(t.operands[0]);
    uint32_t ssrc1 = encode_src(t.operands[1]);

    uint32_t word = (SOPC_PREFIX << 21)
                  | (op          << 14)
                  | (ssrc1       << 7)
                  |  ssrc0;
    return {word};
}

// Parses s_waitcnt terms like "vmcnt(0)" into the SI SIMM16 layout.
static uint32_t encode_waitcnt(const vector<string>& terms) {
    int64_t vm = 0xF, exp = 0x7, lgkm = 0x1F;   // max = don't wait
    if (terms.empty()) throw runtime_error("s_waitcnt expects at least one counter");

    // A single plain number is taken as the raw SIMM16.
    if (terms.size() == 1 && terms[0].find('(') == string::npos)
        return (uint32_t)parse_imm(terms[0], 0, 0xFFFF);

    for (string term : terms) {
        while (!term.empty() && (term.back() == ',' || term.back() == '&')) term.pop_back();
        if (term.empty() || term == "&") continue;

        size_t open  = term.find('(');
        size_t close = term.find(')');
        if (open == string::npos || close != term.size() - 1)
            throw runtime_error("bad s_waitcnt term: " + term);

        string  name  = term.substr(0, open);
        string  value = term.substr(open + 1, close - open - 1);
        if      (name == "vmcnt")   vm   = parse_imm(value, 0, 0xF);
        else if (name == "expcnt")  exp  = parse_imm(value, 0, 0x7);
        else if (name == "lgkmcnt") lgkm = parse_imm(value, 0, 0x1F);
        else throw runtime_error("unknown s_waitcnt counter: " + name);
    }
    return (uint32_t)(vm | (exp << 4) | (lgkm << 8));
}

vector<uint32_t> assemble_sopp(const Tokens& t) {
    if (!t.modifiers.empty() && t.mnemonic != "s_waitcnt")
        throw runtime_error(t.mnemonic + " takes no modifiers");

    const SoppInfo& info = SOPP_OPS.at(t.mnemonic);
    int64_t imm = 0;

    switch (info.form) {
    case SoppForm::NONE:
        if (!t.operands.empty())
            throw runtime_error(t.mnemonic + " takes no operands");
        break;
    case SoppForm::OPT_UIMM:
        if (t.operands.size() > 1)
            throw runtime_error(t.mnemonic + " takes at most 1 operand");
        if (t.operands.size() == 1) imm = parse_imm(t.operands[0], 0, info.max_imm);
        break;
    case SoppForm::UIMM:
        if (t.operands.size() != 1)
            throw runtime_error(t.mnemonic + " expects 1 operand");
        imm = parse_imm(t.operands[0], 0, info.max_imm);
        break;
    case SoppForm::BRANCH:
        // Offset in instructions (dwords); labels come with two-pass assembly.
        if (t.operands.size() != 1)
            throw runtime_error(t.mnemonic + " expects 1 operand: offset");
        imm = parse_imm(t.operands[0], -32768, 32767);
        break;
    case SoppForm::WAITCNT:
        imm = encode_waitcnt(t.operands);
        break;
    }

    uint32_t word = (SOPP_PREFIX << 23)
                  | (info.op     << 16)
                  | ((uint32_t)imm & 0xFFFF);
    return {word};
}

vector<uint32_t> assemble_sop2(const Tokens& t) {
    if (t.operands.size() != 3)
        throw runtime_error(t.mnemonic + " expects 3 operands: sdst, ssrc0, ssrc1");
    if (!t.modifiers.empty())
        throw runtime_error(t.mnemonic + " takes no modifiers");

    uint32_t op    = SOP2_OPS.at(t.mnemonic);
    uint32_t sdst  = encode_dst(t.operands[0]);
    uint32_t ssrc0 = encode_src(t.operands[1]);
    uint32_t ssrc1 = encode_src(t.operands[2]);

    uint32_t word = (SOP2_PREFIX << 27)
                  | (op          << 20)
                  | (sdst        << 14)
                  | (ssrc1       << 7)
                  |  ssrc0;
    return {word};
}

Assembled assemble_line(const string& raw) {
    string line = clean_line(raw);
    if (line.empty()) return {};
    Tokens t = tokenize(line);
    if (SOP2_OPS.count(t.mnemonic)) return {"SOP2", assemble_sop2(t)};
    if (SOPK_OPS.count(t.mnemonic)) return {"SOPK", assemble_sopk(t)};
    if (SOP1_OPS.count(t.mnemonic)) return {"SOP1", assemble_sop1(t)};
    if (SOPC_OPS.count(t.mnemonic)) return {"SOPC", assemble_sopc(t)};
    if (SOPP_OPS.count(t.mnemonic)) return {"SOPP", assemble_sopp(t)};
    throw runtime_error("unknown mnemonic: " + t.mnemonic);
}
