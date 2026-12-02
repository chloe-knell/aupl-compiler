#pragma once

#include <iostream>
#include <vector>

#define OPCODES(_, s) \
    _(NOP, s(1)) \
    \
    \
    \
    _(LOAD_CONST_1, s(1, 2, 1)) \
    _(LOAD_CONST_2, s(1, 2, 2)) \
    _(LOAD_CONST_4, s(1, 2, 4)) \
    _(LOAD_CONST_8, s(1, 2, 8)) \
    _(LOAD_CONST_16, s(1, 2, 16)) \
    _(LOAD_CONST_VAR, s(1, 2, 2)) \
	\
	_(LOAD_STRING, s(1, 2, 2)) \
	_(MAKE_SHARED_RAW, s(1, 2, 2)) \
	_(COPY, s(1, 2, 2, 2)) \
	_(COPY_STRING, s(1, 2, 2)) \
	_(TO_STRING, s(1, 2, 2, 1)) \
	_(CONVERT, s(1, 2, 2, 1, 1)) \
	\
	\
	\
	_(SET_DP_TO_FP, s(1)) \
	_(SET_AP_TO_FP, s(1)) \
	_(SET_BP_TO_FP, s(1)) \
	\
	_(SET_DP_TO_STATIC, s(1)) \
	_(SET_AP_TO_STATIC, s(1)) \
	_(SET_BP_TO_STATIC, s(1)) \
    \
	_(SET_DP_TO_D_PTR, s(1, 2)) \
	_(SET_DP_TO_A_PTR, s(1, 2)) \
	_(SET_DP_TO_B_PTR, s(1, 2)) \
    \
	_(SET_AP_TO_D_PTR, s(1, 2)) \
	_(SET_AP_TO_A_PTR, s(1, 2)) \
	_(SET_AP_TO_B_PTR, s(1, 2)) \
    \
	_(SET_BP_TO_D_PTR, s(1, 2)) \
	_(SET_BP_TO_A_PTR, s(1, 2)) \
	_(SET_BP_TO_B_PTR, s(1, 2)) \
    \
    _(PTR_A, s(1, 2, 2)) \
    _(PTR_B, s(1, 2, 2)) \
    \
    \
    \
    _(ADD_I8, s(1, 2, 2, 2)) \
    _(SUB_I8, s(1, 2, 2, 2)) \
    _(MUL_I8, s(1, 2, 2, 2)) \
    _(DIV_I8, s(1, 2, 2, 2)) \
    _(DIV_U8, s(1, 2, 2, 2)) \
    _(MOD_I8, s(1, 2, 2, 2)) \
    _(ADD_CONST_I8, s(1, 2, 2, 1)) \
    _(SUB_CONST_I8, s(1, 2, 2, 1)) \
    _(MUL_CONST_I8, s(1, 2, 2, 1)) \
    _(DIV_CONST_I8, s(1, 2, 2, 1)) \
    _(DIV_CONST_U8, s(1, 2, 2, 1)) \
    _(MOD_CONST_I8, s(1, 2, 2, 1)) \
    \
    _(ADD_I16, s(1, 2, 2, 2)) \
    _(SUB_I16, s(1, 2, 2, 2)) \
    _(MUL_I16, s(1, 2, 2, 2)) \
    _(DIV_I16, s(1, 2, 2, 2)) \
    _(DIV_U16, s(1, 2, 2, 2)) \
    _(MOD_I16, s(1, 2, 2, 2)) \
    _(ADD_CONST_I16, s(1, 2, 2, 2)) \
    _(SUB_CONST_I16, s(1, 2, 2, 2)) \
    _(MUL_CONST_I16, s(1, 2, 2, 2)) \
    _(DIV_CONST_I16, s(1, 2, 2, 2)) \
    _(DIV_CONST_U16, s(1, 2, 2, 2)) \
    _(MOD_CONST_I16, s(1, 2, 2, 2)) \
    \
    _(ADD_I32, s(1, 2, 2, 2)) \
    _(SUB_I32, s(1, 2, 2, 2)) \
    _(MUL_I32, s(1, 2, 2, 2)) \
    _(DIV_I32, s(1, 2, 2, 2)) \
    _(DIV_U32, s(1, 2, 2, 2)) \
    _(MOD_I32, s(1, 2, 2, 2)) \
    _(ADD_CONST_I32, s(1, 2, 2, 4)) \
    _(SUB_CONST_I32, s(1, 2, 2, 4)) \
    _(MUL_CONST_I32, s(1, 2, 2, 4)) \
    _(DIV_CONST_I32, s(1, 2, 2, 4)) \
    _(DIV_CONST_U32, s(1, 2, 2, 4)) \
    _(MOD_CONST_I32, s(1, 2, 2, 4)) \
    \
    _(ADD_I64, s(1, 2, 2, 2)) \
    _(SUB_I64, s(1, 2, 2, 2)) \
    _(MUL_I64, s(1, 2, 2, 2)) \
    _(DIV_I64, s(1, 2, 2, 2)) \
    _(DIV_U64, s(1, 2, 2, 2)) \
    _(MOD_I64, s(1, 2, 2, 2)) \
    _(ADD_CONST_I64, s(1, 2, 2, 8)) \
    _(SUB_CONST_I64, s(1, 2, 2, 8)) \
    _(MUL_CONST_I64, s(1, 2, 2, 8)) \
    _(DIV_CONST_I64, s(1, 2, 2, 8)) \
    _(DIV_CONST_U64, s(1, 2, 2, 8)) \
    _(MOD_CONST_I64, s(1, 2, 2, 8)) \
    \
    _(ADD_FLOAT, s(1, 2, 2, 2)) \
    _(SUB_FLOAT, s(1, 2, 2, 2)) \
    _(MUL_FLOAT, s(1, 2, 2, 2)) \
    _(DIV_FLOAT, s(1, 2, 2, 2)) \
    _(ADD_CONST_FLOAT, s(1, 2, 2, 4)) \
    _(SUB_CONST_FLOAT, s(1, 2, 2, 4)) \
    _(MUL_CONST_FLOAT, s(1, 2, 2, 4)) \
    _(DIV_CONST_FLOAT, s(1, 2, 2, 4)) \
    \
    _(ADD_DOUBLE, s(1, 2, 2, 2)) \
    _(SUB_DOUBLE, s(1, 2, 2, 2)) \
    _(MUL_DOUBLE, s(1, 2, 2, 2)) \
    _(DIV_DOUBLE, s(1, 2, 2, 2)) \
    _(ADD_CONST_DOUBLE, s(1, 2, 2, 8)) \
    _(SUB_CONST_DOUBLE, s(1, 2, 2, 8)) \
    _(MUL_CONST_DOUBLE, s(1, 2, 2, 8)) \
    _(DIV_CONST_DOUBLE, s(1, 2, 2, 8)) \
    \
    \
    \
    _(IF_EQ_I8, s(1, 2, 2, 4)) \
    _(IF_NEQ_I8, s(1, 2, 2, 4)) \
    _(IF_LT_I8, s(1, 2, 2, 4)) \
    _(IF_ELT_I8, s(1, 2, 2, 4)) \
    _(IF_EQ_CONST_I8, s(1, 2, 1, 4)) \
    _(IF_NEQ_CONST_I8, s(1, 2, 1, 4)) \
    _(IF_LT_CONST_I8, s(1, 2, 1, 4)) \
    _(IF_ELT_CONST_I8, s(1, 2, 1, 4)) \
    _(IF_GT_CONST_I8, s(1, 2, 1, 4)) \
    _(IF_EGT_CONST_I8, s(1, 2, 1, 4)) \
    \
    _(IF_EQ_I16, s(1, 2, 2, 4)) \
    _(IF_NEQ_I16, s(1, 2, 2, 4)) \
    _(IF_LT_I16, s(1, 2, 2, 4)) \
    _(IF_ELT_I16, s(1, 2, 2, 4)) \
    _(IF_EQ_CONST_I16, s(1, 2, 2, 4)) \
    _(IF_NEQ_CONST_I16, s(1, 2, 2, 4)) \
    _(IF_LT_CONST_I16, s(1, 2, 2, 4)) \
    _(IF_ELT_CONST_I16, s(1, 2, 2, 4)) \
    _(IF_GT_CONST_I16, s(1, 2, 2, 4)) \
    _(IF_EGT_CONST_I16, s(1, 2, 2, 4)) \
    \
    _(IF_EQ_I32, s(1, 2, 2, 4)) \
    _(IF_NEQ_I32, s(1, 2, 2, 4)) \
    _(IF_LT_I32, s(1, 2, 2, 4)) \
    _(IF_ELT_I32, s(1, 2, 2, 4)) \
    _(IF_EQ_CONST_I32, s(1, 2, 4, 4)) \
    _(IF_NEQ_CONST_I32, s(1, 2, 4, 4)) \
    _(IF_LT_CONST_I32, s(1, 2, 4, 4)) \
    _(IF_ELT_CONST_I32, s(1, 2, 4, 4)) \
    _(IF_GT_CONST_I32, s(1, 2, 4, 4)) \
    _(IF_EGT_CONST_I32, s(1, 2, 4, 4)) \
    \
    _(IF_EQ_I64, s(1, 2, 2, 4)) \
    _(IF_NEQ_I64, s(1, 2, 2, 4)) \
    _(IF_LT_I64, s(1, 2, 2, 4)) \
    _(IF_ELT_I64, s(1, 2, 2, 4)) \
    _(IF_EQ_CONST_I64, s(1, 2, 8, 4)) \
    _(IF_NEQ_CONST_I64, s(1, 2, 8, 4)) \
    _(IF_LT_CONST_I64, s(1, 2, 8, 4)) \
    _(IF_ELT_CONST_I64, s(1, 2, 8, 4)) \
    _(IF_GT_CONST_I64, s(1, 2, 8, 4)) \
    _(IF_EGT_CONST_I64, s(1, 2, 8, 4)) \
    \
    _(IF_LT_U8, s(1, 2, 2, 4)) \
    _(IF_ELT_U8, s(1, 2, 2, 4)) \
    _(IF_LT_CONST_U8, s(1, 2, 1, 4)) \
    _(IF_ELT_CONST_U8, s(1, 2, 1, 4)) \
    _(IF_GT_CONST_U8, s(1, 2, 1, 4)) \
    _(IF_EGT_CONST_U8, s(1, 2, 1, 4)) \
    \
    _(IF_LT_U16, s(1, 2, 2, 4)) \
    _(IF_ELT_U16, s(1, 2, 2, 4)) \
    _(IF_LT_CONST_U16, s(1, 2, 2, 4)) \
    _(IF_ELT_CONST_U16, s(1, 2, 2, 4)) \
    _(IF_GT_CONST_U16, s(1, 2, 2, 4)) \
    _(IF_EGT_CONST_U16, s(1, 2, 2, 4)) \
    \
    _(IF_LT_U32, s(1, 2, 2, 4)) \
    _(IF_ELT_U32, s(1, 2, 2, 4)) \
    _(IF_LT_CONST_U32, s(1, 2, 4, 4)) \
    _(IF_ELT_CONST_U32, s(1, 2, 4, 4)) \
    _(IF_GT_CONST_U32, s(1, 2, 4, 4)) \
    _(IF_EGT_CONST_U32, s(1, 2, 4, 4)) \
    \
    _(IF_LT_U64, s(1, 2, 2, 4)) \
    _(IF_ELT_U64, s(1, 2, 2, 4)) \
    _(IF_LT_CONST_U64, s(1, 2, 8, 4)) \
    _(IF_ELT_CONST_U64, s(1, 2, 8, 4)) \
    _(IF_GT_CONST_U64, s(1, 2, 8, 4)) \
    _(IF_EGT_CONST_U64, s(1, 2, 8, 4)) \
    \
    _(IF_EQ_FLOAT, s(1, 2, 2, 4)) \
    _(IF_NEQ_FLOAT, s(1, 2, 2, 4)) \
    _(IF_LT_FLOAT, s(1, 2, 2, 4)) \
    _(IF_ELT_FLOAT, s(1, 2, 2, 4)) \
    _(IF_EQ_CONST_FLOAT, s(1, 2, 4, 4)) \
    _(IF_NEQ_CONST_FLOAT, s(1, 2, 4, 4)) \
    _(IF_LT_CONST_FLOAT, s(1, 2, 4, 4)) \
    _(IF_ELT_CONST_FLOAT, s(1, 2, 4, 4)) \
    _(IF_GT_CONST_FLOAT, s(1, 2, 4, 4)) \
    _(IF_EGT_CONST_FLOAT, s(1, 2, 4, 4)) \
    \
    _(IF_EQ_DOUBLE, s(1, 2, 2, 4)) \
    _(IF_NEQ_DOUBLE, s(1, 2, 2, 4)) \
    _(IF_LT_DOUBLE, s(1, 2, 2, 4)) \
    _(IF_ELT_DOUBLE, s(1, 2, 2, 4)) \
    _(IF_EQ_CONST_DOUBLE, s(1, 2, 8, 4)) \
    _(IF_NEQ_CONST_DOUBLE, s(1, 2, 8, 4)) \
    _(IF_LT_CONST_DOUBLE, s(1, 2, 8, 4)) \
    _(IF_ELT_CONST_DOUBLE, s(1, 2, 8, 4)) \
    _(IF_GT_CONST_DOUBLE, s(1, 2, 8, 4)) \
    _(IF_EGT_CONST_DOUBLE, s(1, 2, 8, 4)) \
	\
    _(GOTO, s(1, 4)) \
    \
    \
    \
	_(ADD_SP, s(1, 2)) \
    _(CALL, s(1, 4, 2, 2)) \
    _(RET, s(1)) \
    _(STORE_RET, s(1, 2, 2)) \
    \
    _(CALL_NATIVE, s(1, 2, 2, 2, 2, 2)) \
    \
    \
    \
    _(ALT, s(1, 2, 2, 2)) \
    \
    _(DIRECT_THREADED, s(1)) \
    \
    \
    \
    _(ERR, s(1)) \
    _(HALT, s(1))


namespace vm {

    enum class BinType {
        INT8,
        UINT8,
        INT16,
        UINT16,
        INT32,
        UINT32,
        INT64,
        UINT64,
        FLOAT,
        DOUBLE
    };

    enum class BinOp {
        ADD,
        SUB,
        MUL,
        DIV,
        MOD,

        EQ,
        NEQ,
        GT,
        LT,
        GE,
        LE,

        AND,
        OR,

		NONE
    };
	
    enum class Instruction : uint8_t {
        #define ENUM_ENTRY(op, size) op,
        OPCODES(ENUM_ENTRY, _)
        #undef ENUM_ENTRY
    };

    static_assert(static_cast<uint8_t>(Instruction::HALT) <= 255);

    #define OPCODE_SIZE(op, size) v.push_back(std::vector<int>(size));
    #define OP_SIZE_LIST(...) {__VA_ARGS__}

    const std::vector<std::vector<int>> OP_SIZES = []{
        std::vector<std::vector<int>> v;
        OPCODES(OPCODE_SIZE, OP_SIZE_LIST)
        return v;
    }();

    #undef OPCODE_SIZE
    #undef OP_SIZE_LIST

    #define OPCODE_NAME(op, size) v.push_back(#op);

	const std::vector<std::string> OP_NAMES = []{
		std::vector<std::string> v;
		OPCODES(OPCODE_NAME, _)
		return v;
	}();

	#undef OPCODE_NAME

    inline Instruction get_binary_opcode(BinType type, BinOp op, bool is_const) {
        switch (type) {
            case BinType::INT8:
                switch (op) {
                    case BinOp::ADD: return is_const ? Instruction::ADD_CONST_I8 : Instruction::ADD_I8;
                    case BinOp::SUB: return is_const ? Instruction::SUB_CONST_I8 : Instruction::SUB_I8;
                    case BinOp::MUL: return is_const ? Instruction::MUL_CONST_I8 : Instruction::MUL_I8;
                    case BinOp::DIV: return is_const ? Instruction::DIV_CONST_I8 : Instruction::DIV_I8;
                    case BinOp::MOD: return is_const ? Instruction::MOD_CONST_I8 : Instruction::MOD_I8;
					case BinOp::EQ: return is_const ? Instruction::IF_EQ_CONST_I8 : Instruction::IF_EQ_I8;
					case BinOp::NEQ: return is_const ? Instruction::IF_NEQ_CONST_I8 : Instruction::IF_NEQ_I8;
					case BinOp::GT: return is_const ? Instruction::IF_GT_CONST_I8 : Instruction::ERR;
					case BinOp::LT: return is_const ? Instruction::IF_LT_CONST_I8 : Instruction::IF_LT_I8;
					case BinOp::GE: return is_const ? Instruction::IF_EGT_CONST_I8 : Instruction::ERR;
					case BinOp::LE: return is_const ? Instruction::IF_ELT_CONST_I8 : Instruction::IF_ELT_I8;
					default: return Instruction::ERR;
                }
            case BinType::UINT8:
                switch (op) {
                    case BinOp::DIV: return is_const ? Instruction::DIV_CONST_U8 : Instruction::DIV_U8;
					default: return Instruction::ERR;
                    // Add other ops as needed
                }
            case BinType::INT16:
                switch (op) {
                    case BinOp::ADD: return is_const ? Instruction::ADD_CONST_I16 : Instruction::ADD_I16;
                    case BinOp::SUB: return is_const ? Instruction::SUB_CONST_I16 : Instruction::SUB_I16;
                    case BinOp::MUL: return is_const ? Instruction::MUL_CONST_I16 : Instruction::MUL_I16;
                    case BinOp::DIV: return is_const ? Instruction::DIV_CONST_I16 : Instruction::DIV_I16;
                    case BinOp::MOD: return is_const ? Instruction::MOD_CONST_I16 : Instruction::MOD_I16;
					case BinOp::EQ: return is_const ? Instruction::IF_EQ_CONST_I16 : Instruction::IF_EQ_I16;
					case BinOp::NEQ: return is_const ? Instruction::IF_NEQ_CONST_I16 : Instruction::IF_NEQ_I16;
					case BinOp::GT: return is_const ? Instruction::IF_GT_CONST_I16 : Instruction::ERR;
					case BinOp::LT: return is_const ? Instruction::IF_LT_CONST_I16 : Instruction::IF_LT_I16;
					case BinOp::GE: return is_const ? Instruction::IF_EGT_CONST_I16 : Instruction::ERR;
					case BinOp::LE: return is_const ? Instruction::IF_ELT_CONST_I16 : Instruction::IF_ELT_I16;
					default: return Instruction::ERR;
                }
            case BinType::UINT16:
                switch (op) {
                    case BinOp::DIV: return is_const ? Instruction::DIV_CONST_U16 : Instruction::DIV_U16;
					default: return Instruction::ERR;
                    // Add other ops as needed
                }
            case BinType::INT32:
                switch (op) {
                    case BinOp::ADD: return is_const ? Instruction::ADD_CONST_I32 : Instruction::ADD_I32;
                    case BinOp::SUB: return is_const ? Instruction::SUB_CONST_I32 : Instruction::SUB_I32;
                    case BinOp::MUL: return is_const ? Instruction::MUL_CONST_I32 : Instruction::MUL_I32;
                    case BinOp::DIV: return is_const ? Instruction::DIV_CONST_I32 : Instruction::DIV_I32;
                    case BinOp::MOD: return is_const ? Instruction::MOD_CONST_I32 : Instruction::MOD_I32;
					case BinOp::EQ: return is_const ? Instruction::IF_EQ_CONST_I32 : Instruction::IF_EQ_I32;
					case BinOp::NEQ: return is_const ? Instruction::IF_NEQ_CONST_I32 : Instruction::IF_NEQ_I32;
					case BinOp::GT: return is_const ? Instruction::IF_GT_CONST_I32 : Instruction::ERR;
					case BinOp::LT: return is_const ? Instruction::IF_LT_CONST_I32 : Instruction::IF_LT_I32;
					case BinOp::GE: return is_const ? Instruction::IF_EGT_CONST_I32 : Instruction::ERR;
					case BinOp::LE: return is_const ? Instruction::IF_ELT_CONST_I32 : Instruction::IF_ELT_I32;
					default: return Instruction::ERR;
                }
            case BinType::UINT32:
                switch (op) {
                    case BinOp::DIV: return is_const ? Instruction::DIV_CONST_U32 : Instruction::DIV_U32;
					default: return Instruction::ERR;
                    // Add other ops as needed
                }
            case BinType::INT64:
                switch (op) {
                    case BinOp::ADD: return is_const ? Instruction::ADD_CONST_I64 : Instruction::ADD_I64;
                    case BinOp::SUB: return is_const ? Instruction::SUB_CONST_I64 : Instruction::SUB_I64;
                    case BinOp::MUL: return is_const ? Instruction::MUL_CONST_I64 : Instruction::MUL_I64;
                    case BinOp::DIV: return is_const ? Instruction::DIV_CONST_I64 : Instruction::DIV_I64;
                    case BinOp::MOD: return is_const ? Instruction::MOD_CONST_I64 : Instruction::MOD_I64;
					case BinOp::EQ: return is_const ? Instruction::IF_EQ_CONST_I64 : Instruction::IF_EQ_I64;
					case BinOp::NEQ: return is_const ? Instruction::IF_NEQ_CONST_I64 : Instruction::IF_NEQ_I64;
					case BinOp::GT: return is_const ? Instruction::IF_GT_CONST_I64 : Instruction::ERR;
					case BinOp::LT: return is_const ? Instruction::IF_LT_CONST_I64 : Instruction::IF_LT_I64;
					case BinOp::GE: return is_const ? Instruction::IF_EGT_CONST_I64 : Instruction::ERR;
					case BinOp::LE: return is_const ? Instruction::IF_ELT_CONST_I64 : Instruction::IF_ELT_I64;
					default: return Instruction::ERR;
                }
            case BinType::UINT64:
                switch (op) {
                    case BinOp::ADD: return is_const ? Instruction::ADD_CONST_I64 : Instruction::ADD_I64;
                    case BinOp::SUB: return is_const ? Instruction::SUB_CONST_I64 : Instruction::SUB_I64;
                    case BinOp::MUL: return is_const ? Instruction::MUL_CONST_I64 : Instruction::MUL_I64;
                    case BinOp::DIV: return is_const ? Instruction::DIV_CONST_U64 : Instruction::DIV_U64;
                    case BinOp::MOD: return is_const ? Instruction::MOD_CONST_I64 : Instruction::MOD_I64;
					case BinOp::EQ: return is_const ? Instruction::IF_EQ_CONST_I64 : Instruction::IF_EQ_I64;
					case BinOp::NEQ: return is_const ? Instruction::IF_NEQ_CONST_I64 : Instruction::IF_NEQ_I64;
					case BinOp::GT: return is_const ? Instruction::IF_GT_CONST_U64 : Instruction::ERR;
					case BinOp::LT: return is_const ? Instruction::IF_LT_CONST_U64 : Instruction::IF_LT_U64;
					case BinOp::GE: return is_const ? Instruction::IF_EGT_CONST_U64 : Instruction::ERR;
					case BinOp::LE: return is_const ? Instruction::IF_ELT_CONST_U64 : Instruction::IF_ELT_U64;
					default: return Instruction::ERR;
                    // Add other ops as needed
                }
            case BinType::FLOAT:
                switch (op) {
                    case BinOp::ADD: return is_const ? Instruction::ADD_CONST_FLOAT : Instruction::ADD_FLOAT;
                    case BinOp::SUB: return is_const ? Instruction::SUB_CONST_FLOAT : Instruction::SUB_FLOAT;
                    case BinOp::MUL: return is_const ? Instruction::MUL_CONST_FLOAT : Instruction::MUL_FLOAT;
                    case BinOp::DIV: return is_const ? Instruction::DIV_CONST_FLOAT : Instruction::DIV_FLOAT;
                    // No MOD for float
					case BinOp::EQ: return is_const ? Instruction::IF_EQ_CONST_FLOAT : Instruction::IF_EQ_FLOAT;
					case BinOp::NEQ: return is_const ? Instruction::IF_NEQ_CONST_FLOAT : Instruction::IF_NEQ_FLOAT;
					case BinOp::GT: return is_const ? Instruction::IF_GT_CONST_FLOAT : Instruction::ERR;
					case BinOp::LT: return is_const ? Instruction::IF_LT_CONST_FLOAT : Instruction::IF_LT_FLOAT;
					case BinOp::GE: return is_const ? Instruction::IF_EGT_CONST_FLOAT : Instruction::ERR;
					case BinOp::LE: return is_const ? Instruction::IF_ELT_CONST_FLOAT : Instruction::IF_ELT_FLOAT;
					default: return Instruction::ERR;
                }
            case BinType::DOUBLE:
                switch (op) {
                    case BinOp::ADD: return is_const ? Instruction::ADD_CONST_DOUBLE : Instruction::ADD_DOUBLE;
                    case BinOp::SUB: return is_const ? Instruction::SUB_CONST_DOUBLE : Instruction::SUB_DOUBLE;
                    case BinOp::MUL: return is_const ? Instruction::MUL_CONST_DOUBLE : Instruction::MUL_DOUBLE;
                    case BinOp::DIV: return is_const ? Instruction::DIV_CONST_DOUBLE : Instruction::DIV_DOUBLE;
                    // No MOD for double
					case BinOp::EQ: return is_const ? Instruction::IF_EQ_CONST_DOUBLE : Instruction::IF_EQ_DOUBLE;
					case BinOp::NEQ: return is_const ? Instruction::IF_NEQ_CONST_DOUBLE : Instruction::IF_NEQ_DOUBLE;
					case BinOp::GT: return is_const ? Instruction::IF_GT_CONST_DOUBLE : Instruction::ERR;
					case BinOp::LT: return is_const ? Instruction::IF_LT_CONST_DOUBLE : Instruction::IF_LT_DOUBLE;
					case BinOp::GE: return is_const ? Instruction::IF_EGT_CONST_DOUBLE : Instruction::ERR;
					case BinOp::LE: return is_const ? Instruction::IF_ELT_CONST_DOUBLE : Instruction::IF_ELT_DOUBLE;
					default: return Instruction::ERR;
                }
			default: return Instruction::ERR;
        }
		std::cerr << "Error: unexpected BinOp case!" << std::endl;
		exit(1);
        return Instruction::ERR;
    }
} // namespace vm

