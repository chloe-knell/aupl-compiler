#include "value.hpp"
#include "instructions.hpp"
#include "vec2.hpp"
#include "vm.hpp"
#include "string.hpp"
#include "shared.hpp"
#include <cstring>

namespace vm {
    void run_vm(vm::VirtualMachine& vm) {
        constexpr size_t STACK_SIZE = 1 << 20;
        constexpr size_t STATIC_MEMORY_SIZE = 1 << 16;

        Instruction* code = vm.code;
        Instruction* ip = code + vm.main_start;

        Value* static_memory = new vm::Value[STATIC_MEMORY_SIZE]();
        Value* const_memory = vm.const_memory;
        
        Value* stack = new Value[STACK_SIZE];
        Value* sp = stack;
        Value* fp = sp;

        Value* dp = fp;
        Value* ap = fp;
        Value* bp = fp;

        //#define OP_PREFIX(name) &&OP_##name
        //#define DECL_OP(name) [static_cast<uint8_t>(Instruction::name)] = OP_PREFIX(name)

        static void* dispatch_table[256] = {
            #define DISPATCH_ENTRY(op, size) &&OP_##op,
            OPCODES(DISPATCH_ENTRY, _)
            #undef DISPATCH_ENTRY
        };

        #define DISPATCH() \
			/*std::cout << size_t(ip - code) << std::endl;*/ \
			goto *dispatch_table[static_cast<uint8_t>(*(ip++))]

        DISPATCH();

        #define STACK_REF(TYPE, ptr) (*reinterpret_cast<TYPE*>(ptr))
        
        #define FETCH(TYPE) (*reinterpret_cast<TYPE*>((ip += sizeof(TYPE)) - sizeof(TYPE)))
        #define FETCH_ONLY(TYPE) (*reinterpret_cast<TYPE*>(ip))

        #define ADVANCE() DISPATCH()
        #define ERROR() goto OP_ERR

        OP_NOP: ADVANCE();

		#define LOAD_CONST(TYPE)																\
			do {																				\
				struct [[gnu::packed]] LoadStruct {												\
					uint16_t dest_addr;															\
					TYPE value;																	\
				};																				\
				LoadStruct& load = FETCH(LoadStruct);                                   		\
				TYPE& v = STACK_REF(TYPE, dp + load.dest_addr);									\
				v = load.value;																	\
				/*std::cout << "load: " << (int)load.dest_addr << " <- " << (uint64_t)v << std::endl;*/		\
			} while(0);

        
        OP_LOAD_CONST_1: LOAD_CONST(uint8_t); ADVANCE();
        OP_LOAD_CONST_2: LOAD_CONST(uint16_t); ADVANCE();
        OP_LOAD_CONST_4: LOAD_CONST(uint32_t); ADVANCE();
        OP_LOAD_CONST_8: LOAD_CONST(uint64_t); ADVANCE();

        OP_LOAD_CONST_16: {
            uint16_t& offset = FETCH(uint16_t);
            Value16& v = STACK_REF(Value16, dp + offset);
			Value16& v2 = FETCH(Value16);
			v.v8[0] = v2.v8[0];
			v.v8[1] = v2.v8[1];
            //std::cout << "load: " << (int)offset << " <- Value16" << std::endl;
            ADVANCE();
        }

        OP_LOAD_CONST_VAR: {
			std::cerr << "unimplemented!" << std::endl;
            ERROR();
        }

        OP_LOAD_STRING: {
			uint16_t& offset = FETCH(uint16_t);
			uint16_t& string_pos = FETCH(uint16_t);
			
			const char* c = reinterpret_cast<char*>(&const_memory[string_pos]);
			// String is a value type: construct it in place
			new (dp + offset) auplib::String(c);
			
			ADVANCE();
        }

		OP_MAKE_SHARED_RAW: {
			uint16_t& shared_pos = FETCH(uint16_t);
			uint16_t& size = FETCH(uint16_t);
			
			void* shared_addr = static_cast<void*>(ap + shared_pos);
			vm::Value* mem = new vm::Value[size](); // members start zeroed
			
			new (shared_addr) auplib::Shared<vm::Value>(mem);

			//std::cout << "shared obj: " << ((Shared<vm::Value>*)shared_addr)->obj << std::endl;
			//std::cout << "shared data: " << ((Shared<vm::Value>*)shared_addr)->data << std::endl;
			
			ADVANCE();
		}
		
		// dp + dest <- ap + src, size bytes
		OP_COPY: {
			uint16_t dest = FETCH(uint16_t);
			uint16_t src = FETCH(uint16_t);
			uint16_t size = FETCH(uint16_t);
			std::memmove(dp + dest, ap + src, size);
			ADVANCE();
		}

		// dp + dest <- copy of the String at ap + src (Strings can not be copied bytewise)
		OP_COPY_STRING: {
			uint16_t dest = FETCH(uint16_t);
			uint16_t src = FETCH(uint16_t);
			new (dp + dest) auplib::String(STACK_REF(auplib::String, ap + src));
			ADVANCE();
		}

		// dp + dest <- String of the primitive (BinType) at ap + src
		OP_TO_STRING: {
			uint16_t dest = FETCH(uint16_t);
			uint16_t src = FETCH(uint16_t);
			BinType type = static_cast<BinType>(FETCH(uint8_t));

			Value* s = ap + src;
			void* d = dp + dest;

			switch (type) {
				case BinType::INT8:   new (d) auplib::String(static_cast<int>(STACK_REF(int8_t, s))); break;
				case BinType::UINT8:  new (d) auplib::String(static_cast<unsigned>(STACK_REF(uint8_t, s))); break;
				case BinType::INT16:  new (d) auplib::String(STACK_REF(int16_t, s)); break;
				case BinType::UINT16: new (d) auplib::String(STACK_REF(uint16_t, s)); break;
				case BinType::INT32:  new (d) auplib::String(STACK_REF(int32_t, s)); break;
				case BinType::UINT32: new (d) auplib::String(STACK_REF(uint32_t, s)); break;
				case BinType::INT64:  new (d) auplib::String(STACK_REF(int64_t, s)); break;
				case BinType::UINT64: new (d) auplib::String(STACK_REF(uint64_t, s)); break;
				case BinType::FLOAT:  new (d) auplib::String(STACK_REF(float, s)); break;
				case BinType::DOUBLE: new (d) auplib::String(STACK_REF(double, s)); break;
			}

			ADVANCE();
		}

		// dp + dest <- ap + src, converting between primitive types (BinType)
		OP_CONVERT: {
			uint16_t dest = FETCH(uint16_t);
			uint16_t src = FETCH(uint16_t);
			BinType from = static_cast<BinType>(FETCH(uint8_t));
			BinType to = static_cast<BinType>(FETCH(uint8_t));

			Value* s = ap + src;
			Value* d = dp + dest;

			auto convert = [&](auto value) {
				switch (to) {
					case BinType::INT8:   STACK_REF(int8_t, d)   = static_cast<int8_t>(value); break;
					case BinType::UINT8:  STACK_REF(uint8_t, d)  = static_cast<uint8_t>(value); break;
					case BinType::INT16:  STACK_REF(int16_t, d)  = static_cast<int16_t>(value); break;
					case BinType::UINT16: STACK_REF(uint16_t, d) = static_cast<uint16_t>(value); break;
					case BinType::INT32:  STACK_REF(int32_t, d)  = static_cast<int32_t>(value); break;
					case BinType::UINT32: STACK_REF(uint32_t, d) = static_cast<uint32_t>(value); break;
					case BinType::INT64:  STACK_REF(int64_t, d)  = static_cast<int64_t>(value); break;
					case BinType::UINT64: STACK_REF(uint64_t, d) = static_cast<uint64_t>(value); break;
					case BinType::FLOAT:  STACK_REF(float, d)    = static_cast<float>(value); break;
					case BinType::DOUBLE: STACK_REF(double, d)   = static_cast<double>(value); break;
				}
			};

			switch (from) {
				case BinType::INT8:   convert(STACK_REF(int8_t, s)); break;
				case BinType::UINT8:  convert(STACK_REF(uint8_t, s)); break;
				case BinType::INT16:  convert(STACK_REF(int16_t, s)); break;
				case BinType::UINT16: convert(STACK_REF(uint16_t, s)); break;
				case BinType::INT32:  convert(STACK_REF(int32_t, s)); break;
				case BinType::UINT32: convert(STACK_REF(uint32_t, s)); break;
				case BinType::INT64:  convert(STACK_REF(int64_t, s)); break;
				case BinType::UINT64: convert(STACK_REF(uint64_t, s)); break;
				case BinType::FLOAT:  convert(STACK_REF(float, s)); break;
				case BinType::DOUBLE: convert(STACK_REF(double, s)); break;
			}

			ADVANCE();
		}

		OP_SET_DP_TO_FP:  do {
			dp = fp;
			//std::cout << "dp: " << dp << std::endl;
			ADVANCE();
		} while (0);

		OP_SET_AP_TO_FP:  do {
			ap = fp;
			//std::cout << "ap: " << ap << std::endl;
			ADVANCE();
		} while (0);

		OP_SET_BP_TO_FP:  do {
			bp = fp;
			ADVANCE();
		} while (0);

		
		OP_SET_DP_TO_STATIC: do {
			dp = static_memory;
			ADVANCE();
		} while (0);

		OP_SET_AP_TO_STATIC: do {
			ap = static_memory;
			ADVANCE();
		} while (0);

		OP_SET_BP_TO_STATIC: do {
			bp = static_memory;
			ADVANCE();
		} while (0);

		
		// xP <- object pointer stored in the Shared<T> slot at yP + offset
		#define SET_PTR_TO_PTR(m_dst, m_src)										\
			do {																\
				m_dst = STACK_REF(vm::Value*, m_src + FETCH(uint16_t));			\
				ADVANCE();														\
			} while(0)

		OP_SET_DP_TO_D_PTR: SET_PTR_TO_PTR(dp, dp);
		OP_SET_DP_TO_A_PTR: SET_PTR_TO_PTR(dp, ap);
		OP_SET_DP_TO_B_PTR: SET_PTR_TO_PTR(dp, bp);

		OP_SET_AP_TO_D_PTR: SET_PTR_TO_PTR(ap, dp);
		OP_SET_AP_TO_A_PTR: SET_PTR_TO_PTR(ap, ap);
		OP_SET_AP_TO_B_PTR: SET_PTR_TO_PTR(ap, bp);

		OP_SET_BP_TO_D_PTR: SET_PTR_TO_PTR(bp, dp);
		OP_SET_BP_TO_A_PTR: SET_PTR_TO_PTR(bp, ap);
		OP_SET_BP_TO_B_PTR: SET_PTR_TO_PTR(bp, bp);

		#undef SET_PTR_TO_PTR

		OP_PTR_A: ERROR();
		OP_PTR_B: ERROR();



        #define BINARY_OP(TYPE, OP)                                             \
            do {                                                                \
			struct [[gnu::packed]] OperandsStruct {												\
				uint16_t dest_addr;												\
				uint16_t a_addr;												\
				uint16_t b_addr;												\
			};																	\
            auto operands = FETCH(OperandsStruct);								\
			TYPE& dest = STACK_REF(TYPE, dp + operands.dest_addr);              \
            const TYPE& operand_a = STACK_REF(TYPE, ap + operands.a_addr);      \
            const TYPE& operand_b = STACK_REF(TYPE, bp + operands.b_addr);      \
            dest = operand_a OP operand_b;                                      \
            } while (0);
		
		#define BINARY_CONST_OP(TYPE, OP)                                       \
            do {                                                                \
			struct [[gnu::packed]] OperandsStruct {												\
				uint16_t dest_addr;												\
				uint16_t a_addr;												\
				TYPE b;															\
			};																	\
			static_assert(sizeof(OperandsStruct) == sizeof(uint16_t) + sizeof(uint16_t) + sizeof(TYPE)); \
            auto operands = FETCH(OperandsStruct);								\
			TYPE& dest = STACK_REF(TYPE, dp + operands.dest_addr);              \
            const TYPE& operand_a = STACK_REF(TYPE, ap + operands.a_addr);      \
            dest = operand_a OP operands.b;                                     \
			} while (0);

        OP_ADD_I8: BINARY_OP(int8_t, +); ADVANCE();
        OP_SUB_I8: BINARY_OP(int8_t, -); ADVANCE();
        OP_MUL_I8: BINARY_OP(int8_t, *); ADVANCE();
        OP_DIV_I8: BINARY_OP(int8_t, /); ADVANCE();
        OP_DIV_U8: BINARY_OP(uint8_t, /); ADVANCE();
        OP_MOD_I8: BINARY_OP(int8_t, %); ADVANCE();
        OP_ADD_CONST_I8: BINARY_CONST_OP(int8_t, +); ADVANCE();
        OP_SUB_CONST_I8: BINARY_CONST_OP(int8_t, -); ADVANCE();
        OP_MUL_CONST_I8: BINARY_CONST_OP(int8_t, *); ADVANCE();
        OP_DIV_CONST_I8: BINARY_CONST_OP(int8_t, /); ADVANCE();
        OP_DIV_CONST_U8: BINARY_CONST_OP(uint8_t, /); ADVANCE();
        OP_MOD_CONST_I8: BINARY_CONST_OP(int8_t, %); ADVANCE();

        OP_ADD_I16: BINARY_OP(int16_t, +); ADVANCE();
        OP_SUB_I16: BINARY_OP(int16_t, -); ADVANCE();
        OP_MUL_I16: BINARY_OP(int16_t, *); ADVANCE();
        OP_DIV_I16: BINARY_OP(int16_t, /); ADVANCE();
        OP_DIV_U16: BINARY_OP(uint16_t, /); ADVANCE();
        OP_MOD_I16: BINARY_OP(int16_t, %); ADVANCE();
        OP_ADD_CONST_I16: BINARY_CONST_OP(int16_t, +); ADVANCE();
        OP_SUB_CONST_I16: BINARY_CONST_OP(int16_t, -); ADVANCE();
        OP_MUL_CONST_I16: BINARY_CONST_OP(int16_t, *); ADVANCE();
        OP_DIV_CONST_I16: BINARY_CONST_OP(int16_t, /); ADVANCE();
        OP_DIV_CONST_U16: BINARY_CONST_OP(uint16_t, /); ADVANCE();
        OP_MOD_CONST_I16: BINARY_CONST_OP(int16_t, %); ADVANCE();

        OP_ADD_I32: BINARY_OP(int32_t, +); ADVANCE();
        OP_SUB_I32: BINARY_OP(int32_t, -); ADVANCE();
        OP_MUL_I32: BINARY_OP(int32_t, *); ADVANCE();
        OP_DIV_I32: BINARY_OP(int32_t, /); ADVANCE();
        OP_DIV_U32: BINARY_OP(uint32_t, /); ADVANCE();
        OP_MOD_I32: BINARY_OP(int32_t, %); ADVANCE();
        OP_ADD_CONST_I32: BINARY_CONST_OP(int32_t, +); ADVANCE();
        OP_SUB_CONST_I32: BINARY_CONST_OP(int32_t, -); ADVANCE();
        OP_MUL_CONST_I32: BINARY_CONST_OP(int32_t, *); ADVANCE();
        OP_DIV_CONST_I32: BINARY_CONST_OP(int32_t, /); ADVANCE();
        OP_DIV_CONST_U32: BINARY_CONST_OP(uint32_t, /); ADVANCE();
        OP_MOD_CONST_I32: BINARY_CONST_OP(int32_t, %); ADVANCE();

        OP_ADD_I64: {
			BINARY_OP(int64_t, +);
			ADVANCE();
		}
        OP_SUB_I64: BINARY_OP(int64_t, -); ADVANCE();
        OP_MUL_I64: BINARY_OP(int64_t, *); ADVANCE();
        OP_DIV_I64: BINARY_OP(int64_t, /); ADVANCE();
        OP_DIV_U64: BINARY_OP(uint64_t, /); ADVANCE();
        OP_MOD_I64: BINARY_OP(int64_t, %); ADVANCE();
        OP_ADD_CONST_I64: {
			// std::cout << "add const at: " << std::hex << size_t(ip - code) << std::endl;
			BINARY_CONST_OP(uint64_t, +);
			// std::cout << "added const at: " << std::hex << size_t(ip - code) << std::endl;
			ADVANCE();
		}
        OP_SUB_CONST_I64: BINARY_CONST_OP(int64_t, -); ADVANCE();
        OP_MUL_CONST_I64: BINARY_CONST_OP(int64_t, *); ADVANCE();
        OP_DIV_CONST_I64: BINARY_CONST_OP(int64_t, /); ADVANCE();
        OP_DIV_CONST_U64: BINARY_CONST_OP(uint64_t, /); ADVANCE();
        OP_MOD_CONST_I64: BINARY_CONST_OP(int64_t, %); ADVANCE();

        OP_ADD_FLOAT: BINARY_OP(float, +); ADVANCE();
        OP_SUB_FLOAT: BINARY_OP(float, -); ADVANCE();
        OP_MUL_FLOAT: BINARY_OP(float, *); ADVANCE();
        OP_DIV_FLOAT: BINARY_OP(float, /); ADVANCE();
        OP_ADD_CONST_FLOAT: BINARY_CONST_OP(float, +); ADVANCE();
        OP_SUB_CONST_FLOAT: BINARY_CONST_OP(float, -); ADVANCE();
        OP_MUL_CONST_FLOAT: BINARY_CONST_OP(float, *); ADVANCE();
        OP_DIV_CONST_FLOAT: BINARY_CONST_OP(float, /); ADVANCE();

        OP_ADD_DOUBLE: BINARY_OP(double, +); ADVANCE();
        OP_SUB_DOUBLE: BINARY_OP(double, -); ADVANCE();
        OP_MUL_DOUBLE: BINARY_OP(double, *); ADVANCE();
        OP_DIV_DOUBLE: BINARY_OP(double, /); ADVANCE();
        OP_ADD_CONST_DOUBLE: BINARY_CONST_OP(double, +); ADVANCE();
        OP_SUB_CONST_DOUBLE: BINARY_CONST_OP(double, -); ADVANCE();
        OP_MUL_CONST_DOUBLE: BINARY_CONST_OP(double, *); ADVANCE();
        OP_DIV_CONST_DOUBLE: BINARY_CONST_OP(double, /); ADVANCE();



        #define COMPARE_OP(TYPE, OP)                                            \
            do {                                                                \
			struct [[gnu::packed]] OperandsStruct {								\
				uint16_t a_addr;												\
				uint16_t b_addr;												\
				uint32_t jump_addr;												\
			};																	\
            const auto& operands = FETCH(OperandsStruct);						\
            const TYPE& operand_a = STACK_REF(TYPE, ap + operands.a_addr);      \
            const TYPE& operand_b = STACK_REF(TYPE, bp + operands.b_addr);      \
            if (operand_a OP operand_b) ip = code + operands.jump_addr;			\
			/* conditional jumps always reset the pointer registers */			\
			dp = fp; ap = fp; bp = fp;											\
            } while (0);

        #define COMPARE_CONST_OP(TYPE, OP)                                      \
            do {                                                                \
			struct [[gnu::packed]] OperandsStruct {								\
				uint16_t a_addr;												\
				TYPE b;															\
				uint32_t jump_addr;												\
			};																	\
			const auto& operands = FETCH(OperandsStruct);						\
            const TYPE& operand_a = STACK_REF(TYPE, ap + operands.a_addr);		\
            if (operand_a OP operands.b) {										\
				ip = code + operands.jump_addr;									\
			}																	\
			/* conditional jumps always reset the pointer registers */			\
			dp = fp; ap = fp; bp = fp;											\
		} while (0);



        OP_IF_EQ_I8: COMPARE_OP(int8_t, ==); ADVANCE();
        OP_IF_NEQ_I8: COMPARE_OP(int8_t, !=); ADVANCE();
        OP_IF_LT_I8: COMPARE_OP(int8_t, <); ADVANCE();
        OP_IF_ELT_I8: COMPARE_OP(int8_t, <=); ADVANCE();
        OP_IF_EQ_CONST_I8: COMPARE_CONST_OP(int8_t, ==); ADVANCE();
        OP_IF_NEQ_CONST_I8: COMPARE_CONST_OP(int8_t, !=); ADVANCE();
        OP_IF_LT_CONST_I8: COMPARE_CONST_OP(int8_t, <); ADVANCE();
        OP_IF_ELT_CONST_I8: COMPARE_CONST_OP(int8_t, <=); ADVANCE();
        OP_IF_GT_CONST_I8: COMPARE_CONST_OP(int8_t, >); ADVANCE();
        OP_IF_EGT_CONST_I8: COMPARE_CONST_OP(int8_t, >=); ADVANCE();

        OP_IF_EQ_I16: COMPARE_OP(int16_t, ==); ADVANCE();
        OP_IF_NEQ_I16: COMPARE_OP(int16_t, !=); ADVANCE();
        OP_IF_LT_I16: COMPARE_OP(int16_t, <); ADVANCE();
        OP_IF_ELT_I16: COMPARE_OP(int16_t, <=); ADVANCE();
        OP_IF_EQ_CONST_I16: COMPARE_CONST_OP(int16_t, ==); ADVANCE();
        OP_IF_NEQ_CONST_I16: COMPARE_CONST_OP(int16_t, !=); ADVANCE();
        OP_IF_LT_CONST_I16: COMPARE_CONST_OP(int16_t, <); ADVANCE();
        OP_IF_ELT_CONST_I16: COMPARE_CONST_OP(int16_t, <=); ADVANCE();
        OP_IF_GT_CONST_I16: COMPARE_CONST_OP(int16_t, >); ADVANCE();
        OP_IF_EGT_CONST_I16: COMPARE_CONST_OP(int16_t, >=); ADVANCE();

        OP_IF_EQ_I32: COMPARE_OP(int32_t, ==); ADVANCE();
        OP_IF_NEQ_I32: COMPARE_OP(int32_t, !=); ADVANCE();
        OP_IF_LT_I32: COMPARE_OP(int32_t, <); ADVANCE();
        OP_IF_ELT_I32: COMPARE_OP(int32_t, <=); ADVANCE();
        OP_IF_EQ_CONST_I32: COMPARE_CONST_OP(int32_t, ==); ADVANCE();
        OP_IF_NEQ_CONST_I32: COMPARE_CONST_OP(int32_t, !=); ADVANCE();
        OP_IF_LT_CONST_I32: COMPARE_CONST_OP(int32_t, <); ADVANCE();
        OP_IF_ELT_CONST_I32: COMPARE_CONST_OP(int32_t, <=); ADVANCE();
        OP_IF_GT_CONST_I32: COMPARE_CONST_OP(int32_t, >); ADVANCE();
        OP_IF_EGT_CONST_I32: COMPARE_CONST_OP(int32_t, >=); ADVANCE();

        OP_IF_EQ_I64: COMPARE_OP(int64_t, ==); ADVANCE();
        OP_IF_NEQ_I64: COMPARE_OP(int64_t, !=); ADVANCE();
        OP_IF_LT_I64: COMPARE_OP(int64_t, <); ADVANCE();
        OP_IF_ELT_I64: COMPARE_OP(int64_t, <=); ADVANCE();
        OP_IF_EQ_CONST_I64: COMPARE_CONST_OP(int64_t, ==); ADVANCE();
        OP_IF_NEQ_CONST_I64: COMPARE_CONST_OP(int64_t, !=); ADVANCE();
        OP_IF_LT_CONST_I64: COMPARE_CONST_OP(int64_t, <); ADVANCE();
        OP_IF_ELT_CONST_I64: COMPARE_CONST_OP(int64_t, <=); ADVANCE();
        OP_IF_GT_CONST_I64: COMPARE_CONST_OP(int64_t, >); ADVANCE();
        OP_IF_EGT_CONST_I64: COMPARE_CONST_OP(int64_t, >=); ADVANCE();

        OP_IF_LT_U8: COMPARE_OP(uint8_t, <); ADVANCE();
        OP_IF_ELT_U8: COMPARE_OP(uint8_t, <=); ADVANCE();
        OP_IF_LT_CONST_U8: COMPARE_CONST_OP(uint8_t, <); ADVANCE();
        OP_IF_ELT_CONST_U8: COMPARE_CONST_OP(uint8_t, <=); ADVANCE();
        OP_IF_GT_CONST_U8: COMPARE_CONST_OP(uint8_t, >); ADVANCE();
        OP_IF_EGT_CONST_U8: COMPARE_CONST_OP(uint8_t, >=); ADVANCE();

        OP_IF_LT_U16: COMPARE_OP(uint16_t, <); ADVANCE();
        OP_IF_ELT_U16: COMPARE_OP(uint16_t, <=); ADVANCE();
        OP_IF_LT_CONST_U16: COMPARE_CONST_OP(uint16_t, <); ADVANCE();
        OP_IF_ELT_CONST_U16: COMPARE_CONST_OP(uint16_t, <=); ADVANCE();
        OP_IF_GT_CONST_U16: COMPARE_CONST_OP(uint16_t, >); ADVANCE();
        OP_IF_EGT_CONST_U16: COMPARE_CONST_OP(uint16_t, >=); ADVANCE();

        OP_IF_LT_U32: COMPARE_OP(uint32_t, <); ADVANCE();
        OP_IF_ELT_U32: COMPARE_OP(uint32_t, <=); ADVANCE();
        OP_IF_LT_CONST_U32: COMPARE_CONST_OP(uint32_t, <); ADVANCE();
        OP_IF_ELT_CONST_U32: COMPARE_CONST_OP(uint32_t, <=); ADVANCE();
        OP_IF_GT_CONST_U32: COMPARE_CONST_OP(uint32_t, >); ADVANCE();
        OP_IF_EGT_CONST_U32: COMPARE_CONST_OP(uint32_t, >=); ADVANCE();

        OP_IF_LT_U64: COMPARE_OP(uint64_t, <); ADVANCE();
        OP_IF_ELT_U64: COMPARE_OP(uint64_t, <=); ADVANCE();
        OP_IF_LT_CONST_U64: COMPARE_CONST_OP(uint64_t, <); ADVANCE();
        OP_IF_ELT_CONST_U64: COMPARE_CONST_OP(uint64_t, <=); ADVANCE();
        OP_IF_GT_CONST_U64: COMPARE_CONST_OP(uint64_t, >); ADVANCE();
        OP_IF_EGT_CONST_U64: COMPARE_CONST_OP(uint64_t, >=); ADVANCE();

        OP_IF_EQ_FLOAT: COMPARE_OP(float, ==); ADVANCE();
        OP_IF_NEQ_FLOAT: COMPARE_OP(float, !=); ADVANCE();
        OP_IF_LT_FLOAT: COMPARE_OP(float, <); ADVANCE();
        OP_IF_ELT_FLOAT: COMPARE_OP(float, <=); ADVANCE();
        OP_IF_EQ_CONST_FLOAT: COMPARE_CONST_OP(float, ==); ADVANCE();
        OP_IF_NEQ_CONST_FLOAT: COMPARE_CONST_OP(float, !=); ADVANCE();
        OP_IF_LT_CONST_FLOAT: COMPARE_CONST_OP(float, <); ADVANCE();
        OP_IF_ELT_CONST_FLOAT: COMPARE_CONST_OP(float, <=); ADVANCE();
        OP_IF_GT_CONST_FLOAT: COMPARE_CONST_OP(float, >); ADVANCE();
        OP_IF_EGT_CONST_FLOAT: COMPARE_CONST_OP(float, >=); ADVANCE();

        OP_IF_EQ_DOUBLE: COMPARE_OP(double, ==); ADVANCE();
        OP_IF_NEQ_DOUBLE: COMPARE_OP(double, !=); ADVANCE();
        OP_IF_LT_DOUBLE: COMPARE_OP(double, <); ADVANCE();
        OP_IF_ELT_DOUBLE: COMPARE_OP(double, <=); ADVANCE();
        OP_IF_EQ_CONST_DOUBLE: COMPARE_CONST_OP(double, ==); ADVANCE();
        OP_IF_NEQ_CONST_DOUBLE: COMPARE_CONST_OP(double, !=); ADVANCE();
        OP_IF_LT_CONST_DOUBLE: COMPARE_CONST_OP(double, <); ADVANCE();
        OP_IF_ELT_CONST_DOUBLE: COMPARE_CONST_OP(double, <=); ADVANCE();
        OP_IF_GT_CONST_DOUBLE: COMPARE_CONST_OP(double, >); ADVANCE();
        OP_IF_EGT_CONST_DOUBLE: COMPARE_CONST_OP(double, >=); ADVANCE();

        OP_GOTO:
		do {
			auto jump_addr = FETCH(uint32_t);
            ip = code + jump_addr;
			//std::cout << "jump at: " << (int)(ip - code) << std::endl;
        } while(0); ADVANCE();



        OP_ADD_SP: {
			sp += FETCH(int16_t);
			ADVANCE();
		}
		
		OP_CALL: {
			
			//std::cout << "call: " << std::hex << STACK_REF(uint64_t, dp + 0x68) << std::endl;

			Instruction* func_addr = code + FETCH(uint32_t);
			Value* args = ap + FETCH(uint16_t);
			Value* ret = dp + FETCH(uint16_t);

            Instruction*& return_address = STACK_REF(Instruction*, sp);
            return_address = ip;

			//std::cout << "ret address: " << std::hex << size_t(return_address - code) << std::endl;
			
			sp += sizeof(return_address);

            Value*& last_frame = STACK_REF(Value*, sp);
            last_frame = fp;

			sp += sizeof(last_frame);

            STACK_REF(Value*, sp) = args;
			sp += sizeof(args);

            STACK_REF(Value*, sp) = ret;
			sp += sizeof(ret);
            
			ip = func_addr;
            fp = sp;

			dp = fp;
			ap = fp;
			bp = fp;
			
			//std::cout << "call: " << std::hex << STACK_REF(uint64_t, dp + 0x0) << std::endl;

            ADVANCE();
        }

        OP_RET: {
			// drop the callee's locals; the frame header sits right below fp
			sp = fp;

			sp -= sizeof(Value*);
			//Value*& args = STACK_REF(Value*, sp);

			sp -= sizeof(Value*);
			//Value*& ret = STACK_REF(Value*, sp);

			sp -= sizeof(Value*);

            Value*& last_frame = STACK_REF(Value*, sp);
            fp = last_frame;

			sp -= sizeof(Instruction*);

            Instruction*& return_address = STACK_REF(Instruction*, sp);
            ip = return_address;

			dp = fp;
			ap = fp;
			bp = fp;

			// std::cout << "ret to: " << std::hex << size_t(ip - code) << std::endl;

			ADVANCE();
        }

        // *ret <- ap + src, size bytes; ret is the pointer CALL stored right below fp
        OP_STORE_RET: {
			uint16_t src = FETCH(uint16_t);
			uint16_t size = FETCH(uint16_t);
			Value* ret = STACK_REF(Value*, fp - sizeof(Value*));
			std::memmove(ret, ap + src, size);
			ADVANCE();
        }

        OP_CALL_NATIVE: {
			// std::cout << "call native at: " << std::hex << size_t(ip - code) << std::endl;
            uint16_t class_id = FETCH(uint16_t);
            uint16_t method_id = FETCH(uint16_t);
            void* obj = bp + FETCH(uint16_t);
			Value* args = ap + FETCH(uint16_t);
			Value* ret = dp + FETCH(uint16_t);
            vm.db.classes[class_id].methods[method_id].value_call(args, obj, ret);
            ADVANCE();
        }
        
        
		
		OP_ALT: ERROR();

        OP_DIRECT_THREADED: ERROR();



        OP_ERR: {
            std::cout << "runtime error at: " << std::hex << (ip - code) << std::dec << std::endl;
            return;
        }

        OP_HALT: {
            std::cout << "halt" << std::endl;
            return;
        }

        #undef DISPATCH
    }
}