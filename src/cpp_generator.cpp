#include "cpp_generator.h"

void CppGenerator::visit(Program& p) {
    // Prototypes first, so that functions can be called before their definition.
    for(Decl *d : p.declarations) {
        if(d && d->node_type == ASTNodeType::FUNC_DECL_NODE) {
            const std::string& fn_name = static_cast<FunctionDecl*>(d)->prototype->function_name.value;
            // The main function doesn't need a prototype
            if(fn_name == "main") continue;
            else {
                translate_function_prototype(static_cast<FunctionDecl*>(d)->prototype, true);
                out << ";\n";
            }
        }
    }

    out << "\n";

    for(Decl *d : p.declarations) {
        if(d) d->accept(*this);
    }
}







void CppGenerator::visit(BoolExpr& e) {
    out << (e.value ? "true" : "false");
}

void CppGenerator::visit(IntNumberExpr& e) {
    const std::string& raw = e.raw_value.value;
    const std::string& suffix = e.suffix;

    bool is_octal = false;
    size_t start = 0, n = raw.size() - suffix.size();
    if( raw.size() >= 2 && raw[0] == '0' && std::tolower(raw[1]) == 'o' ) {
        start = 2;
        is_octal = true;
        n -= 2;
    }

    std::string s = raw.substr(start, n);
    if(is_octal) s = "0" + s;
    out << s;

    // c++ doesn't know these suffixes
    if(suffix == "o" || suffix == "s" || suffix == "uo" || suffix == "us") return;

    out << suffix;
}

void CppGenerator::visit(DecimalNumberExpr& e) {
    out << e.raw_value.value;
}

void CppGenerator::visit(CharExpr& e) {
    out << "'" << e.value << "'";
}

void CppGenerator::visit(StringExpr& e) {
    out << "std::string(\"" << e.value << "\")";
}

void CppGenerator::visit(ArrayLiteralExpr& e) {
    out << "{{ ";
    for(size_t i = 0; i < e.elements.size(); ++i) {
        e.elements[i]->accept(*this);
        if(i + 1 < e.elements.size()) out << ", ";
    }
    out << " }}";
}

void CppGenerator::visit(IdentifierExpr& e) {
    out << e.name.value;
}

void CppGenerator::visit(BinaryExpr& e) {
    if(e.parenthesized) out << "(";

    e.left->accept(*this);
    out << " " << e.op.value << " ";
    e.right->accept(*this);

    if(e.parenthesized) out << ")";
}

void CppGenerator::visit(UnaryExpr& e) {
    if(e.parenthesized) out << "(";

    if(e.is_prefix) {
        out << e.op.value;
        e.expr->accept(*this);
    }
    else {
        e.expr->accept(*this);
        out << e.op.value;
    }

    if(e.parenthesized) out << ")";
}

void CppGenerator::visit(AssignmentExpr& e) {
    if(e.parenthesized) out << "(";

    e.target->accept(*this);
    out << " " << e.op.value << " ";
    e.value->accept(*this);

    if(e.parenthesized) out << ")";
}

void CppGenerator::visit(ConditionalExpr& e) {
    if(e.parenthesized) out << "(";

    e.condition->accept(*this);
    out << " ? ";
    e.if_true->accept(*this);
    out << " : ";
    e.if_false->accept(*this);

    if(e.parenthesized) out << ")";
}

void CppGenerator::visit(CallExpr& e) {
    e.callee->accept(*this);
    out << "(";
    for(size_t i = 0; i < e.arguments.size(); ++i) {
        e.arguments[i]->accept(*this);
        if(i + 1 < e.arguments.size()) out << ", ";
    }
    out << ")";
}

void CppGenerator::visit(MemberAccessExpr& e) {
    e.object->accept(*this);
    out << ".";
    if(e.member.value == "length")  out << "size()";
    else                            out << e.member.value;
}

void CppGenerator::visit(SubscriptExpr& e) {
    e.object->accept(*this);
    for(Expr *i : e.indices) {
        out << "[";
        i->accept(*this);
        out << "]";
    }
}

void CppGenerator::visit(SequenceExpr& e) {
    out << "(";
    for(size_t i = 0; i < e.expressions.size(); ++i) {
        e.expressions[i]->accept(*this);
        if(i + 1 < e.expressions.size()) out << ", ";
    }
    out << ")";
}







void CppGenerator::visit(VariableDecl& d) {
    out << map_type(d.declared_type) << " ";
    for(size_t i = 0; i < d.declarations.size(); ++i) {
        VariableDeclarator *vd = d.declarations[i];

        out << vd->variable_name.value;
        if(vd->initializer) {
            out << " = ";
            vd->initializer->accept(*this);
        }
        else {
            if(!is_rangefor) out << "{}";
        }

        if(i + 1 < d.declarations.size()) out << ", ";
    }
    if(!is_rangefor) out << ";";
    if(need_newline) out << "\n";
}

void CppGenerator::visit(FunctionDecl& d) {
    translate_function_prototype(d.prototype, false);       // default values live on the prototype only

    if(d.body) {
        out << " ";
        d.body->accept(*this);
    }
    else out << ";\n";

    out << "\n";
}






void CppGenerator::visit(CompoundStmt& s) {
    out << "{\n";
    indent_level += TAB;
    for(Stmt *st : s.statements) {
        indent();
        if(st) st->accept(*this);
    }
    indent_level -= TAB;
    indent(); out << "}\n";
}

void CppGenerator::visit(ExpressionStmt& s) {
    if(s.expression) s.expression->accept(*this);
    out << ";";
    if(need_newline) out << "\n";
}

void CppGenerator::visit(DeclarationStmt& s) {
    s.declaration->accept(*this);
}

void CppGenerator::visit(IfStmt& s) {
    out << "if(";
    s.condition->accept(*this);
    out << ") ";
    s.then_statement->accept(*this);
    if(s.else_statement) {
        indent(); out << "else ";
        s.else_statement->accept(*this);
    }
}

void CppGenerator::visit(SwitchStmt& s) {
    out << "switch(";
    s.pattern->accept(*this);
    out << ") {\n";
    indent_level += TAB;
    for(CaseClause *c : s.cases) {
        if(c->expressions.empty()) {
            indent();
            out << "default: ";
        }
        else {
            for(Expr *e : c->expressions) {
                indent(); out << "case ";
                if(e) e->accept(*this);
                out << ": ";

                if(e != c->expressions.back()) out << "\n";
            }
        }

        c->body->accept(*this);
    }
    indent_level -= TAB;
    indent(); out << "}\n";
}

void CppGenerator::visit(WhileStmt& s) {
    out << "while(";
    s.condition->accept(*this);
    out << ") ";
    s.body->accept(*this);
}

void CppGenerator::visit(DoWhileStmt& s) {
    out << "do";
    s.body->accept(*this);
    out << "while(";
    s.condition->accept(*this);
    out << ");";
}

void CppGenerator::visit(ForStmt& s) {
    out << "for(";
    //This is either an ExpressionStmt or a DeclarationStmt containing a VariableDecl and in both cases, the semicolon is automatically added, so no need to it here again.
    need_newline = false;
    if(s.initialization) s.initialization->accept(*this);
    need_newline = true;
    if(s.condition) {
        out << " ";
        s.condition->accept(*this);
    }
    //expressinons don't add semicolon on their own so we manually add it.
    out << ";";
    if(s.increment) {
        out << " ";
        s.increment->accept(*this);
    }
    out << ") ";
    s.body->accept(*this);
}

void CppGenerator::visit(RangeForStmt& s) {
    out << "for(";
    need_newline = false;
    is_rangefor = true;
    s.item->accept(*this);
    need_newline = true;
    is_rangefor = false;
    out << " : ";
    s.range_initializer->accept(*this);
    out << ") ";
    s.body->accept(*this);
}

void CppGenerator::visit(ReturnStmt& s) {
    out << "return";
    if(s.expr_stmt) {
        out << " ";
        s.expr_stmt->accept(*this);
    }
}

void CppGenerator::visit(PrintStmt& s) {
    if(s.expressions.empty()) {
        out << "std::cout << \"\";\n";
        return;
    }

    // byte and ubyte values are converted to int so that they print as numbers instead of characters
    auto cast_to_int = [this](Expr *e) {
        if(!e) return;

        bool cast = print_as_char(e);
        if(cast) out << "static_cast<int>(";
        e->accept(*this);
        if(cast) out << ")";
    };

    out << "std::cout";
    if(!s.has_fmt) {
        for(Expr *e : s.expressions) {
            out << " << ";
            cast_to_int(e);
        }

        out << ";\n";
        return;
    }

    const std::string& fmt = static_cast<StringExpr*>(s.expressions[0])->value;
    size_t start = 0, end = fmt.find("{}", start), i = 1;
    int nb_placeholders = s.nb_placeholders;


    while(nb_placeholders) {
        out << " << \"" << fmt.substr(start, end - start) << "\" << ";
        if(s.expressions[i]) cast_to_int(s.expressions[i]);

        start = end + 2;
        end = fmt.find("{}", start);
        --nb_placeholders;
        ++i;
    }
    out << " << \"" << fmt.substr(start) << "\"";

    out << ";\n";
}

void CppGenerator::visit(BreakStmt& s) {
    out << "break;\n";
}

void CppGenerator::visit(ContinueStmt& s) {
    out << "continue;\n";
}
