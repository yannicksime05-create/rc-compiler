#ifndef CPP_GENERATOR_H
#define CPP_GENERATOR_H

#include <string>
#include <sstream>
#include "ast.h"
#include "flags.h"

using TT = TokenType;

class CppGenerator : public Visitor {
    std::ostringstream out;
    int indent_level = 0;
    static const int TAB = 4;
    const TranslationFlags& flags;

    //We need this when a string is being passed as a parameter to a function, so that we translate it to std::string& instead of std::string.
    bool is_function_parameter = false;

    //This currently serves to prevent 'for(int i = 0; ...)' from being translated to 'for(int i = 0;\n ...)'.
    bool need_newline = true;

    bool is_rangefor = false;

    void indent() {
        for(int i = 0; i < indent_level; ++i) out << " ";
    }

    bool print_as_char(const Expr *e) {
        const Type *t = e ? e->resolved_type : nullptr;
        if(t && t->kind == TypeKind::AUTO) t = static_cast<const AutoType*>(t)->resolved;
        if(!t || t->kind != TypeKind::BUILTIN) return false;

        BuiltinType::Types b = static_cast<const BuiltinType*>(t)->builtin;
        return b == BuiltinType::Types::INT8 || b == BuiltinType::Types::UINT8;
    }

    std::string map_type(const TypeSpecifier& t) {
        std::string s;
        for(const std::string& q : t.qualifiers) {
            s += q;
            s += " ";
        }

        bool is_vector = false;
        if(!t.dimension.empty()) {
            is_vector = true;

            for(size_t i = 0; i < t.dimension.size(); ++i)  s += "std::array<";
        }

        switch(t.type_name.type) {
//            case TT::KW_ANY:        s += "std::any";        break;
            case TT::KW_AUTO:       s += "auto";            break;
            case TT::KW_BOOL:       s += "bool";            break;
            case TT::KW_BYTE:       s += "int8_t";          break;
            case TT::KW_CHAR:       s += "char";            break;
            case TT::KW_DOUBLE:     s += "double";          break;
            case TT::KW_FLOAT:      s += "float";           break;
            case TT::KW_INT:        s += "int";             break;
            case TT::KW_LONG:       s += "long long";       break;
//            case TT::KW_QUAD:       s += "";                break;
            case TT::KW_SHORT:      s += "short";           break;
            case TT::KW_STRING: {
                if(is_function_parameter)
                    s += "std::string&";
                else
                    s += "std::string";

                break;
            }
            case TT::KW_UBYTE:      s += "uint8_t";         break;
            case TT::KW_UINT:       s += "uint32_t";        break;
            case TT::KW_USHORT:     s += "uint16_t";        break;
            case TT::KW_ULONG:      s += "uint64_t";        break;
            case TT::KW_VOID:       s += "void";            break;
            default:                s += t.type_name.value; break;
        }

        if(is_vector) {
            std::stringstream tmp;

            for(size_t i = t.dimension.size(); i > 0; --i) tmp << ", " << t.dimension[i-1] << ">";

            s += tmp.str();
        }

//        std::cout << "CppGenerator: mapped type = " << s << "\n";
        return s;
    }

    void translate_function_prototype(const FunctionPrototype *proto, bool with_defaults) {
        out << map_type(proto->return_type) << " " << proto->function_name.value << "(";
        is_function_parameter = true;
        for(size_t i = 0; i < proto->parameters.size(); ++i) {
            Parameter *p = proto->parameters[i];

            out << map_type(p->type_name) << " " << p->parameter_name.value;
            if(with_defaults && p->default_value) {
                out << " = ";
                p->default_value->accept(*this);
            }

            if(i + 1 < proto->parameters.size()) out << ", ";
        }
        is_function_parameter = false;
        out << ")";
    }

public:
    CppGenerator(const TranslationFlags& f) : flags(f) {}

    std::string generate(Program& p) {
//        out.str("");
        out << "#include <iostream>\n";

        if(flags.need_cstdint)          out << "#include <cstdint>\n";
        if(flags.need_array)            out << "#include <array>\n";
        if(flags.need_string_overloads) out << "#include \"include/string_overloads.h\"\n";

        out << "\n";
        visit(p);
        return out.str();
    }

    void visit(Program& p) override;

    void visit(BoolExpr& e) override;
    void visit(IntNumberExpr& e) override;
    void visit(DecimalNumberExpr& e) override;
    void visit(CharExpr& e) override;
    void visit(StringExpr& e) override;
    void visit(ArrayLiteralExpr& e) override;
    void visit(IdentifierExpr& e) override;
    void visit(BinaryExpr& e) override;
    void visit(UnaryExpr& e) override;
    void visit(AssignmentExpr& e) override;
    void visit(ConditionalExpr& e) override;
    void visit(CallExpr& e) override;
    void visit(MemberAccessExpr& e) override;
    void visit(SubscriptExpr& e) override;
    void visit(SequenceExpr& e) override;

    void visit(VariableDecl& d) override;
    void visit(FunctionDecl& d) override;

    void visit(CompoundStmt& s) override;
    void visit(ExpressionStmt& s) override;
    void visit(DeclarationStmt& s) override;
    void visit(IfStmt& s) override;
    void visit(SwitchStmt& s) override;
    void visit(WhileStmt& s) override;
    void visit(DoWhileStmt& s) override;
    void visit(ForStmt& s) override;
    void visit(RangeForStmt& s) override;
    void visit(ReturnStmt& s) override;
    void visit(PrintStmt& s) override;
    void visit(BreakStmt& s) override;
    void visit(ContinueStmt& s) override;

};

#endif // CPP_GENERATOR_H
