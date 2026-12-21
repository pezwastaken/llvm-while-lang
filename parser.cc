
#include <iostream>
#include <map>
#include <optional>

static inline Token peek(const Parser& parser) {
    return parser.tokens[parser.pos];
}

static inline Token previous(const Parser& parser) {
    return parser.tokens[parser.pos - 1];
}

static inline bool more(const Parser& parser) {
    return peek(parser).type != END_OF_FILE;
}

static inline Token advance(Parser& parser) {
    if (more(parser)) ++parser.pos;
    return previous(parser);
}

static inline bool check_eq(const Parser& parser, TokenType t) {
    return peek(parser).type == t;
}

static inline bool match(Parser& parser, TokenType t) {
    if (!check_eq(parser, t)) return false;
    advance(parser);
    return true;
}

static inline ExprId push_expr(Parser& p, const Expr& e) {
    return p.ast.add(e);
}

static inline StmtId push_stmt(Parser& p, const Stmt& s) {
    return p.ast.add(s);
}


static std::map<TokenType, i32> bin_op_prec;
static void populate_bin_op_prec() {

    bin_op_prec[TokenType::GREATER] = 10;
    bin_op_prec[TokenType::LESS] = 10;
    bin_op_prec[TokenType::LESS_EQUAL] = 10;
    bin_op_prec[TokenType::GREATER_EQUAL] = 10;
    bin_op_prec[TokenType::EQUAL_EQUAL] = 10;
    bin_op_prec[TokenType::BANG_EQUAL] = 10;

    bin_op_prec[TokenType::PLUS] = 20;
    bin_op_prec[TokenType::MINUS] = 20;
    bin_op_prec[TokenType::STAR] = 40; // highest
}

static i32 get_tok_prec(const Token& tok) {
    if (bin_op_prec.contains(tok.type)) {
        return bin_op_prec[tok.type];
    }
    return -1;
}

static StaticType get_op_type(BinaryOperatorKind kind) {
    switch (kind) {
    case OP_BINARY_ADD:
    case OP_BINARY_DIFF:
    case OP_BINARY_MUL:
    case OP_BINARY_DIV:
        return StaticType::make_no_compound(PrimitiveType::INT);
    case OP_BINARY_EQ:
    case OP_BINARY_NE:
    case OP_BINARY_LT:
    case OP_BINARY_LE:
    case OP_BINARY_GT:
    case OP_BINARY_GE:
    case OP_BINARY_LOG_AND:
    case OP_BINARY_LOG_OR:
        return StaticType::make_no_compound(PrimitiveType::BOOL);
    }

    UNREACHABLE;

}

static ExprId parse_expr(Parser& p, i32 min_prec);

static ExprId parse_fn_call(Parser& p, Token fn_id) {

    // eat the `(`
    (void)advance(p);

    std::vector<ExprId> args {};
    for (;;) {
        Token peeked = peek(p);

        if (peeked.type == COMMA)
            (void)advance(p);

        // done
        if (peeked.type == RIGHT_PAREN) {
            (void)advance(p);
            break;
        }

        ExprId arg = parse_expr(p, 0);
        assert(arg.valid());

        args.push_back(arg);
    }

    Expr e {};
    e.kind = FN_CALL;

    // TODO: lookup function type
    e.type = StaticType::make_no_compound(PrimitiveType::INT);
    e.token = fn_id;
    e.args = std::move(args);

    return push_expr(p, e);
}

static ExprId parse_identifier(Parser& p) {

    // TODO: handle fn calls here,
    // if the next token (after iden) is `(`, parse a fn call

    Token id = advance(p);

    // function call
    if (peek(p).type == TokenType::LEFT_PAREN) {
        return parse_fn_call(p, id);
    }

    Expr e {};
    e.kind = IDENTIFIER_EXPR;
    e.token = id;
    return push_expr(p, e);
}

static ExprId parse_number(Parser& p) {
    Expr e {};
    e.kind = LITERAL_EXPR;
    e.type = StaticType::make_no_compound(PrimitiveType::INT);
    e.token = advance(p);
    e.value.int_value = std::stoi(std::string(e.token.lexeme));
    return push_expr(p, e);
}

static ExprId parse_bool_literal(Parser& p, bool v) {

    Expr e {};
    e.kind = LITERAL_EXPR;
    e.type = StaticType::make_no_compound(PrimitiveType::BOOL);
    e.token = advance(p);
    e.value.bool_value = v;

    return push_expr(p, e);
}

static UnaryOperatorKind to_un_op(TokenType tt) {
    if (tt == MINUS) {
        return OP_UNARY_NEG;
    }
    else {
        assert (tt == BANG);
        return OP_UNARY_LOG_NEG;
    }
}

static ExprId parse_unary(Parser& p) {

    Token un_op = advance(p);
    assert(un_op.type == MINUS || un_op.type == BANG);

    ExprId inner = parse_expr(p, 0);
    assert(inner.valid());

    StaticType expr_type;
    if (un_op.type == MINUS) {
        expr_type = StaticType::make_no_compound(INT);
    }
    else {
        assert(un_op.type == BANG);
        expr_type = StaticType::make_no_compound(BOOL);
    }

    Expr e {};
    e.kind = UNARY_EXPR;
    e.type = expr_type;
    e.token = un_op;
    e.un_op = to_un_op(un_op.type);
    e.args.push_back(inner);

    return push_expr(p, e);
}

static ExprId parse_atom(Parser& p) {

    switch (peek(p).type) {
        case LEFT_PAREN: {
            (void) advance (p);
            ExprId e = parse_expr(p, 0);
            if (!match(p, TokenType::RIGHT_PAREN)) {
                std::cerr << "missing `)`" << std::endl;
                return ExprId {};
            }
            return e;
        }
        case IDENTIFIER: {
            return parse_identifier(p);
        }
        case NUMBER: {
            return parse_number(p);
        }
        case FALSE: {
            return parse_bool_literal(p, false);
        }
        case TRUE: {
            return parse_bool_literal(p, true);
        }
        case MINUS : {
            return parse_unary(p);
        }
        case BANG: {
            return parse_unary(p);
        }
        default:
            return ExprId {};
    }
    return ExprId {};
}


static BinaryOperatorKind to_bin_op(TokenType tt) {
    switch (tt) {
    case MINUS:
        return OP_BINARY_DIFF;
    case PLUS:
        return OP_BINARY_ADD;
    case SLASH:
        return OP_BINARY_DIV;
    case STAR:
        return OP_BINARY_MUL;
    case BANG_EQUAL:
        return OP_BINARY_NE;
    case EQUAL_EQUAL:
        return OP_BINARY_EQ;
    case GREATER:
        return OP_BINARY_GT;
    case GREATER_EQUAL:
        return OP_BINARY_GE;
    case LESS:
        return OP_BINARY_LT;
    case LESS_EQUAL:
        return OP_BINARY_LE;
    default:
        UNREACHABLE;
    }
}


static ExprId parse_expr(Parser& p, i32 min_prec) {

    ExprId lhs = parse_atom(p);
    if (!lhs.valid()) return ExprId {};

    while (true) {
        Token bin_op = peek(p);
        i32 cur_prec = get_tok_prec(bin_op);

        if (cur_prec < min_prec) {
            return lhs;
        }

        advance(p);
        ExprId rhs = parse_expr(p, cur_prec + 1);
        if (!rhs.valid())
            return ExprId {};

        Expr e {};
        e.token = bin_op;
        e.kind = ExprKind::BINARY_EXPR;
        e.bin_op = to_bin_op(bin_op.type);
        e.args = {lhs, rhs};
        e.type = get_op_type(e.bin_op);

        lhs = push_expr(p, e);
    }

}

static StmtId parse_stmt(Parser& p);

static StmtId parse_block(Parser& p) {

    // eat the `{`
    Token open_block_tok = advance(p);
    assert(open_block_tok.type == TokenType::LEFT_BRACE);

    Block b {};

    while (!match(p, RIGHT_BRACE)) {
        StmtId s = parse_stmt(p);
        assert(s.valid());
        b.inner_stmts.push_back(s);
    }

    BlockId block_id = p.ast.add(b);

    Stmt s {};
    s.token = open_block_tok;
    s.kind = StmtKind::BLOCK_STMT;
    s.as.block_stmt.block = block_id;

    return p.ast.add(s);
}

static StmtId parse_assignment(Parser& p) {

    ExprId lhs = parse_expr(p, 0);

    Token eq_tok = advance(p);
    if (eq_tok.type != TokenType::EQUAL) {
        std::cout << "missing equal on assign" << std::endl;
        return StmtId {};
    }

    ExprId rhs = parse_expr(p, 0);

    if (!match(p, TokenType::SEMICOLON)) {
        std::cout << "missing semicolon on assign" << std::endl;
        return StmtId {};
    }

    Stmt s {};
    s.kind = ASSIGN_STMT;
    s.token = eq_tok;
    s.as.assign.target = lhs;
    s.as.assign.expr = rhs;
    return p.ast.add(s);
}

static StaticType type_from_token(const Token& t) {
    switch (t.type) {
        case INTID:
            return StaticType::make_no_compound(INT);
        case BOOLID:
            return StaticType::make_no_compound(BOOL);
        default:
            UNREACHABLE;
    }
    return StaticType::make_no_compound(INT);
}

static StmtId parse_declaration(Parser& p) {
    Token type_tok = advance(p);
    assert (type_tok.type == INTID || type_tok.type == BOOLID);

    Token var_tok = advance(p);
    Token eq_tok = advance(p);
    if (eq_tok.type != TokenType::EQUAL) {
        std::cout << "missing equal on dec" << std::endl;
        return StmtId {};
    }

    ExprId rhs = parse_expr(p, 0);
    if (!match(p, TokenType::SEMICOLON)) {
        std::cout << "missing semicolon on dec" << std::endl;
        return StmtId {};
    }

    // TODO: add type of variable, and fix the dump statement always printing int

    Stmt s {};
    s.kind = DECL_STMT;
    s.token = eq_tok;
    s.as.decl.name = var_tok;
    s.as.decl.expr = rhs;
    s.as.decl.type = type_from_token(type_tok);
    return p.ast.add(s);
}

static StmtId parse_return(Parser& p) {
    Token ret_tok = advance(p);
    assert (ret_tok.type == RETURN);

    ExprId rhs = parse_expr(p, 0);
    if (!match(p, TokenType::SEMICOLON)) {
        std::cout << "missing semicolon on return statement" << std::endl;
        return StmtId {};
    }

    Stmt s {};
    s.kind = RET_STMT;
    s.token = ret_tok;
    s.as.ret_stmt.expr = rhs;
    return p.ast.add(s);
}

static StmtId parse_if_else(Parser& p) {

    Token if_tok = advance(p);

    ExprId cond = parse_expr(p, 0);

    assert(cond.valid() && p.ast[cond].type.type == PrimitiveType::BOOL);

    StmtId then_branch = parse_block(p);
    assert(then_branch.valid());

    StmtId else_branch {};
    bool has_else = false;

    // we have else branch
    if (match(p, TokenType::ELSE)) {
        else_branch = parse_block(p);
        assert(else_branch.valid());
        has_else = true;
    }

    Stmt s {};
    s.kind = IF_STMT;
    s.token = if_tok;
    s.as.if_stmt.guard = cond;
    s.as.if_stmt.then_branch = p.ast[then_branch].as.block_stmt.block;

    if (has_else) {
        s.as.if_stmt.else_branch = p.ast[else_branch].as.block_stmt.block;
    }
    else {
        s.as.if_stmt.else_branch = {};
    }

    return p.ast.add(s);
}

static StmtId parse_while(Parser& p) {

    Token while_tok = advance(p);
    assert (while_tok.type == TokenType::WHILE);

    ExprId cond = parse_expr(p, 0);

    assert(cond.valid() && p.ast[cond].type.type == PrimitiveType::BOOL);

    StmtId then_branch = parse_block(p);
    assert(then_branch.valid());

    Stmt s {};
    s.kind = WHILE_STMT;
    s.token = while_tok;
    s.as.while_stmt.guard = cond;
    s.as.while_stmt.then_branch = p.ast[then_branch].as.block_stmt.block;

    return p.ast.add(s);
}

static StmtId parse_stmt(Parser& p) {

    switch (peek(p).type) {
    case LEFT_BRACE:
        return parse_block(p);
    case IDENTIFIER:
        return parse_assignment(p);
    case INTID:
    case BOOLID:
        return parse_declaration(p);
    case RETURN:
        return parse_return(p);
    case IF:
        return parse_if_else(p);
    case WHILE:
        return parse_while(p);
    case FOR:
    case PRINT:
    case ASSERT:
    case INPUT:
    default:
        UNREACHABLE;
    }
}

static std::optional<FunctionPrototype> parse_proto(Parser& p) {
    Token return_type_tok = advance(p);
    assert (return_type_tok.type == TokenType::INTID
            || return_type_tok.type == TokenType::BOOLID);

    StaticType ret_type = type_from_token(return_type_tok);
    // StaticType ret_type = StaticType::make_no_compound(PrimitiveType::INT);

    Token name_tok = advance(p);

    if (!match(p, LEFT_PAREN)) {
        return {};
    }

    std::vector<FunctionParameter> formals {};
    for (;;) {
        Token peeked = peek(p);

        if (peeked.type == COMMA)
            (void)advance(p);

        // done
        if (peeked.type == RIGHT_PAREN) {
            (void)advance(p);
            break;
        }

        Token param_type_tok = advance(p);
        assert(param_type_tok.type == TokenType::INTID
                || param_type_tok.type == TokenType::BOOLID);

        Token name_tok = advance(p);

        FunctionParameter formal {.type = type_from_token(param_type_tok),
            .name = std::string(name_tok.lexeme)};

        formals.push_back(formal);
    }

    FunctionPrototype proto {.name = std::string(name_tok.lexeme),
        .return_type = ret_type,
        .formals = formals};
    return {proto};
}

static FuncId parse_func_def(Parser& p) {

    if (!match(p, TokenType::FUN)) {
        UNREACHABLE;
    }

    auto proto = parse_proto(p);
    if (!proto.has_value()) {
        return FuncId {};
    }

    StmtId body = parse_block(p);

    FunctionDef fn_def {.proto = proto.value(), .body = body};
    return p.ast.add(fn_def);
}

Program parse_program(Parser& p) {
    populate_bin_op_prec();

    std::vector<FuncId> fns {};
    while (peek(p).type == TokenType::FUN) {
        FuncId f = parse_func_def(p);
        fns.push_back(f);
    }

    return Program {.func_defs = std::move(fns), .ast = p.ast};
}


// ====--------------------
// print helpers
// ====--------------------

std::string dump_expr(const Program& program, ExprId expr_id) {
    const auto& expr = program.ast[expr_id];
    switch (expr.kind) {
    case LITERAL_EXPR:
        return std::string(expr.get_lexeme());
    case IDENTIFIER_EXPR:
        return std::string(expr.get_lexeme());
    case UNARY_EXPR: {
        std::string res = "";
        assert(expr.args.size() == 1U);
        res += std::string(expr.get_lexeme()) + " ";
        res += dump_expr(program, expr.args[0]) + " ";
        return res;
    }
    case BINARY_EXPR: {
        std::string res = "";
        assert(expr.args.size() == 2U);
        res += dump_expr(program, expr.args[0]) + " ";
        res += std::string(expr.get_lexeme()) + " ";
        res += dump_expr(program, expr.args[1]);
        return res;
    }
    case FN_CALL: {
        std::string res = "";
        res += std::string(expr.get_lexeme()) + "(";

        for (ExprId a : expr.args) {
            res += dump_expr(program, a) + ", " ;
        }

        res += ")";
        return res;
    }
    default:
        UNREACHABLE;
    }
}

std::string dump_proto(const FunctionPrototype& proto) {
    std::string res = "";
    res += proto.return_type.to_string();
    res += " " + proto.name;
    res += "(";
    for (const FunctionParameter& param: proto.formals) {
        res += param.type.to_string();
        res += " " + param.name + ", ";
    }
    res += ")";
    return res;
}

std::string dump_stmt(const Program& program, StmtId stmt_id, u32 indent);

std::string dump_block(const Program& program, const Block& block, u32 indent) {

    std::string indent_str = "";
    for (u32 i = 0; i < indent; ++i) indent_str += "\t";

    std::string res = indent_str + "{\n";
    for (const auto& stmt_id : block.inner_stmts) {
        res += dump_stmt(program, stmt_id, indent + 1U);
    }

    res += indent_str + "}\n";
    return res;
}

std::string dump_if_else(const Program& program, const Stmt& s, u32 indent) {
    std::string indent_str = "";
    for (u32 i = 0; i < indent; ++i) indent_str += "\t";

    std::string res = indent_str;
    res += "if " + dump_expr(program, s.as.if_stmt.guard) + "\n";

    assert(s.as.if_stmt.then_branch.valid());
    const Block& then_block = program.ast[s.as.if_stmt.then_branch];
    res += dump_block(program, then_block, indent);

    // has else
    if (s.as.if_stmt.else_branch.valid()) {
        res += indent_str + "else\n";
        const Block& else_block = program.ast[s.as.if_stmt.else_branch];
        res += dump_block(program, else_block, indent);
    }

    return res;
}

std::string dump_while(const Program& program, const Stmt& s, u32 indent) {
    std::string indent_str = "";
    for (u32 i = 0; i < indent; ++i) indent_str += "\t";

    std::string res = indent_str;
    res += "while " + dump_expr(program, s.as.while_stmt.guard) + "\n";

    assert(s.as.while_stmt.then_branch.valid());
    const Block& then_block = program.ast[s.as.while_stmt.then_branch];
    res += dump_block(program, then_block, indent);

    return res;
}

std::string dump_stmt(const Program& program, StmtId stmt_id, u32 indent) {
    std::string indent_str = "";
    for (u32 i = 0; i < indent; ++i) indent_str += "\t";

    const Stmt& stmt = program.ast[stmt_id];
    std::string res = "";

    switch (stmt.kind) {
    case ASSIGN_STMT: {
        res += indent_str + dump_expr(program, stmt.as.assign.target) + " = ";
        res += dump_expr(program, stmt.as.assign.expr);
        break;
    }
    case DECL_STMT: {
        res += indent_str + stmt.as.decl.type.to_string() + " " + std::string(stmt.as.decl.name.lexeme) + " = ";
        res += dump_expr(program, stmt.as.decl.expr);
        break;
    }
    case BLOCK_STMT: {
        const Block& block = program.ast[stmt.as.block_stmt.block];
        res += dump_block(program, block, indent);
        break;
    }
    case RET_STMT: {
        res += indent_str + "return " + dump_expr(program, stmt.as.ret_stmt.expr);
        break;
    }
    case IF_STMT: {
        res += dump_if_else(program, stmt, indent);
        break;
    }
    case WHILE_STMT: {
        res += dump_while(program, stmt, indent);
        break;
    }
    case EXPR_STMT:
    case ASSERT_STMT:
    default:
        UNREACHABLE;
    }
    res += "\n";
    return res;
}

std::string dump_func(const Program& program, FuncId func_id) {
    const auto& func = program.ast[func_id];
    std::string res = "";
    res += dump_proto(func.proto);

    const Block& block = program.ast[program.ast[func.body].as.block_stmt.block];

    res += dump_block(program, block, 0U);
    return res;
}

std::string dump_program(const Program& program) {

    std::string res = "";

    for (auto func_id : program.func_defs) {
        res += dump_func(program, func_id);
    }
    return res;
}


