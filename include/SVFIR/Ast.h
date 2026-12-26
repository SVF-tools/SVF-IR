#ifndef AST_H
#define AST_H

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "SVFIR/Contracts.h"
#include "SVFIR/SExprs.h"
#include "SVFIR/ControlFlowGraph.h"

namespace SVFIR {


using MaybeMetadata = std::optional<struct Metadata>;

struct Metadata final {
    const SExprs::SExpr data;
    const Span span;

    Metadata(const SExprs::SExpr &data, const Span &span)
    : span(span), data(data) { }
};

/// <lid>/<gid>/<bid>/<tid>/<var-id>
struct Id final {
    const Name name;
    const Span span;

    Id(const Name &name, const Span &span) : span(span), name(name) {
        insist(name.size() >= 2);
        insist(name[0] == '%' || name[0] == '@' || name[0] == '!');
    }

    /// One of the following predicate functions is guaranteed to be true
    /// and the remainder false.
    //
    bool isLocal(void) const;
    bool isGlobal(void) const;
    bool isBlock(void) const;
};

/// <scalar-type> (1)
struct VoidType final {
    const Span span;

    VoidType(const Span &span) : span(span) { }
};

/// <scalar-type> (2)
struct IntType final {
    enum class Kind { I8, I16, I32, I64, I128 };

    const Kind kind;
    const Span span;

    IntType(const Kind &kind, const Span &span)
    : span(span), kind(kind) { }

    /// Bits of this type.
    unsigned int width(void) const;
};

/// <scalar-type> (3)
struct FloatType final  {
    enum class Kind { F16, F32, F64, F128 };

    const Kind kind;
    const Span span;

    FloatType(const Kind &kind, const Span &span)
    : span(span), kind(kind) { }

    /// Bits of this type.
    unsigned int width(void) const;
};

/// <scalar-type> (4)
struct PtrType final {
    const Span span;

    PtrType(const Span &span) : span(span) { }
};

/// <seq-type>
struct AggType final {
    const uint64_t slots;
    const Span span;

    AggType(const uint64_t &slots, const Span &span)
    : span(span), slots(slots) { }
};

/// <type>
using Type = std::variant<VoidType, IntType, FloatType, PtrType, AggType>;

/// Equality:
///  * Any two void types are equal.
///  * Any two pointer types are equal (thus what they may point to is
///    irrelevant).
///  * Any two int types with the same kind are equal.
///  * Any two float types with the same kind are equal.
///  * Any two aggregate types with the same number of slots are equal (thus
///    what those slots may represent is irrelevant).
///  * All other pairs of types are not equal (N.B. that includes opaque types).
bool operator==(const Type &, const Type &);
bool operator!=(const Type &, const Type &);

/// <typed-lid>
struct TypedId final {
    const Id id;
    const Type type;
    const Span span;

    TypedId(const Id &id, const Type &type, const Span &span)
    : span(span), id(id), type(type) { }
};

/// <int-const>
struct IntConstant final {
    // TODO: this should be an arbitrary precision integer.
    const std::string val;
    const Span span;

    IntConstant(const std::string &val, const Span &span)
    : span(span), val(val) { }
};

/// <flt-const>
struct FloatConstant final {
    static_assert(std::numeric_limits<double>::is_iec559);
    // TODO: this needs to be a real value.
    const std::string val;
    const Span span;

    FloatConstant(const std::string &val, const Span &span)
    : span(span), val(val) { }
};

/// <null-const>
struct NullConstant final {
    const Span span;

    NullConstant(const Span &span) : span(span) { }
};

/// <val>/<gval>
using Val = std::variant<Id, struct TypedConstant>;

/// <seq-const>
struct SeqConstant final {
    const std::vector<Val> vals;
    const Span span;

    SeqConstant(const std::vector<Val> &vals, const Span &span)
    : span(span), vals(vals) { }
};

/// <const>
using Constant = std::variant<
    IntConstant, FloatConstant, NullConstant, SeqConstant
>;

/// <typed-const>
struct TypedConstant final {
    const Constant constant;
    const Type type;
    const MaybeMetadata md;
    const Span span;

    TypedConstant(
        const Constant &constant,
        const Type &type,
        const MaybeMetadata md,
        const Span &span
    ) : span(span), constant(constant), type(type), md(md) { }
};

/// Version number for SVFIR.
class Version {
    const uint16_t minor;
    const uint16_t major;

public:
    Version(
        const uint16_t minor,
        const uint16_t major
    ) : minor(minor), major(major)
    { }

    /// This version is compatible with version y when they have the same major
    /// version and x's minor version is the same or lesser than that of y.
    /// When x.compatibleWith(y), a program of Version x can be handled by an
    /// implementation of version y.
    bool compatibleWith(const Version &y) const;

    bool operator==(const Version &y);
    bool operator!=(const Version &y);

    std::string toString(void) const;

    /// x < y when the major version of x is less than that of y or the
    /// minor version of x is less than that of y when both have the same
    /// major version.
    bool operator<(const Version &y);
    bool operator<=(const Version &y);
    bool operator>(const Version &y);
    bool operator>=(const Version &y);
};

/// <preamble>
struct Preamble final {
    const Version version;
    const std::string source;
    const Span span;

    Preamble(
        const Version &version,
        const std::string &source,
        const Span &span
    ) : span(span), version(version), source(source) { }
};

/// <variable>
struct GlobalVar final {
    const Id id;
    // A missing value indicates a declaration, otherwise it's a definition.
    const std::optional<Val> val;
    const MaybeMetadata md;
    const Span span;

    GlobalVar(
        const Id &id,
        const std::optional<Val> &val,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), id(id), val(val), md(md) { }

    bool isOpaque(void) const;
};

/// <param>
struct Param final {
    const Id id;
    const Type type;
    const MaybeMetadata md;
    const Span span;

    Param(
        const Id &id,
        const Type &type,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), id(id), type(type), md(md) { }
};

/// Function signature.
struct Signature {
    const std::vector<Type> params;
    const Type ret;
    /// If it accepts a vararg parameter.
    const bool vararg;

    Signature(
        const std::vector<Type> &params, const Type &ret, const bool vararg
    ) : params(params), ret(ret), vararg(vararg) { }

    /// Whether some expected return type and the types of some arguments
    /// match this signature. Importantly, this accounts for varargs.
    bool matches(const std::vector<Type> &args, const Type &expRet) const;

    /// Exact equality of all fields.
    bool operator==(const Signature &) const;
    bool operator!=(const Signature &) const;
};

using FunctionBody = std::vector<struct BasicBlock>;

/// <function>
struct Function final {
    const Id id;
    const std::vector<Param> params;
    const Signature sig;
    const std::optional<FunctionBody> body;
    const MaybeMetadata md;
    const Span span;

    Function(
        const Id &id,
        const std::vector<Param> &params,
        const Signature &sig,
        const std::optional<FunctionBody> &body,
        const MaybeMetadata &md,
        const Span &span
    );

    /// Rebuild fn with a new body.
    Function(const Function &fn, const FunctionBody &body);

    /// True when this function does not have a body.
    bool isOpaque(void) const;

    /// A function has a control flow graph only when it is 1) not opaque,
    /// and 2) fulfils ControlFlowGraph's requirements.
    /// (2): The function body must have no duplicate basic blocks, not refer
    /// to any undeclared basic blocks, and have terminating statements, and
    /// only have terminating statements, as the final instruction in a basic
    /// block.
    const std::optional<ControlFlowGraph> cfg;

private:
    static std::optional<ControlFlowGraph> mkCfg(const FunctionBody &body);
};

/// <program>
struct Program final {
    const Preamble preamble;
    const std::vector<GlobalVar> globalVars;
    const std::vector<Function> functions;
    const MaybeMetadata md;
    const Span span;

    Program(
        const Preamble &preamble,
        const std::vector<GlobalVar> &globalVars,
        const std::vector<Function> &functions,
        const MaybeMetadata &md,
        const Span &span
    ) :
        span(span),
        preamble(preamble),
        globalVars(globalVars),
        functions(functions),
        md(md)
    { }
};

/// <control-inst> (1)/phi
struct PhiStmt final {
    struct Arg {
        const Val val;
        const Id pred;
        const Span span;

        Arg(const Val &val, const Id &pred, const Span &span)
        : val(val), pred(pred), span(span) { }
    };

    const Id id;
    // ! Guaranteed non-zero length.
    const std::vector<Arg> args;
    const MaybeMetadata md;
    const Span span;

    PhiStmt(
        const Id &id,
        const std::vector<Arg> &args,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), id(id), args(args), md(md) { }
};

/// <control-inst> (2)/call
struct CallStmt final {
    const std::optional<TypedId> tid;
    // If not an Id, guaranteed to be a NullConstant (fabricated type).
    const Val callee;
    const std::vector<Val> args;
    const MaybeMetadata md;
    const Span span;

    CallStmt(
        const std::optional<TypedId> &tid,
        const Val &callee,
        const std::vector<Val> &args,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), tid(tid), callee(callee), args(args), md(md) {
        insist(is<Id>(callee) || is<PtrType>(get<TypedConstant>(callee).type));
    }
};

/// <control-inst> (3)/jump
struct BrStmt final {
    const Id target;
    const MaybeMetadata md;
    const Span span;

    BrStmt(const Id &target, const MaybeMetadata &md, const Span &span)
    : span(span), target(target), md(md) { }
};

/// <control-inst> (4)/jumpif
struct BrifStmt final {
    const Val cond;
    const Id ifTarget;
    const Id elseTarget;
    const MaybeMetadata md;
    const Span span;

    BrifStmt(
        const Val &cond,
        const Id &ifTarget,
        const Id &elseTarget,
        const MaybeMetadata &md,
        const Span &span
    ) :
        span(span),
        cond(cond),
        ifTarget(ifTarget),
        elseTarget(elseTarget),
        md(md)
    { }
};

/// <control-inst> (5)/return
struct RetStmt final {
    // No val indicates void.
    const std::optional<Val> val;
    const MaybeMetadata md;
    const Span span;

    RetStmt(
        const std::optional<Val> &val,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), val(val), md(md) { }
};

/// <mem-inst> (1)
struct AllocStmt final {
    enum class Kind { HEAP, STACK };

    const Kind kind;
    const Id id;
    const MaybeMetadata md;
    const Span span;

    AllocStmt(
        const Kind &kind,
        const Id &id,
        const MaybeMetadata &md,
        const Span &span)
    : span(span), kind(kind), id(id), md(md) { }
};

/// <mem-inst> (2)
struct StoreStmt final {
    const Val val;
    // If not an Id, guaranteed to be a NullConstant (fabricated type).
    const Val dst;
    const MaybeMetadata md;
    const Span span;

    StoreStmt(
        const Val &val,
        const Val &dst,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), val(val), dst(dst), md(md) {
        insist(is<Id>(dst) || is<PtrType>(get<TypedConstant>(dst).type));
    }
};

/// <mem-inst> (3)
struct LoadStmt final {
    const TypedId tid;
    // If not an Id, guaranteed to be a NullConstant (fabricated type).
    const Val src;
    const MaybeMetadata md;
    const Span span;

    LoadStmt(
        const TypedId &tid,
        const Val &src,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), tid(tid), src(src), md(md) {
        insist(is<Id>(src) || is<PtrType>(get<TypedConstant>(src).type));
    }
};

/// <mem-inst> (4)
struct FieldStmt final {
    const Id id;
    // If not an Id, guaranteed to be a NullConstant (fabricated type).
    const Val src;
    // If not an Id, guaranteed to be a IntConstant (fabricated I64 type).
    const Val index;
    const MaybeMetadata md;
    const Span span;

    FieldStmt(
        const Id &id,
        const Val &src,
        const Val &index,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), id(id), src(src), index(index), md(md) {
        insist(is<Id>(index) || is<IntType>(get<TypedConstant>(index).type));
        insist(is<Id>(src) || is<PtrType>(get<TypedConstant>(src).type));
    }
};

/// <conversion-stmt> (1)
struct BitCastStmt final {
    const Id id;
    const Val val;
    const Type type;
    const MaybeMetadata md;
    const Span span;

    BitCastStmt(
        const Id &id,
        const Val &val,
        const Type &type,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), id(id), val(val), type(type), md(md) { }
};

/// <conversion-stmt> (2)
struct ConvertStmt final {
    enum class ExtKind { ZERO, SIGN };

    const Id id;
    const Val val;
    const Type type;
    std::optional<ExtKind> extKind;
    const MaybeMetadata md;
    const Span span;

    ConvertStmt(
        const Id &id,
        const Val &val,
        const Type &type,
        std::optional<ExtKind> extKind,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), id(id), val(val), type(type), md(md) { }
};

/// <arith-inst>/<bit-stmt>/<cmp-inst>, <cmp-op> through op.
/// <cmp-inst> with <cmp-op> through op.
struct BinaryOpStmt final {
    enum class Op {
        ADD, SUB, MUL,
        DIV, REM, // For non-integers.
        SDIV, SREM, // For signed integers.
        UDIV, UREM, // For unsigned integers.

        AND, OR, XOR, SHIFTL, LSHIFTR, ASHIFTR,

        LT, LE, GT, GE, // For non-integers.
        SLT, SLE, SGT, SGE, // For signed integers.
        ULT, ULE, UGT, UGE, // For unsigned integers.
        EQ, NEQ // For all types.
    };

    const Op op;
    const Id id;
    const Val left;
    const Val right;
    const MaybeMetadata md;
    const Span span;

    BinaryOpStmt(
        const Op &op,
        const Id &id,
        const Val &left,
        const Val &right,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), op(op), id(id), left(left), right(right), md(md) { }
};

struct UnaryOpStmt final {
    enum class Op { NOT };

    const Op op;
    const Id id;
    const Val val;
    const MaybeMetadata md;
    const Span span;

    UnaryOpStmt(
        const Op &op,
        const Id &id,
        const Val &val,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), op(op), id(id), val(val), md(md) { }
};

/// <misc-inst> (1)
struct VarargStmt final {
    const TypedId tid;
    // If not an Id, guaranteed to be a IntConstant (fabricated I64 type).
    const Val index;
    const MaybeMetadata md;
    const Span span;

    VarargStmt(
        const TypedId &tid,
        const Val &index,
        const MaybeMetadata &md,
        const Span &span
    )
    : span(span), tid(tid), index(index), md(md) {
        insist(is<Id>(index) || is<IntType>(get<TypedConstant>(index).type));
    }
};

/// <misc-inst> (2)
struct BlackholeStmt final {
    // To be impure is to be effectful.
    const bool pure;
    const std::optional<TypedId> tid;
    const MaybeMetadata md;
    const Span span;

    BlackholeStmt(
        const bool &pure,
        const std::optional<TypedId> &tid,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), pure(pure), tid(tid), md(md) { }
};

/// <instruction>
using Statement = std::variant<
    PhiStmt, CallStmt, BrStmt, BrifStmt, RetStmt,
    AllocStmt, StoreStmt, LoadStmt, FieldStmt,
    BitCastStmt, ConvertStmt,
    BinaryOpStmt, UnaryOpStmt,
    VarargStmt, BlackholeStmt
>;

/// <basic-block>
struct BasicBlock final {
    const Id id;
    const std::vector<Statement> stmts;
    const MaybeMetadata md;
    const Span span;

    BasicBlock(
        const Id &id,
        const std::vector<Statement> &stmts,
        const MaybeMetadata &md,
        const Span &span
    ) : span(span), id(id), stmts(stmts), md(md) {
        insist(!empty(stmts));
    }
};

/// Represents all AST nodes, including any possible field of an AST node
/// (notably, that includes variants of leaf AST nodes like Statement).
/// This allows for easy operations that are defined for each type like
/// pretty printing.
using AnyNode = std::variant<
    Metadata,
    Id,
    VoidType, IntType, FloatType, PtrType, AggType,
    IntConstant, FloatConstant, NullConstant, SeqConstant,
    TypedId, TypedConstant,
    Preamble, GlobalVar, Param, Function, Program,
    PhiStmt, CallStmt, BrStmt, BrifStmt, RetStmt, AllocStmt, StoreStmt,
    LoadStmt, FieldStmt, BitCastStmt, ConvertStmt,
    BinaryOpStmt, UnaryOpStmt, BlackholeStmt, BasicBlock,
    Type, Constant, Val, Statement
>;

}  // namespace SVFIR

#endif  // AST_H
