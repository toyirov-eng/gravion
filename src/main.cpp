#include "gravion/compiler.hpp"
#include "gravion/lexer.hpp"
#include "gravion/parser.hpp"
#include "gravion/physics.hpp"
#include "gravion/renderer.hpp"
#include "gravion/vm.hpp"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

int main(int argc, char** argv) {
    std::string file_path;
    bool headless = false;
    bool disasm = false;
    int headless_frames = 120;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--headless") {
            headless = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                headless_frames = std::stoi(argv[++i]);
            }
        } else if (arg == "--disasm") {
            disasm = true;
        } else {
            file_path = arg;
        }
    }

    if (file_path.empty()) {
        std::cerr << "Usage: gravion <script.grv> [--disasm] [--headless [frames]]\n";
        return 1;
    }

    std::ifstream in(file_path);
    if (!in) {
        std::cerr << "Error: Cannot open Gravion source file '" << file_path << "'.\n";
        return 1;
    }
    std::ostringstream buffer;
    buffer << in.rdbuf();
    std::string source = buffer.str();

    gravion::Lexer lexer(source);
    auto lex_res = lexer.tokenize();
    if (!lex_res.ok()) {
        for (const auto& e : lex_res.errors) {
            std::cerr << "Lex error [" << e.loc.line << ":" << e.loc.column << "]: " << e.message << "\n";
        }
        return 1;
    }

    gravion::Parser parser(std::move(lex_res.tokens));
    auto parse_res = parser.parse();
    if (!parse_res.ok()) {
        for (const auto& e : parse_res.errors) {
            std::cerr << "Parse error [" << e.loc.line << ":" << e.loc.column << "]: " << e.message << "\n";
        }
        return 1;
    }

    gravion::Compiler compiler;
    auto comp_res = compiler.compile(parse_res.program);
    if (!comp_res.ok()) {
        for (const auto& e : comp_res.errors) {
            std::cerr << "Compile error [" << e.loc.line << ":" << e.loc.column << "]: " << e.message << "\n";
        }
        return 1;
    }

    if (disasm) {
        for (const auto& chunk : comp_res.module.chunks) {
            std::cout << chunk.disassemble() << "\n";
        }
    }

    gravion::PhysicsWorld world;
    gravion::VirtualMachine vm(world);
    vm.load(std::move(comp_res.module));
    if (!vm.run_main()) {
        for (const auto& e : vm.errors()) {
            std::cerr << "Runtime error [line " << e.line << "]: " << e.message << "\n";
        }
        return 1;
    }

    if (headless) {
        return gravion::Renderer::run_headless(world, vm, headless_frames);
    }
    return gravion::Renderer::run_window(world, vm, "Gravion Runtime - " + file_path);
}
