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
	//   [0, locals)                      variables of all scopes of the function
	//   [locals, locals + RET_SCRATCH)   target for return values nobody uses
	//   [outgoing, ...)                  sp; native call arguments are packed here, a user
	//                                    call puts its 32 byte header here and the callee's
	//                                    frame (parameters first) right after it
	static constexpr size_t RET_SCRATCH_SIZE = 64;
	static constexpr size_t CALL_HEADER_SIZE = 4 * sizeof(void*); // return address, last fp, args, ret

	// bytes the variables need: the deepest end of any variable in the scope tree
	static size_t frame_size(const ScopePtr& scope);
	size_t scratch_offset() const { return frame_size(current_function->scope); }
	size_t outgoing_offset() const { return scratch_offset() + RET_SCRATCH_SIZE; }

	// fp + dest_offset <- src, size bytes
	void emit_copy(size_t dest_offset, const VariableExpression* src, size_t size);
	// fp + dest_offset <- src as an argument for a parameter of type param_type
	// (converts between primitive types, e.g. float literal -> C++ float); returns bytes written
	size_t emit_argument(size_t dest_offset, const VariableExpression* src, const TypePtr& param_type);
	// like adjust_pointer, but for passing the object itself as a native `this`:
	// follows the Shared<T> reference if the variable holds one. Returns the offset to use.
	size_t adjust_pointer_to_object(PtrReg reg, const VariableExpression* v);
	// a op b on class types -> native operator call
	void generate_operator_call(const BinaryExpression& expr, VarExprPtr dest_var);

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
	void visit(NodeCompositionExpression&, VarExprPtr) override { }

	void generate_bytecode(const Expression& expr, VarExprPtr dest_var);
	void generate_bytecode(const VariableExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const UnaryExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const BinaryExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const LoadConstExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const CallExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const TupleExpression& expr, VarExprPtr dest_var);
	void generate_bytecode(const StringLiteralExpression& expr, VarExprPtr dest_var);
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
			vm::Value2 frame_bytes = vm::Value2::from(frame_size(f->scope) + RET_SCRATCH_SIZE);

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
inline void BytecodeGenerator<size_only>::emit_copy(size_t dest_offset, const VariableExpression* src, size_t size) {
	if (size == 0) return;

	vm::Value2 dest = vm::Value2::from(dest_offset);
	vm::Value2 src_idx = vm::Value2::from(src->var->get_index());
	vm::Value2 bytes = vm::Value2::from(size);

	adjust_pointers(nullptr, src, nullptr);

	append(
		vm::Instruction::COPY,
		{
			dest.v[0].u8, dest.v[1].u8,
			src_idx.v[0].u8, src_idx.v[1].u8,
			bytes.v[0].u8, bytes.v[1].u8,
		}
	);

	reset_pointers();
}

template <bool size_only>
inline size_t BytecodeGenerator<size_only>::emit_argument(size_t dest_offset, const VariableExpression* src, const TypePtr& param_type) {
	TypePtr src_type = src->get_type();

	auto src_primitive = std::dynamic_pointer_cast<PrimitiveType>(src_type);
	auto param_primitive = std::dynamic_pointer_cast<PrimitiveType>(param_type);

	if (src_primitive && param_primitive) {
		if (src_primitive->vm_bin_type == param_primitive->vm_bin_type
				&& src_primitive->get_size() == param_primitive->get_size()) {
			emit_copy(dest_offset, src, param_primitive->get_size());
		} else {
			vm::Value2 dest = vm::Value2::from(dest_offset);
			vm::Value2 src_idx = vm::Value2::from(src->var->get_index());

			adjust_pointers(nullptr, src, nullptr);

			append(
				vm::Instruction::CONVERT,
				{
					dest.v[0].u8, dest.v[1].u8,
					src_idx.v[0].u8, src_idx.v[1].u8,
					static_cast<uint8_t>(src_primitive->vm_bin_type),
					static_cast<uint8_t>(param_primitive->vm_bin_type),
				}
			);

			reset_pointers();
		}

		return param_primitive->get_size();
	}

	// non-primitive (vec2, Shared<T>, ...): passed as stored
	emit_copy(dest_offset, src, src_type->get_size());
	return src_type->get_size();
}

template <bool size_only>
inline size_t BytecodeGenerator<size_only>::adjust_pointer_to_object(PtrReg reg, const VariableExpression* v) {
	adjust_pointer(reg, v);

	if (v->get_type()->get_kind() != Type::SHARED) {
		// value type (vec2, ...): the object is the variable itself
		return v->var->get_index();
	}

	// Shared<T>: follow the reference
	static constexpr vm::Instruction TO_OWN_PTR[] = {
		vm::Instruction::SET_DP_TO_D_PTR,
		vm::Instruction::SET_AP_TO_A_PTR,
		vm::Instruction::SET_BP_TO_B_PTR,
	};
	vm::Value2 idx = vm::Value2::from(v->var->get_index());
	append(TO_OWN_PTR[static_cast<size_t>(reg)], { idx.v[0].u8, idx.v[1].u8 });
	(reg == PtrReg::D ? dp_set : (reg == PtrReg::A ? ap_set : bp_set)) = true;

	return 0;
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
		if (native_type->class_ptr) {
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
	if (!stmt.condition) {
		auto addr = vm::Value4::from(stmt.if_label->get_address());

		append(
			vm::Instruction::GOTO,
			{
				addr.v[0].u8,
				addr.v[1].u8,
				addr.v[2].u8,
				addr.v[3].u8,
			}
		);

		return;
	}

	struct ConditionVisitor final : public ExpressionVisitor {
		BytecodeGenerator& self;
		const ConditionalJumpStatement& stmt;

		ConditionVisitor(BytecodeGenerator& self, const ConditionalJumpStatement& stmt)
				: self(self), stmt(stmt) {}

		void visit(Expression&) override { COMPILER_ERR("invalid expression for conditional jump"); }
		void visit(VariableExpression& expr) override {
			auto src = vm::Value2::from(expr.var->get_index());
			auto if_addr = vm::Value4::from(stmt.if_label->get_address());

			self.adjust_pointers(nullptr, &expr, nullptr);

			self.append(
				vm::Instruction::IF_NEQ_CONST_I8,
				{
					src.v[0].u8,
					src.v[1].u8,
					0,
					if_addr.v[0].u8,
					if_addr.v[1].u8,
					if_addr.v[2].u8,
					if_addr.v[3].u8,
				}
			);
			self.forget_pointers();
			
			if (stmt.else_label) {
				auto else_addr = vm::Value4::from(stmt.else_label->get_address());
				
				self.append(
					vm::Instruction::GOTO,
					{
						else_addr.v[0].u8,
						else_addr.v[1].u8,
						else_addr.v[2].u8,
						else_addr.v[3].u8,
					}
				);
			}
		}
		void visit(UnaryExpression&) override { COMPILER_ERR("invalid expression for conditional jump"); }
		void visit(BinaryExpression& expr) override {
			auto left_expr = std::dynamic_pointer_cast<VariableExpression>(expr.left);
			auto right_expr = std::dynamic_pointer_cast<VariableExpression>(expr.right);
			COMPILER_ASSERT(left_expr && right_expr, "conditional jump operands must be variables");
			auto left_var = left_expr->var;
			auto right_var = right_expr->var;
			auto left = vm::Value2::from(static_cast<uint16_t>(left_var->get_index()));
			auto right = vm::Value2::from(static_cast<uint16_t>(right_var->get_index()));
			auto if_addr = vm::Value4::from(stmt.if_label->get_address());

			std::vector<uint8_t> result;

			auto bin_type = std::dynamic_pointer_cast<PrimitiveType>(left_var->type)->vm_bin_type;

			auto instruction = vm::get_binary_opcode(bin_type, expr.op, false);

			BCG_DEBUG_PRINT(left_var->name << " ? " << right_var->name);

			COMPILER_ASSERT(instruction != vm::Instruction::ERR, "");

			self.adjust_pointers(nullptr, left_expr.get(), right_expr.get());

			self.append(
				instruction,
				{
					left.v[0].u8,
					left.v[1].u8,
					right.v[0].u8,
					right.v[1].u8,
					if_addr.v[0].u8,
					if_addr.v[1].u8,
					if_addr.v[2].u8,
					if_addr.v[3].u8,
				}
			);
			self.forget_pointers();

			if (stmt.else_label) {
				auto else_addr = vm::Value4::from(stmt.else_label->get_address());
				self.append(
					vm::Instruction::GOTO,
					{
						else_addr.v[0].u8,
						else_addr.v[1].u8,
						else_addr.v[2].u8,
						else_addr.v[3].u8,
					}
				);
			}
		}
		void visit(LoadConstExpression&) override { COMPILER_ERR("invalid expression for conditional jump"); }
		void visit(CallExpression&) override { COMPILER_ERR("invalid expression for conditional jump"); }
		void visit(TupleExpression&) override { COMPILER_ERR("invalid expression for conditional jump"); }
		void visit(StringLiteralExpression&) override { COMPILER_ERR("invalid expression for conditional jump"); }
		void visit(IndexExpression&) override { COMPILER_ERR("invalid expression for conditional jump"); }
		void visit(NodeCompositionExpression&) override { COMPILER_ERR("invalid expression for conditional jump"); }


	};

	ConditionVisitor condition_visitor(*this, stmt);
	
	stmt.condition->accept(condition_visitor);
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const ReturnStatement& stmt) {
	if (stmt.return_value) {
		auto ret_var_expr = std::dynamic_pointer_cast<VariableExpression>(stmt.return_value);
		COMPILER_ASSERT(ret_var_expr, "return value must be a variable");

		vm::Value2 src = vm::Value2::from(ret_var_expr->var->get_index());
		vm::Value2 size = vm::Value2::from(current_function->return_type->get_size());

		adjust_pointers(nullptr, ret_var_expr.get(), nullptr);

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
	auto right_type = expr.get_type();

	COMPILER_ASSERT(dest_var->var, "no destination variable");

	switch (right_type->get_kind()) {
		case Type::PRIMITIVE: {
			std::shared_ptr<PrimitiveType> right_primitive_type = std::static_pointer_cast<PrimitiveType>(right_type);

			if (expr.var->var_bind) {
				add_error(expr.source_location, "native variables are not supported yet", Error::ERROR);
			} else if (dest_var->var->var_bind) {
				add_error(expr.source_location, "native variables are not supported yet", Error::ERROR);
			} else {
				adjust_pointers(dest_var.get(), &expr, nullptr);

				vm::Value2 dest = vm::Value2::from(dest_var->var->get_index());
				vm::Value2 left = vm::Value2::from(expr.var->get_index());
				//auto right = vm::Value4::from(0);

				vm::Instruction op_code = vm::get_binary_opcode(
					right_primitive_type->vm_bin_type,
					BinaryExpression::OPERATOR::ADD,
					true //has_const
				);

				COMPILER_ASSERT(op_code != vm::Instruction::ERR, "");

				// dest = src + 0, the constant is as wide as the type
				std::vector<uint8_t> args = {
					dest.v[0].u8, dest.v[1].u8,
					left.v[0].u8, left.v[1].u8,
				};
				args.resize(args.size() + vm::OP_SIZES[static_cast<uint8_t>(op_code)].back(), 0);

				append(op_code, std::move(args));

				reset_pointers();
			}

			break;
		}
		case Type::SHARED: {
			if (expr.var->var_bind) {
				add_error(expr.source_location, "native variables are not supported yet", Error::ERROR);
			} else if (dest_var->var->var_bind) {
				add_error(expr.source_location, "native variables are not supported yet", Error::ERROR);
			} else {
				// Shared<T> s1 = s2
				adjust_pointers(nullptr, &expr, dest_var.get());
				
				vm::Value2 dest = vm::Value2::from(dest_var->var->get_index());
				vm::Value2 right = vm::Value2::from(expr.var->get_index());

				append(
					vm::Instruction::CALL_NATIVE,
					{
						1, 0,							// Shared
						0, 0,							// operator=
						dest.v[0].u8, dest.v[1].u8,		// obj
						right.v[0].u8, right.v[1].u8,	// args
						0, 0							// return
					}
				);

				reset_pointers();
			}
			break;
		}
		case Type::CLASS: {
			// value types (vec2, Color, ...) are stored inline
			if (expr.var->var_bind || dest_var->var->var_bind) {
				add_error(expr.source_location, "native variables are not supported yet", Error::ERROR);
				break;
			}

			vm::Value2 dest = vm::Value2::from(dest_var->var->get_index());
			vm::Value2 src = vm::Value2::from(expr.var->get_index());
			vm::Value2 size = vm::Value2::from(right_type->get_size());

			adjust_pointers(dest_var.get(), &expr, nullptr);

			append(
				vm::Instruction::COPY,
				{
					dest.v[0].u8, dest.v[1].u8,
					src.v[0].u8, src.v[1].u8,
					size.v[0].u8, size.v[1].u8,
				}
			);

			reset_pointers();
			break;
		}
		default: {
			add_error(
				expr.source_location,
				"invalid type for var = var: " + right_type->to_string() +
					" kind is: " + std::to_string(right_type->get_kind()),
				Error::ERROR
			);
		}
	}
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const UnaryExpression& expr, VarExprPtr) {
	add_error(expr.source_location, "unary expressions are not supported yet", Error::ERROR);
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(
		const BinaryExpression &binary_expr,
		VarExprPtr dest_var) {
	// check expressions
	COMPILER_ASSERT(binary_expr.left->get_kind() == Expression::VARIABLE, "");
	COMPILER_ASSERT(binary_expr.right->get_kind() == Expression::VARIABLE, "");

	if (binary_expr.left->get_type()->get_kind() != Type::PRIMITIVE) {
		generate_operator_call(binary_expr, dest_var);
		return;
	}
	
	// check types
	COMPILER_ASSERT(dest_var->get_type()->get_kind() == Type::PRIMITIVE, "");
	COMPILER_ASSERT(binary_expr.left->get_type()->get_kind() == Type::PRIMITIVE, "");
	COMPILER_ASSERT(binary_expr.right->get_type()->get_kind() == Type::PRIMITIVE, "");

	auto left_op = std::dynamic_pointer_cast<VariableExpression>(binary_expr.left);
	auto right_op = std::dynamic_pointer_cast<VariableExpression>(binary_expr.right);
	
	auto dest = vm::Value2::from(dest_var->var->get_index());
	auto left = vm::Value2::from(left_op->var->get_index());
	auto right = vm::Value2::from(right_op->var->get_index());
	vm::Instruction op_code;

	//bool has_const = left_op->var->initial_value->is_constexpr() || right_op->var->initial_value->is_constexpr();

	vm::BinType bin_type = std::dynamic_pointer_cast<PrimitiveType>(dest_var->get_type())->vm_bin_type;

	op_code = vm::get_binary_opcode(
		bin_type,
		binary_expr.op,
		false //has_const
	);

	COMPILER_ASSERT(op_code != vm::Instruction::ERR, "");

	adjust_pointers(dest_var.get(), left_op.get(), right_op.get());

	append(
		op_code,
		{
			dest.v[0].u8, dest.v[1].u8,
			left.v[0].u8, left.v[1].u8,
			right.v[0].u8, right.v[1].u8,
		}
	);

	reset_pointers();
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(
		const LoadConstExpression &expr,
		VarExprPtr dest_var) {
	TypePtr dest_type = dest_var->get_type();
	COMPILER_ASSERT(!!dest_type, "no dest type");
	size_t size = dest_type->get_size();
	COMPILER_ASSERT(expr.get_type()->get_size() >= size, "");
	if (size == 0) return;
	
	vm::Instruction op_code;
	switch (size) {
		case 1: op_code = vm::Instruction::LOAD_CONST_1; break;
		case 2: op_code = vm::Instruction::LOAD_CONST_2; break;
		case 4: op_code = vm::Instruction::LOAD_CONST_4; break;
		case 8: op_code = vm::Instruction::LOAD_CONST_8; break;
		case 16: op_code = vm::Instruction::LOAD_CONST_16; break;
		default:
			COMPILER_ERR("invalid size for const expression:\n" + expr.source_location.get_text_as_rect());
			return;
	}

	adjust_pointers(dest_var.get(), nullptr, nullptr);

	std::vector<uint8_t> args;

	if (dest_var->var->var_bind) {
		// TODO: call setter / getter
		add_error(expr.source_location, "native variables are not supported yet (LoadConstExpr)", Error::ERROR);
	} else {
		vm::Value2 dest = vm::Value2::from(dest_var->var->get_index());
		args = { dest.v[0].u8, dest.v[1].u8 };
		
		vm::Value* v = expr.eval_constexpr();
		for (size_t i = 0; i < size; ++i) {
			args.push_back(v[i].u8);
		}

		COMPILER_ASSERT(op_code != vm::Instruction::ERR, "");

		append(op_code, std::move(args));
	}

	reset_pointers();
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(
		const CallExpression& expr,
		VarExprPtr dest_var) {
	if(expr.is_unresolved_symbol()) {
		add_error(expr.source_location, "function is unresolved symbol", Error::ERROR);
		return;
	}

	// no destination: the return value is discarded into the scratch area
	if (dest_var) {
		COMPILER_ASSERT(dest_var->var, "invalid destination variable symbol");
		COMPILER_ASSERT(dest_var->get_type(), "invalid type");
	} else {
		COMPILER_ASSERT(!expr.f->is_constructor, "constructor call without destination");
	}

	// Allocate if shared (MAKE_SHARED_RAW addresses the Shared slot through ap)
	if (dest_var && dest_var->get_type()->is_pointer_type() && expr.f->is_constructor) {
		Type& type = dest_var->get_type()->get_inner_type();

		size_t object_size = type.get_size();

		// AUPL classes: size of the member layout
		if (auto* class_type = dynamic_cast<ClassType*>(&type); class_type && !class_type->class_bind) {
			auto cls = symbol_table.classes.find(class_type->name);
			COMPILER_ASSERT(cls != symbol_table.classes.end(), "unknown class " + class_type->name);
			object_size = cls->second->scope->size;
		}
		
		vm::Value2 shared_offset = vm::Value2::from(dest_var->var->get_index());
		vm::Value2 size = vm::Value2::from(object_size);

		adjust_pointers(nullptr, dest_var.get(), nullptr);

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

	VarExprPtr obj_var_expr;

	if (expr.obj_expr
			&& expr.obj_expr->get_type()->get_kind() != Type::STATIC_CLASS) {
		obj_var_expr = std::dynamic_pointer_cast<VariableExpression>(expr.obj_expr);
		COMPILER_ASSERT(obj_var_expr, "call object must be a variable");
	}

	const size_t outgoing = outgoing_offset();
	vm::Value2 args_address = vm::Value2::from(outgoing);
	vm::Value2 ret_address = vm::Value2::from(dest_var ? dest_var->var->get_index() : scratch_offset());
	
	if (expr.f->method_pair) {
		// CALL_NATIVE: ret via dp, args via ap, obj via bp
		const vm::MethodPair& method_pair = *expr.f->method_pair;

		// natives read their arguments as one packed block
		size_t arg_offset = outgoing;
		for (size_t i = 0; i < args.size(); ++i) {
			arg_offset += emit_argument(arg_offset, args[i].get(), param_type(i));
		}

		vm::Value2 class_id = vm::Value2::from<uint16_t>(method_pair.class_id);
		vm::Value2 method_id = vm::Value2::from<uint16_t>(method_pair.method_id);

		// constructors construct into the destination
		const VariableExpression* obj = method_pair.is_constructor ? dest_var.get() : obj_var_expr.get();

		if (dest_var) adjust_pointer(PtrReg::D, dest_var.get());
		vm::Value2 obj_address = vm::Value2::from(obj ? adjust_pointer_to_object(PtrReg::B, obj) : 0);

		append(
			vm::Instruction::CALL_NATIVE,
			{
				class_id.v[0].u8, class_id.v[1].u8,
				method_id.v[0].u8, method_id.v[1].u8,
				obj_address.v[0].u8, obj_address.v[1].u8,
				args_address.v[0].u8, args_address.v[1].u8,
				ret_address.v[0].u8, ret_address.v[1].u8
			}
		);

		reset_pointers();
	} else {
		// the callee's frame starts after the call header; write `this` and the
		// arguments straight into its parameter slots
		const ScopePtr& callee_scope = expr.f->scope;
		const size_t callee_fp = outgoing + CALL_HEADER_SIZE;

		const VariableExpression* this_src = obj_var_expr ? obj_var_expr.get()
				: (expr.f->is_constructor ? dest_var.get() : nullptr);

		if (this_src) {
			COMPILER_ASSERT(callee_scope->variable_indices.contains("this"), "callee has no `this`");
			emit_copy(callee_fp + callee_scope->variable_indices.at("this"), this_src, sizeof(void*));
		}

		COMPILER_ASSERT(args.size() == expr.f->parameters.size(), "wrong argument count for " + expr.f->name);

		for (size_t i = 0; i < args.size(); ++i) {
			const std::string& param_name = expr.f->parameters[i]->name;
			COMPILER_ASSERT(callee_scope->variable_indices.contains(param_name), "parameter not in callee frame: " + param_name);
			emit_argument(callee_fp + callee_scope->variable_indices.at(param_name), args[i].get(), param_type(i));
		}

		// CALL: ret via dp
		auto func_address = vm::Value4::from(expr.f->scope->starting_address);

		if (dest_var) adjust_pointer(PtrReg::D, dest_var.get());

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
inline void BytecodeGenerator<size_only>::generate_bytecode(const TupleExpression& expr, VarExprPtr) {
	add_error(expr.source_location, "tuple expressions are not supported yet", Error::ERROR);
}

template <bool size_only>
inline void BytecodeGenerator<size_only>::generate_bytecode(const StringLiteralExpression &expr, VarExprPtr dest_var) {
	auto dest = vm::Value2::from(dest_var->var->get_index());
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
	adjust_pointers(dest_var.get(), nullptr, nullptr);

	append(
		vm::Instruction::LOAD_STRING,
		{
			dest.v[0].u8, dest.v[1].u8,
			string_pos.v[0].u8, string_pos.v[1].u8
		}
	);

	reset_pointers();
}

} // namespace cmp
