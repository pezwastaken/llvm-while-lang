#include "core_inc.hh"
#include "core_inc.cc"
#include "parser.hh"

#include <iostream>
#include <string>


int main() {

    std::string source = read_file("./input.txt");
    std::cout << source << std::endl;
    std::cout << "-------end source-------" << std::endl;

    std::vector<Token> tokens = scan_tokens(source);

    // std::cout << "scanned " << tokens.size() << " tokens" << std::endl;
    //
    // for (Token t : tokens) {
    //     std::cout << t.lexeme << std::endl;
    //     std::cout << t.type << std::endl;
    //     std::cout << std::endl;
    // }

    Parser parser = Parser::make(tokens);
    Program prog = parse_program(parser);

    assert(prog.func_defs.size() == 2);

    std::cout << "dumping program:\n" << dump_program(prog) << std::endl;

    // program_codegen(prog);

    return 0;
}


