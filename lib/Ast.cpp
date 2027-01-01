#include "SVFIR/Ast.h"
#include "SVFIR/Validation.h"

namespace SVFIR {

bool Function::isOpaque(void) const { return !body.has_value(); }

bool GlobalVar::isOpaque(void) const { return !val.has_value(); }

bool Id::isLocal(void) const { return name[0] == '%'; }
bool Id::isGlobal(void) const { return name[0] == '@'; }
bool Id::isBlock(void) const { return name[0] == '!'; }

unsigned int IntType::width(void) const {
    if (kind == Kind::I8) { return 8; }
    else if (kind == Kind::I16) { return 16; }
    else if (kind == Kind::I32) { return 32; }
    else if (kind == Kind::I64) { return 64; }
    else if (kind == Kind::I128) { return 128; }
    else { unreachable(); }
}

unsigned int FloatType::width(void) const {
    if (kind == Kind::F16) { return 16; }
    else if (kind == Kind::F32) { return 32; }
    else if (kind == Kind::F64) { return 64; }
    else { unreachable(); }
}

bool operator==(const Type &x, const Type &y) {
    if (is<VoidType>(x) && is<VoidType>(y)) { return true; }
    else if (is<PtrType>(x) && is<PtrType>(y)) { return true; }
    else if (is<FloatType>(x) && is<FloatType>(y)) {
        return get<FloatType>(x).kind == get<FloatType>(y).kind;
    } else if (is<IntType>(x) && is<IntType>(y)) {
        return get<IntType>(x).kind == get<IntType>(y).kind;
    } else if (is<AggType>(x) && is<AggType>(y)) {
        return get<AggType>(x).slots == get<AggType>(y).slots;
    } else {
        insist(x.index() != y.index());
        return false;
    }
    unreachable();
}

bool operator!=(const Type &x, const Type &y) { return !(x == y); }

bool Signature::matches(const std::vector<Type> &args, const Type &exp) const {
    if (exp != ret) { return false; }
    else if (args.size() < params.size()) { return false; }
    else if (!vararg && args.size() != params.size()) { return false; }
    else {
        // The remaining cases are
        //   1. args and params have the same size (regardless of varargs),
        //   2. args > params and varargs
        // In both instances, we only need to concern ourselves with the
        // non-varargs part.
        for (size_t i = 0; i < params.size(); ++i) {
            if (params[i] != args[i]) { return false; }
        }

        return true;
    }
    unreachable();
}

bool Signature::operator==(const Signature &y) const {
    return
        this->params == y.params &&
        this->ret == y.ret &&
        this->vararg == y.vararg;
}

bool Signature::operator!=(const Signature &y) const {
    return !(*this == y);
}

Function::Function(
    const Id &id,
    const std::vector<Param> &params,
    const Signature &sig,
    const std::optional<FunctionBody> &body,
    const MaybeMetadata &md,
    const Span &span
) :
    span(span),
    id(id),
    params(params),
    sig(sig),
    body(body),
    md(md),
    cfg(body.has_value() ? mkCfg(body.value()) : std::nullopt)
{ }

Function::Function(const Function &fn, const FunctionBody &body)
:
    span(fn.span),
    id(fn.id),
    params(fn.params),
    sig(fn.sig),
    body(body),
    md(fn.md),
    // The body changed so the CFG has too.
    cfg(mkCfg(body))
{ }

std::optional<ControlFlowGraph> Function::mkCfg(const FunctionBody &body)
{
    const bool reqMet =
        !checkDuplicateBlocks_(body).has_value() &&
        !checkUndeclaredBlocks_(body).has_value() &&
        !checkTerminatingStmts_(body).has_value();
    if (reqMet) { return ControlFlowGraph(body); }
    else { return std::nullopt; }
}

std::vector<Id> valIds(const Val &val) {
    std::vector<Id> ids;

    if (is<Id>(val)) { ids.push_back(get<Id>(val)); }
    else {
        insist(is<TypedConstant>(val));
        const Constant &c = get<TypedConstant>(val).constant;
        if (is<SeqConstant>(c)) {
            for (const Val &sv : get<SeqConstant>(c).vals) {
                if (is<Id>(sv)) { ids.push_back(get<Id>(sv)); }
            }
        }
    }

    return ids;
}

}  // namespace SVFIR
