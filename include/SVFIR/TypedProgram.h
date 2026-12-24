#ifndef TYPEDPROGRAM_H
#define TYPEDPROGRAM_H

#include <unordered_map>
#include <variant>

#include "SVFIR/Ast.h"

namespace SVFIR {

/// Wrapper on TypedProgram::typeProgram. See documentation there.
Result<struct TypedProgram> typeProgram(const Program &);

/// Function signature made up of types.
struct FnSig {
    const std::vector<Type> params;
    const Type ret;
    /// If it accepts a vararg parameter.
    const bool vararg;

    FnSig(const Function &fn);

    /// Whether some expected return type and the types of some arguments
    /// match this signature. Importantly, this accounts for varargs.
    bool matches(const std::vector<Type> &args, const Type &expRet) const;

    /// Exact equality of all fields.
    bool operator==(const FnSig &) const;
    bool operator!=(const FnSig &) const;
};

/// Types for names.
struct SymbolTable {
    /// Variables to types.
    using TypeMap = std::unordered_map<Name, Type>;
    /// Function to signatures.
    using SigMap = std::unordered_map<Name, FnSig>;
    /// Function to (variables to types).
    using FnTables = std::unordered_map<Name, TypeMap>;

    /// Function names to their signature (types).
    const SigMap fnSigs;
    /// Function names to a map of said function's local variable names to their
    /// type.
    const FnTables fnTables;

    SymbolTable(const SigMap &fnSigs, const FnTables fnTables)
    : fnSigs(fnSigs), fnTables(fnTables) { }
};

/// A valid program and type information about it.
struct TypedProgram {
    const Program program;
    const SymbolTable symbols;

    /// Check program for any semantic errors including name misuses, type
    /// errors, and others, and produce queriable type information.
    static Result<struct TypedProgram> typeProgram(const Program &);

private:
    /// *Program must be a valid program and symbols must correctly represent
    /// the type information of program.*
    TypedProgram(const Program &program, const SymbolTable &symbols)
    : program(program), symbols(symbols) { }
};

}  // namespace SVFIR

#endif  // TYPEDPROGRAM_H
