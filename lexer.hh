#pragma once

#include <string>
#include <vector>

enum PrimitiveType {
    INT,
    BOOL,
};

enum CompoundType {
    ARRAY_TYPE,
    POINTER_TYPE,
    NONE,
};

struct StaticType {
    CompoundType compound = NONE;
    PrimitiveType type = INT;

    static inline StaticType make_no_compound(PrimitiveType t) {
        return {.compound = NONE, .type = t};
    }

    static inline StaticType make_array(PrimitiveType t) {
        return {.compound = ARRAY_TYPE, .type = t};
    }

    std::string to_string() const {
        std::string res = "";
        switch (type) {
        case INT:
            res += "int";
            break;
        case BOOL:
            res += "bool";
            break;
        }
        return res;
    }
};


enum TokenType {
  LEFT_PAREN, RIGHT_PAREN, LEFT_BRACE, RIGHT_BRACE,
  LEFT_SQUARE, RIGHT_SQUARE,
  COMMA, DOT, MINUS, PLUS, SEMICOLON, SLASH, STAR,

  BANG, BANG_EQUAL,
  EQUAL, EQUAL_EQUAL,
  GREATER, GREATER_EQUAL,
  LESS, LESS_EQUAL,

  IDENTIFIER, STRING, NUMBER,

  AND, CLASS, ELSE, FALSE, NEW, FUN, FOR, IF, NIL, OR,
  PRINT, RETURN, SUPER, THIS, TRUE, VAR, INTID, BOOLID, WHILE,

  ASSERT, INPUT,

  WHITESPACE, END_OF_FILE
};

struct Literal {

    StaticType type;
    union {
        isize int_value;
        bool bool_value;
    } value;

    // explicit Literal() {
    //     type = StaticType {};
    //     value.int_value = 0;
    // }
    //
    // explicit Literal(StaticType t, void* v_ptr) {
    //     if (t.type == INT) {
    //         type = StaticType {};
    //         value.int_value =  * (int*) v_ptr;
    //     }
    //     if (t.type == BOOL) {
    //         type = StaticType::make_no_compound(BOOL);
    //         value.bool_value =  * (bool*) v_ptr;
    //     }
    // }
    //
    // ~Literal() { }
};


struct Token {
    std::string_view lexeme;
    Literal literal;
    u32 line;
    TokenType type;

    Token() {
        lexeme = "";
        literal = Literal{};
        line = 0U;
        type = END_OF_FILE;
    }

    Token(std::string_view lexeme, Literal literal, u32 line, TokenType type) :
        lexeme(lexeme), literal(literal), line(line), type(type) { }

};

static Token DEFAULT_TOKEN = Token ("", Literal {}, 0U, WHITESPACE);

struct Scanner {
    const std::string* source;
    u32 start;
    u32 current;
    u32 line;

    Scanner(const std::string& source) :
        source(&source),
        start(0U),
        current(0U),
        line(1U) { }
};

std::vector<Token> scan_tokens(const std::string& source);

