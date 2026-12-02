#pragma once
#include <cstddef>
#include <type_traits>
#include <string>
#include "forward_declarations.hpp"
#include "text_color.hpp"
#include "instructions.hpp"

#include "statement_visitor.hpp"
#include "expression_visitor.hpp"

#include "statement.hpp"
#include "declare_statement.hpp"
#include "assign_statement.hpp"
#include "conditional_jump_statement.hpp"
#include "return_statement.hpp"
#include "label_statement.hpp"
#include "expression_statement.hpp"

#include "expression.hpp"
#include "load_const_expression.hpp"
#include "variable_expression.hpp"
#include "binary_op_expression.hpp"
#include "string_literal_expression.hpp"
#include "unary_op_expression.hpp"
#include "call_expression.hpp"
#include "tuple_expression.hpp"
#include "node_composition_expression.hpp"
#include "tuple_type.hpp"
#include "class_type.hpp"
#include "function_symbol.hpp"
#include <optional>
#include <algorithm>
#include <map>

#include "label.hpp"
#include "class_db.hpp"
#include "symbol_table.hpp"

#include "primitive_type.hpp"
#include "shared_type.hpp"
#include "class_db.hpp"
#include <iomanip>
#include <functional>
#include "compiler_error.hpp"
#include "compiler_args.hpp"

#include "shared.hpp"
#include "vec2.hpp"
#include "string.hpp"

#define BCG_DEBUG_PRINT(m_text) \
	if (cmp::compiler_args().bcg_debug_print) { \
		std::cout << m_text << std::endl; \
	}

#define BCG_DEBUG_PRINT_V(m_text) \
	if (cmp::compiler_args().bcg_debug_print_verbose) { \
		BCG_DEBUG_PRINT(m_text); \
	}

#define BCG_DEBUG_PRINT_NV(m_text) \
	if (!cmp::compiler_args().bcg_debug_print_verbose) { \
		BCG_DEBUG_PRINT(m_text); \
	}

namespace cmp {

using VarExprPtr = std::shared_ptr<VariableExpression>;

struct BytecodeProductInfo {
    size_t main_start;
    bool has_main = false;
	std::vector<uint8_t> bytecode;
	std::vector<vm::Value> const_memory;
};

template<bool size_only>
class BytecodeGenerator final : public StatementVisitor, public ExpressionAssignmentVisitor {
private:
	using BC_GEN_RES = std::conditional_t<size_only, size_t, BytecodeProductInfo>;
	
	const SymbolTable& symbol_table;
	ClassPtr current_class;
	FuncPtr current_function;
	ScopePtr scope;

	bool dp_set = false;
	bool ap_set = false;
	bool bp_set = false;
	
	BC_GEN_RES result;
public:
	BytecodeGenerator(const SymbolTable& symbol_table) : symbol_table(symbol_table) {}
	BC_GEN_RES generate_bytecode();

	~BytecodeGenerator() = default;

private:
	void add_error(SourceLocation source_location, const std::string& message, Error::Level level);
	void append(vm::Instruction op_code, std::vector<uint8_t>&& bytecode);
	// Pointer registers: every instruction addresses its destination through dp and its
	// operands through ap / bp. Between instructions all three point at fp; adjust_pointers()
	// moves them to the memory holding static / member variables, reset_pointers() moves them back.
	enum class PtrReg { D, A, B };
	void adjust_pointer(PtrReg reg, const VariableExpression* v);
	void adjust_pointers(const VariableExpression* dv, const VariableExpression* av, const VariableExpression* bv);
	void reset_pointers();
	void forget_pointers();

	// Frame layout (offsets from fp):
	//   [0, locals)                  variables of all scopes of the function
	//   [locals, locals + SCRATCH)   scratch slots: converted / fetched operands, results
	//                                headed for native properties, discarded return values
	//   [outgoing, ...)              sp; native call arguments are packed here, a user
	//                                call puts its 32 byte header here and the callee's
	//                                frame (parameters first) right after it
	static constexpr size_t SCRATCH_SLOT_SIZE = 32;
	enum ScratchSlot : size_t { SLOT_A, SLOT_B, SLOT_RESULT, SLOT_DISCARD, SLOT_COUNT };
	static constexpr size_t SCRATCH_SIZE = SLOT_COUNT * SCRATCH_SLOT_SIZE;
	static constexpr size_t CALL_HEADER_SIZE = 4 * sizeof(void*); // return address, last fp, args, ret

	// bytes the variables need: the deepest end of any variable in the scope tree
	static size_t frame_size(const ScopePtr& scope);
	size_t scratch_offset() const { return frame_size(current_function->scope); }
	size_t outgoing_offset() const { return scratch_offset() + SCRATCH_SIZE; }

	size_t current_address() const {
		if constexpr(size_only) return result;
		else return result.bytecode.size();
	}
	static size_t op_size(vm::Instruction op);

	// Where a value lives: a variable (local, static or member, reached through a pointer
	// register) plus a byte offset into it, or - without var - fp + offset (scratch, outgoing).
	struct Loc {
		const VariableExpression* var = nullptr;
		size_t offset = 0;
		TypePtr type;
	};
	Loc var_loc(const VariableExpression* v) const { return Loc{ v, 0, v->get_type() }; }
	Loc fp_loc(size_t offset, TypePtr type) const { return Loc{ nullptr, offset, type }; }
	Loc scratch_loc(ScratchSlot slot, TypePtr type) const { return fp_loc(scratch_offset() + slot * SCRATCH_SLOT_SIZE, type); }
	static bool is_native_var(const VariableExpression* v) { return v->var->var_bind != nullptr; }
	static bool is_fp_based(const Loc& loc);

	// point reg at loc, return the offset to use with it
	size_t loc_address(PtrReg reg, const Loc& loc);
	// same, but for the object itself (follows a Shared<T> reference)
	size_t loc_object_address(PtrReg reg, const Loc& loc);

	void emit_copy(const Loc& dest, const Loc& src, size_t size);
	// dest <- src converted between primitive types (plain copy if they match)
	void emit_convert(const Loc& dest, const Loc& src);
	void emit_load_const(const Loc& dest, const std::vector<uint8_t>& bytes);
	// fp + dest_offset <- src as an argument for a parameter of type param_type; returns bytes written
	size_t emit_argument(size_t dest_offset, Loc src, const TypePtr& param_type);
	// CALL_NATIVE with arguments packed into the outgoing area; obj may be null (static methods)
	void emit_native_call(uint16_t class_id, uint16_t method_id, const Loc* obj,
			const std::vector<std::pair<Loc, TypePtr>>& args, const Loc& ret);

	// native properties
	void emit_getter(const VariableExpression* v, const Loc& dest);
	void emit_setter(const VariableExpression* dest, const Loc& src);

	// value of v (fetched with its getter into slot if it is a native property)
	Loc load(const VariableExpression* v, ScratchSlot slot);
	// value of v as type (converted into slot if needed)
	Loc load_as(const VariableExpression* v, const TypePtr& type, ScratchSlot slot);
	// loc, copied into slot unless it is already addressed from fp
	Loc materialize(const Loc& loc, ScratchSlot slot);
	// dest <- src (setter for native properties, converts primitives)
	void store(const VariableExpression* dest, const Loc& src);

	// opcodes by name (IF_LT_U8, DIV_U32, ...)
	static vm::Instruction opcode_by_name(const std::string& name);
	static vm::Instruction compare_opcode(vm::BinType type, vm::BinOp op, bool& swap_operands);
	static vm::Instruction arithmetic_opcode(vm::BinType type, vm::BinOp op);
	static bool is_comparison(vm::BinOp op);

	// jump to target if a <op> b; target is absolute, or relative to the end of the jump
	void emit_compare_jump(vm::BinOp op, const Loc& a, const Loc& b, size_t target, bool relative);
	// bool results, all in SLOT_RESULT
	Loc generate_compare_value(const BinaryExpression& expr);
	Loc generate_logic_value(const BinaryExpression& expr);
	Loc generate_not_value(const UnaryExpression& expr);

	// a op b on class types -> native operator call
	void generate_operator_call(const BinaryExpression& expr, VarExprPtr dest_var);
	// call with the return value going to ret (dest_var is the declared destination, if any)
	void generate_call(const CallExpression& expr, const Loc& ret);

	// statements
	void visit(Statement& stmt) override { generate_bytecode(stmt); };
	void visit(DeclareStatement& stmt) override { generate_bytecode(stmt); };
	void visit(AssignmentStatement& stmt) override { generate_bytecode(stmt); };
	void visit(ConditionalJumpStatement& stmt) override { generate_bytecode(stmt); };
	void visit(ReturnStatement& stmt) override { generate_bytecode(stmt); };
	void visit(LabelStatement& stmt) override { generate_bytecode(stmt); };
	void visit(ExpressionStatement& stmt) override { generate_bytecode(stmt); };

	void generate_bytecode(const Statement& stmt);
	void generate_bytecode(const DeclareStatement& stmt);
	void generate_bytecode(const AssignmentStatement& stmt);
	void generate_bytecode(const ConditionalJumpStatement& stmt);
	void generate_bytecode(const ReturnStatement& stmt);
	void generate_bytecode(const LabelStatement& stmt);
	void generate_bytecode(const ExpressionStatement& stmt);
	
	// expression assignments: dest <- expr
	void visit(Expression& expr, VarExprPtr var_expr) override { generate_bytecode(expr, var_expr); }
	void visit(VariableExpression& expr, VarExprPtr var_expr) override { generate_bytecode(expr, var_expr); }
	void visit(UnaryExpression& expr, VarExprPtr var_expr) override { generate_bytecode(expr, var_expr); }
	void visit(BinaryExpression& expr, VarExprPtr var_expr) override { generate_bytecode(expr, var_expr); }
	void visit(LoadConstExpression& expr, VarExprPtr var_expr) override { generate_bytecode(expr, var_expr); }
	void visit(CallExpression& expr, VarExprPtr var_expr) override { generate_bytecode(expr, var_expr); }
	void visit(TupleExpression& expr, VarExprPtr var_expr) override { generate_bytecode(expr, var_expr); }
	void visit(StringLiteralExpression& expr, VarExprPtr var_expr) override { generate_bytecode(expr, var_expr); }
	void visit(IndexExpression&, VarExprPtr) override { }
	void visit(NodeCompositionExpression& expr, VarExprPtr var_expr) override { generate_bytecode(expr, var_expr); }

	void generate_bytecode(const Expression& expr, VarExprPtr dest_var);
	void generate_bytecode(const VariableExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const UnaryExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const BinaryExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const LoadConstExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const CallExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const TupleExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const StringLiteralExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const NodeCompositionExpression& expr, VarExprPtr dest_var);
};

template <bool size_only>
inline BytecodeGenerator<size_only>::BC_GEN_RES BytecodeGenerator<size_only>::generate_bytecode() {
	if constexpr(size_only) {
		result = size_t(0);
	} else {
		result = BytecodeProductInfo {
			.main_start = 0,
			.has_main = false,
			.bytecode = std::vector<uint8_t>(),
			.const_memory = std::vector<vm::Value>()
		};
	}

	// classes
    for (auto [cn, cls] : symbol_table.classes) {
		if (cls->native_class_bind) continue;
        BCG_DEBUG_PRINT(cn);

		current_class = cls;

		// functions
        for (auto [fn, f] : cls->functions) {
			if constexpr(!size_only) {
				if (fn == "main") {
					result.main_start = result.bytecode.size();
					result.has_main = true;
				}
			}

			BCG_DEBUG_PRINT("\n" << f->head_to_string());

			current_function = f;

			// scopes
			std::function<void()> iterate_scopes = [&]() {
				if constexpr(size_only) {
					// a function's address is taken before its ADD_SP prologue (see below)
					if (scope->type != Scope::FUNCTION) scope->starting_address = result;
					BCG_DEBUG_PRINT(scope->get_full_name() << ": " << std::hex << static_cast<int>(result) << std::dec);
				} else {
					BCG_DEBUG_PRINT(scope->get_full_name() << " " << static_cast<int>(scope->starting_address) << " " << C_BRACE_L);
				}

				for (auto stmt : scope->body) {
					COMPILER_ASSERT(!!stmt, "invalid statement");

					if constexpr(size_only) {
						BCG_DEBUG_PRINT("\t" << stmt->to_string() << ": " << std::hex << result << std::dec);
					} else {
						BCG_DEBUG_PRINT_V("\t" << stmt->to_string() << ": ");
					}

					stmt->accept(*this);
				}

				if (scope->type == Scope::FUNCTION) {
					if(fn == "main") {
						append(vm::Instruction::HALT, {});
					} else {
						append(vm::Instruction::RET, {});
					}
				}

				if constexpr(size_only) {
					BCG_DEBUG_PRINT("");
				} else {
					BCG_DEBUG_PRINT(C_BRACE_R);
				}
                
				for (auto& lower : scope->lower_scopes) {
					if (auto lower_scope = lower.lock()) {
						scope = lower_scope;
						iterate_scopes();
					} else {
						COMPILER_WARN("lower scope is expired");
					}
                }
            };

			scope = f->scope;

			// CALL jumps here, so the function starts with its prologue
			if constexpr(size_only) {
				f->scope->starting_address = result;
			}

			// the frame is released by RET (sp = fp), so there is no epilogue
			vm::Value2 frame_bytes = vm::Value2::from(frame_size(f->scope) + SCRATCH_SIZE);

			append(
				vm::Instruction::ADD_SP,
				{
					frame_bytes.v[0].u8, frame_bytes.v[1].u8,
				}
			);

			iterate_scopes();
        }
    }

	return result;
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::add_error(SourceLocation source_location, const std::string& message, Error::Level level) {
	symbol_table.add_error(source_location, message, level);
	append(vm::Instruction::ERR, {});
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::append(vm::Instruction op_code, std::vector<uint8_t>&& bytecode) {
	std::vector<int> op_sizes = vm::OP_SIZES[static_cast<uint8_t>(op_code)];
	
	if constexpr(size_only) {
		size_t sum = 0;
		for (int s : op_sizes) {
			sum += s;
		}
		result += sum;
		if (bytecode.size() + 1 != sum) {
			throw std::runtime_error("wrong size of args " + std::to_string(bytecode.size()) + " for op_code: " + vm::OP_NAMES[static_cast<uint8_t>(op_code)]);
		}
	} else {
		std::cout << std::hex << std::uppercase << std::setw(2) << std::setfill('0') <<
				result.bytecode.size() << ": " <<
				std::setw(2) << std::setfill('0') <<
				static_cast<int>(op_code) << " " <<
				C_KEYWORD(vm::OP_NAMES[static_cast<uint8_t>(op_code)]) << std::flush << " ";

		size_t offset = 0;

		for (size_t arg_idx = 1; arg_idx < op_sizes.size(); ++arg_idx) {
			size_t size = op_sizes[arg_idx];
			for (size_t byte_idx = 0; byte_idx < size; ++byte_idx) {
				std::cout <<
						std::hex << std::uppercase << std::setw(2) << std::setfill('0') <<
						static_cast<int>(bytecode[offset + byte_idx]);
			}
			std::cout << " ";
			offset += size;
		}
		std::cout << std::endl;

		result.bytecode.push_back(static_cast<uint8_t>(op_code));
		result.bytecode.insert(result.bytecode.end(), bytecode.begin(), bytecode.end());
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::adjust_pointer(PtrReg reg, const VariableExpression* v) {
	static constexpr vm::Instruction TO_STATIC[] = {
		vm::Instruction::SET_DP_TO_STATIC,
		vm::Instruction::SET_AP_TO_STATIC,
		vm::Instruction::SET_BP_TO_STATIC,
	};
	static constexpr vm::Instruction TO_OWN_PTR[] = {
		vm::Instruction::SET_DP_TO_D_PTR,
		vm::Instruction::SET_AP_TO_A_PTR,
		vm::Instruction::SET_BP_TO_B_PTR,
	};
	const size_t r = static_cast<size_t>(reg);
	bool& is_set = reg == PtrReg::D ? dp_set : (reg == PtrReg::A ? ap_set : bp_set);

	ScopePtr var_scope = v->var->scope.lock();

	if (var_scope && var_scope->type == Scope::STATIC_CLASS) {
		append(TO_STATIC[r], {});
		is_set = true;
	} else if (v->obj_expr) {
		auto obj_var_expr = std::dynamic_pointer_cast<VariableExpression>(v->obj_expr);
		COMPILER_ASSERT(obj_var_expr, "member access on a non-variable expression");

		// first point the register at the memory holding the object reference
		// (frame, static memory or another object), then follow the reference
		adjust_pointer(reg, obj_var_expr.get());

		vm::Value2 obj_var_idx = vm::Value2::from(obj_var_expr->var->get_index());
		append(TO_OWN_PTR[r], { obj_var_idx.v[0].u8, obj_var_idx.v[1].u8 });
		is_set = true;
	}
	// else: local variable, register stays at fp
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::adjust_pointers(const VariableExpression* dv, const VariableExpression* av, const VariableExpression* bv) {
	if (dv) adjust_pointer(PtrReg::D, dv);
	if (av) adjust_pointer(PtrReg::A, av);
	if (bv) adjust_pointer(PtrReg::B, bv);
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::forget_pointers() {
	// the VM already reset the registers (conditional jumps, CALL / RET)
	dp_set = false;
	ap_set = false;
	bp_set = false;
}

template <bool size_only>
inline size_t BytecodeGenerator<size_only>::frame_size(const ScopePtr& scope) {
	size_t end = 0;

	for (auto& [name, offset] : scope->variable_indices) {
		end = std::max(end, offset + scope->variables.at(name)->type->get_size());
	}

	for (auto& lower : scope->lower_scopes) {
		if (auto lower_scope = lower.lock()) {
			end = std::max(end, frame_size(lower_scope));
		}
	}

	return end;
}

template <bool size_only>
inline size_t BytecodeGenerator<size_only>::op_size(vm::Instruction op) {
	size_t sum = 0;
	for (int s : vm::OP_SIZES[static_cast<uint8_t>(op)]) sum += s;
	return sum;
}

template <bool size_only>
inline bool BytecodeGenerator<size_only>::is_fp_based(const Loc& loc) {
	if (!loc.var) return true;
	if (loc.var->obj_expr || is_native_var(loc.var)) return false;
	ScopePtr var_scope = loc.var->var->scope.lock();
	return !(var_scope && var_scope->type == Scope::STATIC_CLASS);
}

template <bool size_only>
inline size_t BytecodeGenerator<size_only>::loc_address(PtrReg reg, const Loc& loc) {
	if (!loc.var) return loc.offset;

	COMPILER_ASSERT(!is_native_var(loc.var), "native property has no address: " + loc.var->var->name);

	adjust_pointer(reg, loc.var);
	return loc.var->var->get_index() + loc.offset;
}

template <bool size_only>
inline size_t BytecodeGenerator<size_only>::loc_object_address(PtrReg reg, const Loc& loc) {
	size_t offset = loc_address(reg, loc);

	if (loc.type->get_kind() != Type::SHARED) {
		// value type (vec2, ...): the object is the value itself
		return offset;
	}

	// Shared<T>: follow the reference
	static constexpr vm::Instruction TO_OWN_PTR[] = {
		vm::Instruction::SET_DP_TO_D_PTR,
		vm::Instruction::SET_AP_TO_A_PTR,
		vm::Instruction::SET_BP_TO_B_PTR,
	};
	vm::Value2 idx = vm::Value2::from(offset);
	append(TO_OWN_PTR[static_cast<size_t>(reg)], { idx.v[0].u8, idx.v[1].u8 });
	(reg == PtrReg::D ? dp_set : (reg == PtrReg::A ? ap_set : bp_set)) = true;

	return 0;
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::emit_copy(const Loc& dest, const Loc& src, size_t size) {
	if (size == 0) return;

	vm::Value2 dest_idx = vm::Value2::from(loc_address(PtrReg::D, dest));
	vm::Value2 src_idx = vm::Value2::from(loc_address(PtrReg::A, src));
	vm::Value2 bytes = vm::Value2::from(size);

	// std::string may point into itself (small string optimization): copy-construct
	auto class_type = std::dynamic_pointer_cast<ClassType>(src.type);
	if (class_type && class_type->class_bind && class_type->class_bind->name == "String") {
		append(vm::Instruction::COPY_STRING, { dest_idx.v[0].u8, dest_idx.v[1].u8, src_idx.v[0].u8, src_idx.v[1].u8 });
		reset_pointers();
		return;
	}

	append(
		vm::Instruction::COPY,
		{
			dest_idx.v[0].u8, dest_idx.v[1].u8,
			src_idx.v[0].u8, src_idx.v[1].u8,
			bytes.v[0].u8, bytes.v[1].u8,
		}
	);

	reset_pointers();
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::emit_convert(const Loc& dest, const Loc& src) {
	auto dest_primitive = std::dynamic_pointer_cast<PrimitiveType>(dest.type);
	auto src_primitive = std::dynamic_pointer_cast<PrimitiveType>(src.type);

	if (!dest_primitive || !src_primitive
			|| (dest_primitive->vm_bin_type == src_primitive->vm_bin_type
				&& dest_primitive->get_size() == src_primitive->get_size())) {
		emit_copy(dest, src, dest.type->get_size());
		return;
	}

	vm::Value2 dest_idx = vm::Value2::from(loc_address(PtrReg::D, dest));
	vm::Value2 src_idx = vm::Value2::from(loc_address(PtrReg::A, src));

	append(
		vm::Instruction::CONVERT,
		{
			dest_idx.v[0].u8, dest_idx.v[1].u8,
			src_idx.v[0].u8, src_idx.v[1].u8,
			static_cast<uint8_t>(src_primitive->vm_bin_type),
			static_cast<uint8_t>(dest_primitive->vm_bin_type),
		}
	);

	reset_pointers();
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::emit_load_const(const Loc& dest, const std::vector<uint8_t>& bytes) {
	vm::Instruction op_code;
	switch (bytes.size()) {
		case 1: op_code = vm::Instruction::LOAD_CONST_1; break;
		case 2: op_code = vm::Instruction::LOAD_CONST_2; break;
		case 4: op_code = vm::Instruction::LOAD_CONST_4; break;
		case 8: op_code = vm::Instruction::LOAD_CONST_8; break;
		case 16: op_code = vm::Instruction::LOAD_CONST_16; break;
		default:
			COMPILER_ERR("invalid size for constant: " + std::to_string(bytes.size()));
			return;
	}

	vm::Value2 dest_idx = vm::Value2::from(loc_address(PtrReg::D, dest));

	std::vector<uint8_t> args = { dest_idx.v[0].u8, dest_idx.v[1].u8 };
	args.insert(args.end(), bytes.begin(), bytes.end());

	append(op_code, std::move(args));

	reset_pointers();
}

template <bool size_only>
inline size_t BytecodeGenerator<size_only>::emit_argument(size_t dest_offset, Loc src, const TypePtr& param_type) {
	if (src.var && is_native_var(src.var)) {
		src = load(src.var, SLOT_A);
	}

	auto src_primitive = std::dynamic_pointer_cast<PrimitiveType>(src.type);

	if (src_primitive && std::dynamic_pointer_cast<PrimitiveType>(param_type)) {
		emit_convert(fp_loc(dest_offset, param_type), src);
		return param_type->get_size();
	}

	// primitive -> String parameter (C++ converts implicitly, e.g. printw(int))
	auto param_class = std::dynamic_pointer_cast<ClassType>(param_type);
	if (src_primitive && param_class && param_class->class_bind && param_class->class_bind->name == "String") {
		vm::Value2 dest_idx = vm::Value2::from(dest_offset);
		vm::Value2 src_idx = vm::Value2::from(loc_address(PtrReg::A, src));

		append(
			vm::Instruction::TO_STRING,
			{
				dest_idx.v[0].u8, dest_idx.v[1].u8,
				src_idx.v[0].u8, src_idx.v[1].u8,
				static_cast<uint8_t>(src_primitive->vm_bin_type),
			}
		);

		reset_pointers();
		return param_type->get_size();
	}

	// non-primitive (vec2, Shared<T>, String, ...): passed as stored
	emit_copy(fp_loc(dest_offset, src.type), src, src.type->get_size());
	return src.type->get_size();
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::emit_native_call(uint16_t class_id, uint16_t method_id, const Loc* obj,
		const std::vector<std::pair<Loc, TypePtr>>& args, const Loc& ret) {
	// natives read their arguments as one packed block
	const size_t outgoing = outgoing_offset();
	size_t arg_offset = outgoing;

	for (auto& [arg, param_type] : args) {
		arg_offset += emit_argument(arg_offset, arg, param_type);
	}

	// ret via dp, args via ap (at fp), obj via bp
	vm::Value2 ret_address = vm::Value2::from(loc_address(PtrReg::D, ret));
	vm::Value2 obj_address = vm::Value2::from(obj ? loc_object_address(PtrReg::B, *obj) : 0);
	vm::Value2 args_address = vm::Value2::from(outgoing);
	vm::Value2 class_value = vm::Value2::from(class_id);
	vm::Value2 method_value = vm::Value2::from(method_id);

	append(
		vm::Instruction::CALL_NATIVE,
		{
			class_value.v[0].u8, class_value.v[1].u8,
			method_value.v[0].u8, method_value.v[1].u8,
			obj_address.v[0].u8, obj_address.v[1].u8,
			args_address.v[0].u8, args_address.v[1].u8,
			ret_address.v[0].u8, ret_address.v[1].u8
		}
	);

	reset_pointers();
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::emit_getter(const VariableExpression* v, const Loc& dest) {
	const vm::VariableBind* bind = v->var->var_bind;

	auto obj_var_expr = std::dynamic_pointer_cast<VariableExpression>(v->obj_expr);
	COMPILER_ASSERT(obj_var_expr, "native property without object: " + v->var->name);

	Loc obj = load(obj_var_expr.get(), SLOT_B);

	emit_native_call(bind->class_id, bind->getter_id, &obj, {}, dest);
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::emit_setter(const VariableExpression* dest, const Loc& src) {
	const vm::VariableBind* bind = dest->var->var_bind;

	// REGISTER_GET_ONLY stores setter id 0, which is also a valid method id: check the name
	const auto& methods = symbol_table.class_db.classes[bind->class_id].methods;
	if (bind->setter_id >= methods.size() || methods[bind->setter_id].name != "set_" + bind->name) {
		add_error(dest->source_location, "native property is read-only: " + dest->var->name, Error::ERROR);
		return;
	}

	auto obj_var_expr = std::dynamic_pointer_cast<VariableExpression>(dest->obj_expr);
	COMPILER_ASSERT(obj_var_expr, "native property without object: " + dest->var->name);
	COMPILER_ASSERT(!is_native_var(obj_var_expr.get()), "setting a property of a native property is not supported");

	Loc obj = var_loc(obj_var_expr.get());

	emit_native_call(bind->class_id, bind->setter_id, &obj, { { src, dest->var->type } },
			scratch_loc(SLOT_DISCARD, PrimitiveType::TYPE_VOID));
}

template <bool size_only>
inline typename BytecodeGenerator<size_only>::Loc BytecodeGenerator<size_only>::load(const VariableExpression* v, ScratchSlot slot) {
	if (!is_native_var(v)) return var_loc(v);

	Loc value = scratch_loc(slot, v->get_type());
	emit_getter(v, value);
	return value;
}

template <bool size_only>
inline typename BytecodeGenerator<size_only>::Loc BytecodeGenerator<size_only>::load_as(const VariableExpression* v, const TypePtr& type, ScratchSlot slot) {
	Loc value = load(v, slot);

	auto from = std::dynamic_pointer_cast<PrimitiveType>(value.type);
	auto to = std::dynamic_pointer_cast<PrimitiveType>(type);

	if (!from || !to || (from->vm_bin_type == to->vm_bin_type && from->get_size() == to->get_size())) {
		return value;
	}

	Loc converted = scratch_loc(slot, type);
	emit_convert(converted, value);
	return converted;
}

template <bool size_only>
inline typename BytecodeGenerator<size_only>::Loc BytecodeGenerator<size_only>::materialize(const Loc& loc, ScratchSlot slot) {
	if (is_fp_based(loc)) return loc;

	Loc copy = scratch_loc(slot, loc.type);
	emit_copy(copy, loc, loc.type->get_size());
	return copy;
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::store(const VariableExpression* dest, const Loc& src) {
	if (is_native_var(dest)) {
		emit_setter(dest, src);
	} else {
		// primitives are converted, everything else (Shared<T>, vec2, String) is copied as stored
		emit_convert(var_loc(dest), src);
	}
}

template <bool size_only>
inline vm::Instruction BytecodeGenerator<size_only>::opcode_by_name(const std::string& name) {
	auto it = std::find(vm::OP_NAMES.begin(), vm::OP_NAMES.end(), name);
	if (it == vm::OP_NAMES.end()) return vm::Instruction::ERR;
	return static_cast<vm::Instruction>(it - vm::OP_NAMES.begin());
}

namespace bcg_detail {
	inline std::string type_suffix(vm::BinType type, bool use_unsigned) {
		switch (type) {
			case vm::BinType::INT8: return "I8";
			case vm::BinType::INT16: return "I16";
			case vm::BinType::INT32: return "I32";
			case vm::BinType::INT64: return "I64";
			case vm::BinType::UINT8: return use_unsigned ? "U8" : "I8";
			case vm::BinType::UINT16: return use_unsigned ? "U16" : "I16";
			case vm::BinType::UINT32: return use_unsigned ? "U32" : "I32";
			case vm::BinType::UINT64: return use_unsigned ? "U64" : "I64";
			case vm::BinType::FLOAT: return "FLOAT";
			case vm::BinType::DOUBLE: return "DOUBLE";
		}
		return "";
	}
}

template <bool size_only>
inline bool BytecodeGenerator<size_only>::is_comparison(vm::BinOp op) {
	switch (op) {
		case vm::BinOp::EQ:
		case vm::BinOp::NEQ:
		case vm::BinOp::LT:
		case vm::BinOp::GT:
		case vm::BinOp::LE:
		case vm::BinOp::GE:
			return true;
		default:
			return false;
	}
}

template <bool size_only>
inline vm::Instruction BytecodeGenerator<size_only>::compare_opcode(vm::BinType type, vm::BinOp op, bool& swap_operands) {
	// the VM has EQ, NEQ, LT, ELT; a > b is b < a, a >= b is b <= a
	swap_operands = op == vm::BinOp::GT || op == vm::BinOp::GE;

	std::string name;
	bool ordered = true;
	switch (op) {
		case vm::BinOp::EQ: name = "EQ"; ordered = false; break;
		case vm::BinOp::NEQ: name = "NEQ"; ordered = false; break;
		case vm::BinOp::LT: case vm::BinOp::GT: name = "LT"; break;
		case vm::BinOp::LE: case vm::BinOp::GE: name = "ELT"; break;
		default: return vm::Instruction::ERR;
	}

	// equality does not care about signedness
	return opcode_by_name("IF_" + name + "_" + bcg_detail::type_suffix(type, ordered));
}

template <bool size_only>
inline vm::Instruction BytecodeGenerator<size_only>::arithmetic_opcode(vm::BinType type, vm::BinOp op) {
	std::string name;
	switch (op) {
		case vm::BinOp::ADD: name = "ADD"; break;
		case vm::BinOp::SUB: name = "SUB"; break;
		case vm::BinOp::MUL: name = "MUL"; break;
		case vm::BinOp::DIV: name = "DIV"; break;
		case vm::BinOp::MOD: name = "MOD"; break;
		default: return vm::Instruction::ERR;
	}

	// only division cares about signedness
	return opcode_by_name(name + "_" + bcg_detail::type_suffix(type, op == vm::BinOp::DIV));
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::emit_compare_jump(vm::BinOp op, const Loc& a, const Loc& b, size_t target, bool relative) {
	auto type = std::dynamic_pointer_cast<PrimitiveType>(a.type);
	COMPILER_ASSERT(type, "comparison of non-primitive type " + a.type->to_string());

	bool swap = false;
	vm::Instruction instruction = compare_opcode(type->vm_bin_type, op, swap);
	COMPILER_ASSERT(instruction != vm::Instruction::ERR, "no comparison for " + a.type->to_string());

	const Loc& first = swap ? b : a;
	const Loc& second = swap ? a : b;

	vm::Value2 first_idx = vm::Value2::from(loc_address(PtrReg::A, first));
	vm::Value2 second_idx = vm::Value2::from(loc_address(PtrReg::B, second));

	if (relative) {
		target += current_address() + op_size(instruction);
	}
	vm::Value4 addr = vm::Value4::from(target);

	append(
		instruction,
		{
			first_idx.v[0].u8, first_idx.v[1].u8,
			second_idx.v[0].u8, second_idx.v[1].u8,
			addr.v[0].u8, addr.v[1].u8, addr.v[2].u8, addr.v[3].u8,
		}
	);

	// conditional jumps reset the pointer registers
	forget_pointers();
}

template <bool size_only>
inline typename BytecodeGenerator<size_only>::Loc BytecodeGenerator<size_only>::generate_compare_value(const BinaryExpression& expr) {
	auto left = std::dynamic_pointer_cast<VariableExpression>(expr.left);
	auto right = std::dynamic_pointer_cast<VariableExpression>(expr.right);
	COMPILER_ASSERT(left && right, "comparison operands must be variables");

	TypePtr type = PrimitiveType::common_type(left->get_type(), right->get_type());

	Loc a = load_as(left.get(), type, SLOT_A);
	Loc b = load_as(right.get(), type, SLOT_B);
	Loc r = scratch_loc(SLOT_RESULT, PrimitiveType::TYPE_BOOL);

	//   r = 1
	//   if a <op> b goto end
	//   r = 0
	// end:
	emit_load_const(r, { 1 });
	emit_compare_jump(expr.op, a, b, op_size(vm::Instruction::LOAD_CONST_1), true);
	emit_load_const(r, { 0 });

	return r;
}

template <bool size_only>
inline typename BytecodeGenerator<size_only>::Loc BytecodeGenerator<size_only>::generate_logic_value(const BinaryExpression& expr) {
	auto left = std::dynamic_pointer_cast<VariableExpression>(expr.left);
	auto right = std::dynamic_pointer_cast<VariableExpression>(expr.right);
	COMPILER_ASSERT(left && right, "logic operands must be variables");

	// operands in fp scratch slots, so the jumps below have fixed sizes
	Loc a = materialize(load_as(left.get(), PrimitiveType::TYPE_BOOL, SLOT_A), SLOT_A);
	Loc b = materialize(load_as(right.get(), PrimitiveType::TYPE_BOOL, SLOT_B), SLOT_B);
	Loc r = scratch_loc(SLOT_RESULT, PrimitiveType::TYPE_BOOL);

	const bool is_and = expr.op == vm::BinOp::AND;
	COMPILER_ASSERT(is_and || expr.op == vm::BinOp::OR, "not a logic operator");

	//   r = and ? 0 : 1
	//   if a (==|!=) 0 goto end      (and: a false -> done, or: a true -> done)
	//   if b (==|!=) 0 goto end
	//   r = and ? 1 : 0
	// end:
	const vm::Instruction jump = is_and ? vm::Instruction::IF_EQ_CONST_I8 : vm::Instruction::IF_NEQ_CONST_I8;
	const size_t end = current_address() + op_size(vm::Instruction::LOAD_CONST_1) + 2 * op_size(jump) + op_size(vm::Instruction::LOAD_CONST_1);

	emit_load_const(r, { static_cast<uint8_t>(is_and ? 0 : 1) });

	vm::Value4 addr = vm::Value4::from(end);
	for (const Loc* operand : { &a, &b }) {
		vm::Value2 idx = vm::Value2::from(loc_address(PtrReg::A, *operand)); // fp based: emits nothing
		append(jump, { idx.v[0].u8, idx.v[1].u8, 0, addr.v[0].u8, addr.v[1].u8, addr.v[2].u8, addr.v[3].u8 });
	}
	forget_pointers();

	emit_load_const(r, { static_cast<uint8_t>(is_and ? 1 : 0) });

	return r;
}

template <bool size_only>
inline typename BytecodeGenerator<size_only>::Loc BytecodeGenerator<size_only>::generate_not_value(const UnaryExpression& expr) {
	auto operand = std::dynamic_pointer_cast<VariableExpression>(expr.expr);
	COMPILER_ASSERT(operand, "operand of not must be a variable");

	Loc a = materialize(load_as(operand.get(), PrimitiveType::TYPE_BOOL, SLOT_A), SLOT_A);
	Loc r = scratch_loc(SLOT_RESULT, PrimitiveType::TYPE_BOOL);

	//   r = 0
	//   if a != 0 goto end
	//   r = 1
	// end:
	const size_t end = current_address() + op_size(vm::Instruction::LOAD_CONST_1)
			+ op_size(vm::Instruction::IF_NEQ_CONST_I8) + op_size(vm::Instruction::LOAD_CONST_1);

	emit_load_const(r, { 0 });

	vm::Value2 idx = vm::Value2::from(loc_address(PtrReg::A, a)); // fp based: emits nothing
	vm::Value4 addr = vm::Value4::from(end);
	append(vm::Instruction::IF_NEQ_CONST_I8, { idx.v[0].u8, idx.v[1].u8, 0, addr.v[0].u8, addr.v[1].u8, addr.v[2].u8, addr.v[3].u8 });
	forget_pointers();

	emit_load_const(r, { 1 });

	return r;
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::reset_pointers() {
	if (dp_set) {
		append(vm::Instruction::SET_DP_TO_FP, {});
		dp_set = false;
	}
	
	if (ap_set) {
		append(vm::Instruction::SET_AP_TO_FP, {});
		ap_set = false;
	}
	
	if (bp_set) {
		append(vm::Instruction::SET_BP_TO_FP, {});
		bp_set = false;
	}
}

// ================================================================================================
// Statements
// ================================================================================================
template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const Statement& stmt) {
	COMPILER_ERR("invalid:\n" + stmt.source_location.get_text_as_rect());
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const DeclareStatement& stmt) {
	if (!stmt.variable_symbol->initial_value) return;

	VarExprPtr var_expr = std::make_shared<VariableExpression>(stmt.variable_symbol);

	if (stmt.variable_symbol->initial_value->get_kind() == Expression::STRING_LIT) {
		stmt.variable_symbol->initial_value->accept(*this, var_expr);
		return;
	}

	if (false) {
		auto native_type = std::dynamic_pointer_cast<ClassType>(stmt.variable_symbol->type);
		COMPILER_ASSERT(native_type->class_bind, "no class bind");
		auto methods = native_type->class_bind->methods;

		bool found_copy_constructor = false;
		
		for (auto [name, f] : native_type->class_ptr->functions) {
			if (name != native_type->class_bind->name) continue;
			
			if (f->method_pair->arg_count != 1) continue;

			//std::cout << "candidate: " << f->to_string() << std::endl;

			if (!native_type->is_cpp_type(f->method_pair->arg_types[0])) continue;

			//std::cout << "call copy constructor" << std::endl;
			
			ExprVec args = { stmt.variable_symbol->initial_value };
			auto expr_left = std::make_shared<VariableExpression>(stmt.variable_symbol);
			auto call = std::make_shared<CallExpression>(f, args, expr_left);
			auto var_expr = std::make_shared<VariableExpression>(scope->variables.begin()->second);
			call->accept(*this, var_expr);

			found_copy_constructor = true;

			break;
		}

		if (!found_copy_constructor) {
			add_error(stmt.source_location, "no copy constructor", Error::ERROR);
		}
	} else {
		stmt.variable_symbol->initial_value->accept(*this, var_expr);
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const AssignmentStatement &stmt) {
	BCG_DEBUG_PRINT_V("\t" << stmt.to_string())
	auto left_var_expr = std::dynamic_pointer_cast<VariableExpression>(stmt.expr_left);

	TypePtr left_type = left_var_expr->get_type();
	COMPILER_ASSERT(!!left_type, "Type not found!");

	FuncPtr assign_operator;

	if (left_type->get_kind() == Type::CLASS) {
		auto native_type = std::dynamic_pointer_cast<ClassType>(left_type);
		// Strings are copy-constructed in place (COPY_STRING): the destination may not hold
		// a valid String yet, so String::operator= can not be used
		const bool is_string = native_type->class_bind && native_type->class_bind->name == "String";
		if (native_type->class_ptr && !is_string) {
			auto it = native_type->class_ptr->functions.find("operator=");
			if (it != native_type->class_ptr->functions.end()) {
				assign_operator = it->second;
			}
		}
	}

	if (assign_operator) {
		// TODO: check args
		ExprVec args = {stmt.expr_right};
		auto call = std::make_shared<CallExpression>(assign_operator, args, stmt.expr_left);
		call->accept(*this, nullptr); // return value is discarded
	} else {
		stmt.expr_right->accept(*this, left_var_expr);
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const ConditionalJumpStatement &stmt) {
	auto emit_goto = [&](size_t address) {
		auto addr = vm::Value4::from(address);
		append(vm::Instruction::GOTO, { addr.v[0].u8, addr.v[1].u8, addr.v[2].u8, addr.v[3].u8 });
	};

	if (!stmt.condition) {
		emit_goto(stmt.if_label->get_address());
		return;
	}

	const size_t if_address = stmt.if_label->get_address();

	// jump if the bool at loc is true
	auto jump_if_true = [&](const Loc& loc) {
		vm::Value2 idx = vm::Value2::from(loc_address(PtrReg::A, loc));
		auto addr = vm::Value4::from(if_address);
		append(vm::Instruction::IF_NEQ_CONST_I8, { idx.v[0].u8, idx.v[1].u8, 0, addr.v[0].u8, addr.v[1].u8, addr.v[2].u8, addr.v[3].u8 });
		forget_pointers();
	};

	switch (stmt.condition->get_kind()) {
		case Expression::VARIABLE: {
			auto var_expr = std::static_pointer_cast<VariableExpression>(stmt.condition);
			jump_if_true(load_as(var_expr.get(), PrimitiveType::TYPE_BOOL, SLOT_A));
			break;
		}
		case Expression::BINARY: {
			auto bin_expr = std::static_pointer_cast<BinaryExpression>(stmt.condition);

			if (is_comparison(bin_expr->op)) {
				auto left = std::dynamic_pointer_cast<VariableExpression>(bin_expr->left);
				auto right = std::dynamic_pointer_cast<VariableExpression>(bin_expr->right);
				COMPILER_ASSERT(left && right, "conditional jump operands must be variables");

				TypePtr type = PrimitiveType::common_type(left->get_type(), right->get_type());
				Loc a = load_as(left.get(), type, SLOT_A);
				Loc b = load_as(right.get(), type, SLOT_B);

				emit_compare_jump(bin_expr->op, a, b, if_address, false);
			} else {
				jump_if_true(generate_logic_value(*bin_expr));
			}
			break;
		}
		case Expression::UNARY: {
			auto unary_expr = std::static_pointer_cast<UnaryExpression>(stmt.condition);
			COMPILER_ASSERT(unary_expr->op == UnaryExpression::NOT, "invalid unary operator in condition");
			jump_if_true(generate_not_value(*unary_expr));
			break;
		}
		default:
			COMPILER_ERR("invalid expression for conditional jump: " + stmt.condition->to_string());
	}

	if (stmt.else_label) {
		emit_goto(stmt.else_label->get_address());
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const ReturnStatement& stmt) {
	if (stmt.return_value) {
		auto ret_var_expr = std::dynamic_pointer_cast<VariableExpression>(stmt.return_value);
		COMPILER_ASSERT(ret_var_expr, "return value must be a variable");

		const TypePtr& return_type = current_function->return_type;
		Loc value = load_as(ret_var_expr.get(), return_type, SLOT_A);

		vm::Value2 src = vm::Value2::from(loc_address(PtrReg::A, value));
		vm::Value2 size = vm::Value2::from(return_type->get_size());

		append(
			vm::Instruction::STORE_RET,
			{
				src.v[0].u8, src.v[1].u8,
				size.v[0].u8, size.v[1].u8,
			}
		);

		reset_pointers();
	}

	append(current_function->name == "main" ? vm::Instruction::HALT : vm::Instruction::RET, {});
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const LabelStatement &stmt) {
	if constexpr(size_only) {
		if (scope->label_addresses.find(stmt.identifier) != scope->label_addresses.end()) {
			std::cerr << "ERROR, already has label " << stmt.to_string() << ": " << scope->label_addresses[stmt.identifier] << std::endl;
			exit(1);
		}
		scope->label_addresses[stmt.identifier] = result;
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const ExpressionStatement &stmt) {
	// only calls have side effects; their return value is discarded
	if (stmt.expression->get_kind() == Expression::CALL) {
		stmt.expression->accept(*this, nullptr);
	}
}

// ================================================================================================
// dest <- expr
// ================================================================================================
template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const Expression& expr, VarExprPtr) {
	COMPILER_ERR("invalid:\n" + expr.source_location.get_text_as_rect());
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const VariableExpression& expr, VarExprPtr dest_var) {
	COMPILER_ASSERT(dest_var && dest_var->var, "no destination variable");

	// native property straight into a plain variable of the same type: the getter writes it
	if (is_native_var(&expr) && !is_native_var(dest_var.get())
			&& expr.get_type()->to_string() == dest_var->get_type()->to_string()) {
		emit_getter(&expr, var_loc(dest_var.get()));
		return;
	}

	// Shared<T>, vec2, String, ... are copied as stored (references are not counted in the VM)
	store(dest_var.get(), load(&expr, SLOT_A));
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const UnaryExpression& expr, VarExprPtr dest_var) {
	switch (expr.op) {
		case UnaryExpression::NOT: {
			store(dest_var.get(), generate_not_value(expr));
			break;
		}
		case UnaryExpression::MINUS: {
			auto operand = std::dynamic_pointer_cast<VariableExpression>(expr.expr);
			COMPILER_ASSERT(operand, "operand of - must be a variable");

			TypePtr type = operand->get_type();
			auto primitive = std::dynamic_pointer_cast<PrimitiveType>(type);
			if (!primitive) {
				add_error(expr.source_location, "unary - is only supported for primitive types", Error::ERROR);
				return;
			}

			// r = 0 - a
			Loc a = load(operand.get(), SLOT_A);
			Loc zero = scratch_loc(SLOT_B, type);
			Loc r = scratch_loc(SLOT_RESULT, type);

			emit_load_const(zero, std::vector<uint8_t>(type->get_size(), 0));

			vm::Instruction op_code = arithmetic_opcode(primitive->vm_bin_type, vm::BinOp::SUB);
			COMPILER_ASSERT(op_code != vm::Instruction::ERR, "");

			vm::Value2 r_idx = vm::Value2::from(loc_address(PtrReg::D, r));
			vm::Value2 zero_idx = vm::Value2::from(loc_address(PtrReg::A, zero));
			vm::Value2 a_idx = vm::Value2::from(loc_address(PtrReg::B, a));

			append(op_code, { r_idx.v[0].u8, r_idx.v[1].u8, zero_idx.v[0].u8, zero_idx.v[1].u8, a_idx.v[0].u8, a_idx.v[1].u8 });
			reset_pointers();

			store(dest_var.get(), r);
			break;
		}
		default:
			add_error(expr.source_location, "unknown unary operator", Error::ERROR);
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(
		const BinaryExpression &binary_expr,
		VarExprPtr dest_var) {
	COMPILER_ASSERT(dest_var, "no destination variable");

	auto left_op = std::dynamic_pointer_cast<VariableExpression>(binary_expr.left);
	auto right_op = std::dynamic_pointer_cast<VariableExpression>(binary_expr.right);
	COMPILER_ASSERT(left_op && right_op, "binary operands must be variables");

	if (left_op->get_type()->get_kind() != Type::PRIMITIVE) {
		generate_operator_call(binary_expr, dest_var);
		return;
	}

	if (is_comparison(binary_expr.op)) {
		store(dest_var.get(), generate_compare_value(binary_expr));
		return;
	}

	if (binary_expr.op == vm::BinOp::AND || binary_expr.op == vm::BinOp::OR) {
		store(dest_var.get(), generate_logic_value(binary_expr));
		return;
	}

	// arithmetic in the common type of both operands
	TypePtr type = PrimitiveType::common_type(left_op->get_type(), right_op->get_type());
	auto primitive = std::dynamic_pointer_cast<PrimitiveType>(type);
	COMPILER_ASSERT(primitive, "arithmetic on non-primitive type " + type->to_string());

	vm::Instruction op_code = arithmetic_opcode(primitive->vm_bin_type, binary_expr.op);
	if (op_code == vm::Instruction::ERR) {
		add_error(binary_expr.source_location, "operator not supported for " + type->to_string(), Error::ERROR);
		return;
	}

	Loc a = load_as(left_op.get(), type, SLOT_A);
	Loc b = load_as(right_op.get(), type, SLOT_B);

	// straight into the destination if it is a plain variable of that type
	auto dest_primitive = std::dynamic_pointer_cast<PrimitiveType>(dest_var->get_type());
	const bool direct = !is_native_var(dest_var.get()) && dest_primitive
			&& dest_primitive->vm_bin_type == primitive->vm_bin_type
			&& dest_primitive->get_size() == primitive->get_size();

	Loc r = direct ? var_loc(dest_var.get()) : scratch_loc(SLOT_RESULT, type);

	vm::Value2 r_idx = vm::Value2::from(loc_address(PtrReg::D, r));
	vm::Value2 a_idx = vm::Value2::from(loc_address(PtrReg::A, a));
	vm::Value2 b_idx = vm::Value2::from(loc_address(PtrReg::B, b));

	append(op_code, { r_idx.v[0].u8, r_idx.v[1].u8, a_idx.v[0].u8, a_idx.v[1].u8, b_idx.v[0].u8, b_idx.v[1].u8 });
	reset_pointers();

	if (!direct) {
		store(dest_var.get(), r);
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(
		const LoadConstExpression &expr,
		VarExprPtr dest_var) {
	TypePtr dest_type = dest_var->get_type();
	TypePtr const_type = expr.get_type();
	COMPILER_ASSERT(!!dest_type, "no dest type");
	if (dest_type->get_size() == 0) return;

	auto dest_primitive = std::dynamic_pointer_cast<PrimitiveType>(dest_type);
	auto const_primitive = std::dynamic_pointer_cast<PrimitiveType>(const_type);

	const bool same_type = dest_primitive && const_primitive
			&& dest_primitive->vm_bin_type == const_primitive->vm_bin_type
			&& dest_primitive->get_size() == const_primitive->get_size();

	// the constant in its own type
	TypePtr load_type = (dest_primitive && const_primitive) ? const_type : dest_type;
	size_t size = load_type->get_size();
	COMPILER_ASSERT(const_type->get_size() >= size, "");

	std::vector<uint8_t> bytes;
	vm::Value* v = expr.eval_constexpr();
	for (size_t i = 0; i < size; ++i) {
		bytes.push_back(v[i].u8);
	}

	if (!is_native_var(dest_var.get()) && (same_type || !dest_primitive || !const_primitive)) {
		emit_load_const(var_loc(dest_var.get()), bytes);
	} else {
		// different primitive type (e.g. float literal -> f32) or native property:
		// load into scratch, then convert / set
		Loc tmp = scratch_loc(SLOT_RESULT, load_type);
		emit_load_const(tmp, bytes);
		store(dest_var.get(), tmp);
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(
		const CallExpression& expr,
		VarExprPtr dest_var) {
	if(expr.is_unresolved_symbol()) {
		add_error(expr.source_location, "function is unresolved symbol", Error::ERROR);
		return;
	}

	if (!dest_var) {
		// no destination: the return value is discarded
		COMPILER_ASSERT(!expr.f->is_constructor, "constructor call without destination");
		generate_call(expr, scratch_loc(SLOT_DISCARD, PrimitiveType::TYPE_VOID));
	} else if (is_native_var(dest_var.get())) {
		// native property: call into scratch, then the setter
		Loc tmp = scratch_loc(SLOT_RESULT, dest_var->get_type());
		generate_call(expr, tmp);
		emit_setter(dest_var.get(), tmp);
	} else {
		generate_call(expr, var_loc(dest_var.get()));
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_call(const CallExpression& expr, const Loc& ret) {
	// Allocate if shared (MAKE_SHARED_RAW addresses the Shared slot through ap)
	if (expr.f->is_constructor && ret.type->is_pointer_type()) {
		Type& type = ret.type->get_inner_type();

		size_t object_size = type.get_size();

		// AUPL classes: size of the member layout
		if (auto* class_type = dynamic_cast<ClassType*>(&type); class_type && !class_type->class_bind) {
			auto cls = symbol_table.classes.find(class_type->name);
			COMPILER_ASSERT(cls != symbol_table.classes.end(), "unknown class " + class_type->name);
			object_size = cls->second->scope->size;
		}

		vm::Value2 shared_offset = vm::Value2::from(loc_address(PtrReg::A, ret));
		vm::Value2 size = vm::Value2::from(object_size);

		append(
			vm::Instruction::MAKE_SHARED_RAW,
			{
				shared_offset.v[0].u8, shared_offset.v[1].u8,
				size.v[0].u8, size.v[1].u8
			}
		);

		reset_pointers();
	}

	std::vector<VarExprPtr> args;

	for (const ExprPtr& arg : expr.arguments) {
		auto arg_var_expr = std::dynamic_pointer_cast<VariableExpression>(arg);
		COMPILER_ASSERT(arg_var_expr, "call arguments must be variables");
		args.push_back(arg_var_expr);
	}

	auto param_type = [&](size_t i) -> TypePtr {
		if (i < expr.f->parameters.size()) {
			return expr.f->parameters[i]->type;
		}
		return args[i]->get_type();
	};

	// the object a method is called on
	std::optional<Loc> obj;

	if (expr.obj_expr
			&& expr.obj_expr->get_type()->get_kind() != Type::STATIC_CLASS) {
		auto obj_var_expr = std::dynamic_pointer_cast<VariableExpression>(expr.obj_expr);
		COMPILER_ASSERT(obj_var_expr, "call object must be a variable");
		obj = load(obj_var_expr.get(), SLOT_B);
	} else if (expr.f->is_constructor) {
		// constructors construct into the destination
		obj = ret;
	}

	if (expr.f->method_pair) {
		const vm::MethodPair& method_pair = *expr.f->method_pair;

		std::vector<std::pair<Loc, TypePtr>> native_args;
		for (size_t i = 0; i < args.size(); ++i) {
			native_args.push_back({ var_loc(args[i].get()), param_type(i) });
		}

		emit_native_call(method_pair.class_id, method_pair.method_id, obj ? &*obj : nullptr, native_args, ret);
	} else {
		// the callee's frame starts after the call header; write `this` and the
		// arguments straight into its parameter slots
		const ScopePtr& callee_scope = expr.f->scope;
		const size_t callee_fp = outgoing_offset() + CALL_HEADER_SIZE;

		if (obj) {
			COMPILER_ASSERT(callee_scope->variable_indices.contains("this"), "callee has no `this`");
			emit_copy(fp_loc(callee_fp + callee_scope->variable_indices.at("this"), obj->type), *obj, sizeof(void*));
		}

		COMPILER_ASSERT(args.size() == expr.f->parameters.size(), "wrong argument count for " + expr.f->name);

		for (size_t i = 0; i < args.size(); ++i) {
			const std::string& param_name = expr.f->parameters[i]->name;
			COMPILER_ASSERT(callee_scope->variable_indices.contains(param_name), "parameter not in callee frame: " + param_name);
			emit_argument(callee_fp + callee_scope->variable_indices.at(param_name), var_loc(args[i].get()), param_type(i));
		}

		// CALL: ret via dp
		auto func_address = vm::Value4::from(expr.f->scope->starting_address);
		vm::Value2 args_address = vm::Value2::from(outgoing_offset());
		vm::Value2 ret_address = vm::Value2::from(loc_address(PtrReg::D, ret));

		append(
			vm::Instruction::CALL,
			{
				func_address.v[0].u8, func_address.v[1].u8, func_address.v[2].u8, func_address.v[3].u8,
				args_address.v[0].u8, args_address.v[1].u8,
				ret_address.v[0].u8, ret_address.v[1].u8
			}
		);

		// RET leaves dp / ap / bp at the caller's fp
		forget_pointers();
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_operator_call(const BinaryExpression& expr, VarExprPtr dest_var) {
	static const std::map<BinaryExpression::OPERATOR, std::string> OPERATOR_NAMES = {
		{ BinaryExpression::OPERATOR::ADD, "operator+" },
		{ BinaryExpression::OPERATOR::SUB, "operator-" },
		{ BinaryExpression::OPERATOR::MUL, "operator*" },
		{ BinaryExpression::OPERATOR::DIV, "operator/" },
		{ BinaryExpression::OPERATOR::MOD, "operator%" },
		{ BinaryExpression::OPERATOR::EQ, "operator==" },
		{ BinaryExpression::OPERATOR::NEQ, "operator!=" },
		{ BinaryExpression::OPERATOR::LT, "operator<" },
		{ BinaryExpression::OPERATOR::GT, "operator>" },
		{ BinaryExpression::OPERATOR::LE, "operator<=" },
		{ BinaryExpression::OPERATOR::GE, "operator>=" },
	};

	TypePtr left_type = expr.left->get_type();
	auto class_type = std::dynamic_pointer_cast<ClassType>(left_type);

	auto op_name = OPERATOR_NAMES.find(expr.op);

	if (!class_type || !class_type->class_bind || op_name == OPERATOR_NAMES.end()) {
		add_error(expr.source_location, "binary operator not supported for type " + left_type->to_string(), Error::ERROR);
		return;
	}

	// pick the binary overload whose parameter matches the right operand
	const std::string right_type = expr.right->get_type()->to_string();
	const vm::MethodPair* method = nullptr;

	for (const vm::MethodPair& m : class_type->class_bind->methods) {
		if (m.name != op_name->second || m.arg_count != 1) continue;

		if (!method || m.arg_types[0].find(right_type) != std::string::npos) {
			method = &m;
		}
	}

	if (!method) {
		add_error(expr.source_location, "no " + op_name->second + " for type " + left_type->to_string(), Error::ERROR);
		return;
	}

	FuncPtr f = FunctionSymbol::create(const_cast<vm::MethodPair&>(*method));
	CallExpression call(f, { expr.right }, expr.left);
	call.source_location = expr.source_location;

	generate_bytecode(call, dest_var);
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const TupleExpression& expr, VarExprPtr dest_var) {
	if (is_native_var(dest_var.get())) {
		add_error(expr.source_location, "tuples can not be stored in native properties", Error::ERROR);
		return;
	}

	// elements one after another
	size_t offset = 0;

	for (const ExprPtr& element : expr.expressions) {
		auto element_var = std::dynamic_pointer_cast<VariableExpression>(element);
		COMPILER_ASSERT(element_var, "tuple elements must be variables");

		TypePtr type = element_var->get_type();
		emit_copy(Loc{ dest_var.get(), offset, type }, load(element_var.get(), SLOT_A), type->get_size());
		offset += type->get_size();
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const NodeCompositionExpression& expr, VarExprPtr dest_var) {
	// \Node(args) { a, b } == Node(args) followed by add_child(a), add_child(b)
	auto node_var = std::dynamic_pointer_cast<VariableExpression>(expr.constructor_call_expr);
	auto content_var = std::dynamic_pointer_cast<VariableExpression>(expr.content_tuple_expr);
	COMPILER_ASSERT(node_var && content_var, "node composition parts must be variables");

	auto tuple_type = std::dynamic_pointer_cast<TupleType>(content_var->get_type());
	COMPILER_ASSERT(tuple_type, "node composition content must be a tuple");

	auto node_type = symbol_table.native_types.find("Node");
	COMPILER_ASSERT(node_type != symbol_table.native_types.end(), "no native Node class");

	const vm::MethodPair* add_child = nullptr;
	for (const vm::MethodPair& m : node_type->second->class_bind->methods) {
		if (m.name == "add_child") add_child = &m;
	}
	COMPILER_ASSERT(add_child, "Node has no add_child");

	store(dest_var.get(), load(node_var.get(), SLOT_A));

	Loc node = var_loc(dest_var.get());
	size_t offset = 0;

	for (const TypePtr& type : tuple_type->types) {
		Loc child{ content_var.get(), offset, type };
		emit_native_call(add_child->class_id, add_child->method_id, &node, { { child, type } },
				scratch_loc(SLOT_DISCARD, PrimitiveType::TYPE_VOID));
		offset += type->get_size();
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const StringLiteralExpression &expr, VarExprPtr dest_var) {
	vm::Value2 string_pos;
	if constexpr(size_only) {
		string_pos = vm::Value2::from(0);
	} else {
		string_pos = vm::Value2::from(result.const_memory.size());
		for (char c : expr.value) {
			result.const_memory.emplace_back(vm::Value::from(c));
		}
		result.const_memory.emplace_back(vm::Value::from<uint8_t>(0));
	}

	// LOAD_STRING constructs a String in place
	Loc dest = is_native_var(dest_var.get()) ? scratch_loc(SLOT_RESULT, dest_var->get_type()) : var_loc(dest_var.get());

	vm::Value2 dest_idx = vm::Value2::from(loc_address(PtrReg::D, dest));

	append(
		vm::Instruction::LOAD_STRING,
		{
			dest_idx.v[0].u8, dest_idx.v[1].u8,
			string_pos.v[0].u8, string_pos.v[1].u8
		}
	);

	reset_pointers();

	if (is_native_var(dest_var.get())) {
		emit_setter(dest_var.get(), dest);
	}
}

} // namespace cmp
