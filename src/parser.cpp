#include <sstream>
#include "parser.h"

Precedence Parser::get_precedence(TokenType t) {
    switch(t) {
        default:                            return Precedence::PREC_NONE;
        case TT::COMMA:                     return Precedence::PREC_COMMA;

        case TT::ASSIGN:
        case TT::MOD_ASSIGN:
        case TT::STAR_ASSIGN:
        case TT::PLUS_ASSIGN:
        case TT::MINUS_ASSIGN:
        case TT::SLASH_ASSIGN:
        case TT::BIT_OR_ASSIGN:
        case TT::BIT_AND_ASSIGN:
        case TT::BIT_XOR_ASSIGN:
        case TT::LEFT_SHIFT_ASSIGN:
        case TT::RIGHT_SHIFT_ASSIGN:        return Precedence::PREC_ASSIGNMENT;

        case TT::CONDITIONAL:               return Precedence::PREC_CONDITIONAL;
        case TT::OR:                        return Precedence::PREC_LOGICAL_OR;
        case TT::AND:                       return Precedence::PREC_LOGICAL_AND;

        case TT::BIT_OR:                    return Precedence::PREC_BIT_OR;
        case TT::BIT_XOR:                   return Precedence::PREC_BIT_XOR;
        case TT::BIT_AND:                   return Precedence::PREC_BIT_AND;

        case TT::EQUAL:
        case TT::NOT_EQUAL:                 return Precedence::PREC_EQUALITY;

        case TT::LESS:
        case TT::GREATER:
        case TT::LESS_EQUAL:
        case TT::GREATER_EQUAL:             return Precedence::PREC_COMPARISON;

        case TT::LEFT_SHIFT:
        case TT::RIGHT_SHIFT:               return Precedence::PREC_SHIFT;

        case TT::PLUS:
        case TT::MINUS:                     return Precedence::PREC_TERM;

        case TT::MOD:
        case TT::STAR:
        case TT::SLASH:                     return Precedence::PREC_FACTOR;

        case TT::BIT_NOT:                   return Precedence::PREC_PREFIX;

        case TT::DOT:
        case TT::LPAREN:
        case TT::LBRACKET:
        case TT::INCREMENT:
        case TT::DECREMENT:               return Precedence::PREC_POSTFIX;
    }
}

bool Parser::is_right_associative(TokenType t) {
    switch(t) {
        case TT::ASSIGN:
        case TT::MOD_ASSIGN:
        case TT::STAR_ASSIGN:
        case TT::PLUS_ASSIGN:
        case TT::MINUS_ASSIGN:
        case TT::SLASH_ASSIGN:
        case TT::BIT_OR_ASSIGN:
        case TT::BIT_AND_ASSIGN:
        case TT::BIT_XOR_ASSIGN:
        case TT::LEFT_SHIFT_ASSIGN:
        case TT::RIGHT_SHIFT_ASSIGN:
        case TT::CONDITIONAL:
            return true;

        default:
            return false;
    }
}

bool Parser::is_postfix_operator(TokenType t) {
    switch(t) {
        case TT::LPAREN:
        case TT::LBRACKET:
        case TT::DOT:
        case TT::INCREMENT:
        case TT::DECREMENT:
            return true;
        default:
            return false;
    }
}

Expr *Parser::parseExpression(Precedence mbp) {
    Expr *lhs = parse_primary();

    while(true) {
        TokenType t = current().type;
        Precedence lbp = get_precedence(t);
        if(lbp < mbp) break;

        Precedence rbp = static_cast<Precedence>( lbp + (is_right_associative(t) ? -1 : 1) );
//        std::cout << "op: " << current().value << " lbp: " << lbp << ", rbp: " << rbp << ", min_bp: " << mbp  << std::endl;

        if( is_postfix_operator(t) ) {
            lhs = parse_postfix(lhs);
            continue;
        }

        if(t == TT::CONDITIONAL) {
            get();
            Expr *then_expr = parseExpression();
            expect(TT::COLON, "expected ':' in ternary operator");
            Expr *else_expr = parseExpression(Precedence::PREC_CONDITIONAL);
            lhs = new ConditionalExpr(lhs, then_expr, else_expr);
            continue;
        }

        Token op = get();

        Expr *rhs = parseExpression(rbp);

        if(lbp == Precedence::PREC_ASSIGNMENT)                      lhs = new AssignmentExpr(lhs, op, rhs);
        else if(lbp == Precedence::PREC_COMMA) {
            if(lhs->node_type != ASTNodeType::SEQUENCE_EXPR_NODE)   lhs = new SequenceExpr( {lhs, rhs} );
            else {
                SequenceExpr *tmp = static_cast<SequenceExpr*>(lhs);
                tmp->expressions.push_back(rhs);
                lhs = tmp;
                tmp = nullptr;
            }
        }
        else                                                        lhs = new BinaryExpr(lhs, op, rhs);

    }

    return lhs;
}

//NUD
Expr *Parser::parse_primary() {
    switch(current().type) {
        case TT::IDENTIFIER:    return new IdentifierExpr( get() );

        case TT::INTEGER: {
            Token tok = get();
            try{
                return new IntNumberExpr( tok );
            }
            catch(const std::out_of_range&) {
                throw ParseError(tok.range, "integer literal is too large");
            }
        }
        case TT::FLOAT:         return new DecimalNumberExpr( get() );
        case TT::STRING:        return new StringExpr( get() );
        case TT::CHAR:          return new CharExpr( get() );

        case TT::KW_TRUE:
        case TT::KW_FALSE:      return new BoolExpr( get() );

        case TT::LBRACKET: {
            Token s = get();
            std::vector<Expr *> elems;
            if(!is(TT::RBRACKET)) {
                elems.push_back(parseExpression(Precedence::PREC_ASSIGNMENT));
                while(is(TT::COMMA)) {
                    get();
                    elems.push_back(parseExpression(Precedence::PREC_ASSIGNMENT));
                }
            }
            expect(TT::RBRACKET, "expected closing ']' after array literal");
            return new ArrayLiteralExpr(elems, s, previous());
        }

        case TT::MINUS:
        case TT::NOT:
        case TT::BIT_NOT:
        case TT::INCREMENT:
        case TT::DECREMENT: {
            Token op = get();
            return new UnaryExpr(op, parseExpression(Precedence::PREC_PREFIX));
        }

        case TT::LPAREN: {
            get();
            Expr *e = parseExpression();
            expect(TT::RPAREN, "expected closing ')' after expression");
            e->parenthesized = true;
            return e;
        }
        default:
            error("expected primary-expression");
    }

    // Removes c++'s warning: control reaches end of non-void function
    return nullptr;
}

Expr *Parser::parse_postfix(Expr *lhs) {
    if( is(TT::LPAREN) ) {
        get();
        std::vector<Expr *> args;

        if( !is(TT::RPAREN) ) {
            args.push_back(parseExpression(Precedence::PREC_ASSIGNMENT));
            while( is(TT::COMMA) ) {
                get();
                args.push_back(parseExpression(Precedence::PREC_ASSIGNMENT));
            }
        }

        expect(TT::RPAREN, "expected ')' after argument list");
        lhs = new CallExpr(lhs, args, previous());
    }
    else if( is(TT::LBRACKET) ) {
        get();
        std::vector<Expr *> indices;

        indices.push_back(parseExpression(Precedence::PREC_ASSIGNMENT));
        while( is(TT::COMMA) ) {
            get();
            indices.push_back(parseExpression(Precedence::PREC_ASSIGNMENT));
        }

        expect(TT::RBRACKET, "expected closing ']' to complete subscript expression");
        lhs = new SubscriptExpr(lhs, indices, previous());
    }
    else if( is(TT::DOT) ) {
        get();
        expect(TT::IDENTIFIER, "expected identifier for member expression");

        lhs = new MemberAccessExpr(lhs, previous());
    }
    else if( is(TT::INCREMENT) || is(TT::DECREMENT) ) {
        lhs = new UnaryExpr(get(), lhs, false);
    }

    return lhs;
}








Decl *Parser::parse_top_level_declaration() {
    if( !starts_declaration() ) throw ParseError(current().range, "only declarations are allowed in the global scope");

    return parseDeclaration();
}

Decl *Parser::parseDeclaration(bool at_file_scope) {
    switch(current().type) {
        default:
            if( starts_variable_declaration() ) return parse_variable_declaration();

            if(!at_file_scope) throw ParseError(current().range, "functions can only be declared at file scope");

            return parse_function_declaration();
    }

}

bool Parser::starts_variable_declaration(bool in_rangefor) {
    size_t i = pos;
    if(i < tokens.size() && tokens[i].type == TT::KW_CONST) ++i;

    if(i < tokens.size() && (is_primitive_type(i) || tokens[i].type == TT::IDENTIFIER)) ++i;
    else return false;

    if(!in_rangefor && i < tokens.size() && tokens[i].type == TT::LBRACKET) return true;

    if(i < tokens.size() && tokens[i].type == TT::IDENTIFIER) ++i;
    else return false;

    return i < tokens.size() && (in_rangefor ? tokens[i].type == TT::COLON : tokens[i].type != TT::LPAREN);
}

TypeSpecifier Parser::parse_type_specifier() {
    std::vector<std::string> qualifiers;
    while( is(TT::KW_CONST) ) qualifiers.push_back(get().value);

    if( !is_primitive_type(pos) && !is(TT::IDENTIFIER) ) error("expected type name");

    Token base_type = get();

    //int[3][4]
    std::vector<int> dimension;
    while( is(TT::LBRACKET) ) {
        get();

        expect(TT::INTEGER, "array size must be an integer literal!");
        dimension.push_back(std::stoi(previous().value));

        expect(TT::RBRACKET, "expected ']' after array size");
    }

    return TypeSpecifier(qualifiers, base_type, dimension);
}

VariableDeclarator *Parser::parse_variable_declarator() {
    expect(TT::IDENTIFIER, "expected variable's name after type specifier");
    Token name = previous();

    Expr *init = nullptr;
    if( is(TT::ASSIGN) ) {
        get();
        init = parseExpression(Precedence::PREC_ASSIGNMENT);
    }

    return new VariableDeclarator(name, init);
}

VariableDecl *Parser::parse_variable_declaration() {
    TypeSpecifier type = parse_type_specifier();

    std::vector<VariableDeclarator *> decls;
    decls.push_back( parse_variable_declarator() );
    while( is(TT::COMMA) ) {
        get();
        decls.push_back( parse_variable_declarator() );
    }
    expect(TT::SEMICOLON, "expected ';' at the end of variable(s) declarations");

    return new VariableDecl(type, decls, previous());
}

Parameter *Parser::parse_function_parameters() {
    TypeSpecifier type = parse_type_specifier();

    expect(TT::IDENTIFIER, "expected parameter's name in function declaration");
    Token name = previous();

    Expr *default_value = nullptr;
    if( is(TT::ASSIGN) ) {
        get();
        default_value = parseExpression(Precedence::PREC_ASSIGNMENT);
    }

    return new Parameter(type, name, default_value);
}

FunctionPrototype *Parser::parse_function_prototype() {
    TypeSpecifier type = parse_type_specifier();

    expect(TT::IDENTIFIER, "expected function's name after type specifier");
    Token name = previous();

    expect(TT::LPAREN, "expected '(' after function's name");

    std::vector<Parameter *> parameters;
    if( !is(TT::RPAREN) ) {
        parameters.push_back(parse_function_parameters());
        while( is(TT::COMMA) ) {
            get();
            parameters.push_back(parse_function_parameters());
        }
    }
    expect(TT::RPAREN, "expected ')' after parameter list");

    return new FunctionPrototype(type, name, parameters);
}

FunctionDecl *Parser::parse_function_declaration() {
    FunctionPrototype *proto = parse_function_prototype();
//    if(!proto) throw ParseError(type.type_name.range, "Missing function's prototype!");

    return new FunctionDecl(proto, parse_compound_statement());
}










Stmt *Parser::parseStatement() {
    switch(current().type) {
        case TT::LBRACE:        return parse_compound_statement();
        case TT::KW_IF:         return parse_if_statement();
        case TT::KW_SWITCH:     return parse_switch_statement();
        case TT::KW_WHILE:      return parse_while_statement();
        case TT::KW_DO:         return parse_do_while_statement();
        case TT::KW_FOR:        return dispatch_for_statements();
        case TT::KW_RETURN:     return parse_return_statement();
        case TT::KW_PRINT:      return parse_print_statement();
        case TT::KW_BREAK:      return parse_break_statement();
        case TT::KW_CONTINUE:   return parse_continue_statement();
        default:
            if( starts_declaration() ) {
                if(!is_compound_statement) throw ParseError(current().range, "declarations are not allowed in a single statement's body, wrap it inside '{ }'");

                return parse_declaration_statement();
            }
            return parse_expression_statement();
    }
}

/**
*   This function is only used by control-flow statements and helps
*   forbid declarations where a single statement is found
*/
Stmt *Parser::parse_sub_statement() {
    // we are already inside a compound statement so
    // we can turn it off
    is_compound_statement = false;
    Stmt *s = parseStatement();
    // we restore the previous state
    is_compound_statement = true;

    return s;
}

CompoundStmt *Parser::parse_compound_statement() {
    expect(TT::LBRACE, "expected '{' to start compound statement");
    Token s = previous();
    is_compound_statement = true;

    std::vector<Stmt *> stmts;
    while( !is(TT::RBRACE) && !is(TT::END_OF_FILE) ) {
        try{
            stmts.push_back(parseStatement());
        }
        catch(const CompileError& e) {
            // Recover inside the block, so one bad statement doesn't throw away the rest of the function.
            diagnostic.error(e);
            synchronize();

            // parse_sub_statement doesn't catch the error thrown by parseStatement, so
            // when an error is effectively thrown, is_compound_statement is never set back to true (because of stack unwinding)
            // so we need to set it back here.
            is_compound_statement = true;
        }
    }

    expect(TT::RBRACE, "expected '}' to end compound statement");
    is_compound_statement = false;
    return new CompoundStmt(stmts, s, previous());
}

ExpressionStmt *Parser::parse_expression_statement() {
    Expr *e = is(TT::SEMICOLON) ? nullptr : parseExpression();
    expect(TT::SEMICOLON, "expected ';' at the end of expression");

    return new ExpressionStmt(e, previous());
}

DeclarationStmt *Parser::parse_declaration_statement() {
    return new DeclarationStmt( parseDeclaration(false) );
}

IfStmt *Parser::parse_if_statement() {
    Token kw = get();
    expect(TT::LPAREN, "expected '(' after keyword if");

    Expr *condition = parseExpression();
    expect(TT::RPAREN, "expected closing ')' for if-statement");

    Stmt *else_stmt = nullptr, *then_stmt = parse_sub_statement();

    if( is(TT::KW_ELSE) ) {
        get();
        else_stmt = parse_sub_statement();
    }

    return new IfStmt(kw, condition, then_stmt, else_stmt);
}

SwitchStmt *Parser::parse_switch_statement() {
    Token kw = get();
    expect(TT::LPAREN, "expected '(' after 'switch'");

    Expr *e = parseExpression();
    expect(TT::RPAREN, "expected ')' after switch expression");

    expect(TT::LBRACE, "expected '{' to start switch body");
    std::vector<CaseClause *> cases;
    while( !is(TT::RBRACE) && !is(TT::END_OF_FILE)  ) {
        if( is(TT::KW_CASE) || is(TT::KW_DEFAULT) )   cases.push_back(parse_case_clause());
        else error("expected case/default keywords inside switch");
    }

    expect(TT::RBRACE, "expected '}' at the end of switch");
    return new SwitchStmt(kw, e, cases, previous());
}

//This allows:
// case a: case b: case c: {}
// case a, b, c: {}
//and
// case a: case b, c: {}        (a combination of first ones)
CaseClause *Parser::parse_case_clause() {
    std::vector<Expr*> exprs;

    while(true) {
        if( is(TT::KW_DEFAULT) ) {
            get();
            expect(TT::COLON, "expected ':' after 'default'");
        }
        else {
            Token kw = get();
            // comma-list form: case a, b, c:
            exprs.push_back(parseExpression(Precedence::PREC_ASSIGNMENT));
            while( is(TT::COMMA) ) {
                get();
                exprs.push_back(parseExpression(Precedence::PREC_ASSIGNMENT));
            }

            expect(TT::COLON, "expected ':' after case label");
        }

        // stacked-keyword form: case a: case b: { ... }
        if( is(TT::KW_CASE) || is(TT::KW_DEFAULT) ) continue;
        break;
    }

    return new CaseClause(exprs, parse_compound_statement());
}

WhileStmt *Parser::parse_while_statement() {
    Token kw = get();
    expect(TT::LPAREN, "expected '(' after 'while'");

    Expr *condition = parseExpression();
    expect(TT::RPAREN, "expected ')' after while expression");

    Stmt *body = parse_sub_statement();
    return new WhileStmt(kw, condition, body);
}

DoWhileStmt *Parser::parse_do_while_statement() {
    Token kw = get();
    Stmt *body = parse_sub_statement();

    expect(TT::KW_WHILE, "expected 'while' after 'do'");
    expect(TT::LPAREN, "expected '(' after 'while'");

    Expr *condition = parseExpression();
    expect(TT::RPAREN, "expected ')' after while expression");

    expect(TT::SEMICOLON, "expected ';' at the end of do..while");
    return new DoWhileStmt(kw, previous(), body, condition);
}

Stmt *Parser::dispatch_for_statements() {
    get();
    expect(TT::LPAREN, "expected '(' after keyword 'for'");

    if( starts_variable_declaration(true) ) return parse_rangefor_statement();
    return parse_for_statement();
}

ForStmt *Parser::parse_for_statement() {
    Token kw = peek(-2);
    Stmt *init = parseStatement();

    Expr *condition = is(TT::SEMICOLON) ? nullptr : parseExpression();
    expect(TT::SEMICOLON, "expected ';' after for-loop condition");

    Expr *incr = is(TT::RPAREN) ? nullptr : parseExpression();
    expect(TT::RPAREN, "expected ')' after for-loop increment");

    Stmt *body = parse_sub_statement();
    return new ForStmt(kw, init, condition, incr, body);
}

VariableDecl *Parser::parse_rangefor_variable() {
    TypeSpecifier type = parse_type_specifier();

    VariableDeclarator *vd = parse_variable_declarator();
    const std::vector<VariableDeclarator*> decl = {vd};

    return new VariableDecl(type, decl);
}

RangeForStmt *Parser::parse_rangefor_statement() {
    VariableDecl *v = parse_rangefor_variable();
    expect(TT::COLON, "expected ':' in range-for statement");

    Expr *range = parseExpression();
    expect(TT::RPAREN, "expected ')' after range-for expression");

    Stmt *body = parse_sub_statement();

    return new RangeForStmt(v, range, body);
}

ReturnStmt *Parser::parse_return_statement() {
    Token kw = get();
    return new ReturnStmt(kw, parse_expression_statement());
}

PrintStmt *Parser::parse_print_statement() {
    Token kw = get();
    expect(TT::LPAREN, "expected '(' after print");

    std::vector<Expr*> exprs;
    if(!is(TT::RPAREN)) {
        exprs.push_back(parseExpression(Precedence::PREC_ASSIGNMENT));
        while(is(TT::COMMA)) {
            get();
            exprs.push_back(parseExpression(Precedence::PREC_ASSIGNMENT));
        }
    }
    expect(TT::RPAREN, "expected ')' after print arguments");
    expect(TT::SEMICOLON, "expected ';' at the end of print statement");

    return new PrintStmt(kw, exprs, previous());
}

BreakStmt *Parser::parse_break_statement() {
    Token loc = get();

    expect(TT::SEMICOLON, "expected ';' after break statement!");
    return new BreakStmt(loc);
}

ContinueStmt *Parser::parse_continue_statement() {
    Token loc = get();

    expect(TT::SEMICOLON, "expected ';' after continue statement!");
    return new ContinueStmt(loc);
}
