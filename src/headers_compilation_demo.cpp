#include "headers_compilation_demo.h"
#include "translation_unit_helpers.h"
// Intentional duplicate include for the 9.5 demo: #pragma once prevents the
// header contents from being processed a second time in this translation unit.
#include "translation_unit_helpers.h"

#include <iostream>

namespace
{
struct CompileJob
{
    const char* header_file;
    const char* source_file;
};

struct DeclarationDefinitionExample
{
    const char* declaration;
    const char* definition;
};

void print_compile_job(const CompileJob& job)
{
    std::cout << "header declares public interface: " << job.header_file << '\n';
    std::cout << "source defines implementation: " << job.source_file << '\n';
}

int estimate_object_file_size(int function_count);
int estimate_object_file_size(int function_count);

int estimate_object_file_size(int function_count)
{
    return function_count * 64;
}

void print_declaration_definition_example(const DeclarationDefinitionExample& example)
{
    std::cout << "declaration: " << example.declaration << '\n';
    std::cout << "definition: " << example.definition << '\n';
}
}

void run_headers_compilation_demo()
{
    std::cout << "\nHeaders, source files, and compilation demo\n";
    std::cout << "\n9.5 Include guards and #pragma once\n";

    CompileJob job{"headers_compilation_demo.h", "headers_compilation_demo.cpp"};
    print_compile_job(job);

    DeclarationDefinitionExample function_example{
        "int estimate_object_file_size(int function_count);",
        "int estimate_object_file_size(int function_count) { return function_count * 64; }"};
    print_declaration_definition_example(function_example);

    const int estimated_size = estimate_object_file_size(3);
    std::cout << "estimated object file size for 3 functions: " << estimated_size << " bytes\n";
    std::cout << "call site object file: headers_compilation_demo.cpp.obj\n";
    std::cout << "definition object file: " << helper_translation_unit_name() << ".obj\n";
    std::cout << "linked helper value: " << linked_helper_value() << '\n';
    std::cout << "translation_unit_helpers.h uses #pragma once\n";
    std::cout << "the duplicate include is skipped after the first include\n";
    std::cout << "include guards and #pragma once prevent repeated header contents in one translation unit\n";
}
