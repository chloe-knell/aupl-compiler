#include "binary_op_expression.hpp"
#include "type.hpp"
#include "primitive_type.hpp"
#include "text_color.hpp"

namespace cmp {

std::string BinaryExpression::to_string() const {
#ifdef DEBUG
    return C_PAREN(left->to_string() + " " + operator_to_string() + " " + right->to_string());
#else
    return left->to_string() + " " + operator_to_string() + " " + right->to_string();
#endif
}

std::vector<ExprPtr*> BinaryExpression::get_expressions() {
    return {&left, &right};
}

TypePtr BinaryExpression::get_type() const {
    switch (op) {
        case OPERATOR::EQ:
        case OPERATOR::NEQ:
        case OPERATOR::GT:
        case OPERATOR::LT:
        case OPERATOR::GE:
        case OPERATOR::LE:
        case OPERATOR::AND:
        case OPERATOR::OR:
            return PrimitiveType::TYPE_BOOL;
        default:
            return PrimitiveType::common_type(left->get_type(), right->get_type());
    }
}

bool BinaryExpression::is_constexpr() const {
    return left->is_constexpr() && right->is_constexpr();
}

vm::Value* BinaryExpression::eval_constexpr() const {
    vm::Value8* left_val = reinterpret_cast<vm::Value8*>(left->eval_constexpr());
    vm::Value8* right_val = reinterpret_cast<vm::Value8*>(right->eval_constexpr());

    vm::Value8* result = new vm::Value8();

    switch (op) {
        case OPERATOR::ADD: result->i64 = left_val->i64 + right_val->i64; break;
        case OPERATOR::SUB: result->i64 = left_val->i64 - right_val->i64; break;
        case OPERATOR::MUL: result->i64 = left_val->i64 * right_val->i64; break;
        case OPERATOR::DIV: result->i64 = left_val->i64 / right_val->i64; break;
		default: {
			std::cerr << "Error: Unexpected Binary Expression case!" << std::endl;
			exit(1);
		}
    }

    return reinterpret_cast<vm::Value*>(result);
}

bool BinaryExpression::is_unresolved_symbol() const {
	return left->is_unresolved_symbol() || right->is_unresolved_symbol();
}

}