#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <variant>

#include "SVFIR/Ast.h"
#include "SVFIR/AstHelpers.h"
#include "SVFIR/Contracts.h"
#include "SVFIR/ControlFlowGraph.h"
#include "SVFIR/Err.h"
#include "SVFIR/Index.h"
#include "SVFIR/Pretty.h"
#include "SVFIR/Statements.h"
#include "SVFIR/TypedProgram.h"
#include "SVFIR/Validation.h"
#include "SVFIR/Variant.h"

namespace {

using namespace SVFIR;

// checkDuplicateVars //////////////////////////////////////////////////////////
std::optional<Err> _checkDuplicateGlobalDecs(
    const std::vector<GlobalVar> &vs,
    const std::vector<Function> &fns
) {
    std::unordered_set<Name> names;
    for (const GlobalVar &v : vs) {
        const Name &name = v.id.name;
        if (!names.insert(name).second) {
            return Err(
                "Global variable name '" + name + "' previously declared",
                span(v.id)
            );
        }
    }
    for (const Function &fn : fns) {
        const Name &name = fn.id.name;
        if (!names.insert(name).second) {
            return Err(
                "Function name '" + name + "' previously declared", span(fn.id)
            );
        }
    }
    return std::nullopt;
}

std::optional<Err> _checkDuplicateLocalDecs(const Function &fn) {
    std::unordered_set<Name> names;
    for (const auto &p : fn.params) {
        const Name &name = p.id.name;
        if (!names.insert(name).second) {
            return Err(
                "Parameter '" + name + "' previously declared.", span(p.id)
            );
        }
    }

    if (fn.body.has_value()) {
        for (const BasicBlock &bb : fn.body.value()) {
            for (const Statement &s : bb.stmts) {
                const std::optional<Id> &id = introducedVar(s);
                if (id.has_value()) {
                    const Name &name = id.value().name;
                    if (!names.insert(name).second) {
                        return Err(
                            "Variable '" + name + "' preivously declared.",
                            span(id.value())
                        );
                    }
                }
            }
        }
    }

    return std::nullopt;
}

// checkPhiStmtArgs ////////////////////////////////////////////////////////////
std::optional<Err> _checkPhiStmtArgs(
    const ControlFlowGraph &cfg,
    const FunctionBody &body
) {
    for (Index i = 0; i < body.size(); ++i) {
        const BasicBlock &bb = body[i];
        for (const Statement &s : bb.stmts) {
            if (is<PhiStmt>(s)) {
                const PhiStmt &phi = get<PhiStmt>(s);

                // We will go through the actual args, erasing the defining
                // block from the set of real predecessors. We have an error if
                //  1) we try to erase something not in the set (we'll keep
                //     track of what has been deleted to detect duplicate
                //     args too), or
                //  2) after all is said and done, we haven't erased everything.
                // We could just compare sorted vectors of real vs. phi
                // predecessors but good errors would be hard.
                std::unordered_set<Name> preds;
                for (const Index pi : cfg.nodes[i].inEdges) {
                    preds.insert(body[pi].id.name);
                }

                std::unordered_set<Name> seen;
                for (const PhiStmt::Arg &arg : phi.args) {
                    const Name &argName = arg.pred.name;
                    if (seen.find(argName) != seen.cend()) {
                        return Err(
                            "Duplicate argument for predecessor block '" +
                            argName + "' in phi statement '" + pretty(phi) +
                            "'.",
                            arg.span
                        );
                    } else { seen.insert(argName); }
                    if (!preds.erase(argName)) {
                        return Err(
                            "Argument block '" + argName + "' is not a "
                            "predecessor block in phi statement '" +
                            pretty(phi) + "'.",
                            arg.span
                        );
                    }
                }
                if (!preds.empty()) {
                    std::string uncovered;
                    for (const Name &pred : preds) {
                        if (!uncovered.empty()) { uncovered += ", "; }
                        uncovered += "'" + pred + "'";
                    }
                    return Err(
                        "No corresponding argument for predecessor block" +
                        (preds.size() == 1 ? " " + uncovered : "s " + uncovered)
                        + " in phi statement '" + pretty(phi) + "'.",
                        span(phi)
                    );
                }
            }
        }
    }

    return std::nullopt;
}

// checkLocalDefBeforeUse //////////////////////////////////////////////////////
/// Where a statement sits so we can check for use-before-def.
struct StmtLoc final {
    /// Position within function.
    const Index block;
    /// Position within block.
    const Index stmt;

    StmtLoc(const Index block, const Index stmt) : block(block), stmt(stmt) { }

    /// Does sl occur, strictly, after this location?
    bool after(const Dominance &dt, const StmtLoc &sl) const {
        if (this->block == sl.block) { return this->stmt > sl.stmt; }
        else { return dt.dominates(sl.block, this->block); }
        unreachable();
    }
};

/// Returns a map of local variables to (the basic block they were defined in,
/// the statement in that basic block they were defined in).
std::unordered_map<Name, StmtLoc> _localDefSites(const FunctionBody &bbs) {
    std::unordered_map<Name, StmtLoc> defs;
    for (Index bbi = 0; bbi < bbs.size(); ++bbi) {
        const BasicBlock &bb = bbs[bbi];
        for (Index si = 0; si < bb.stmts.size(); ++si) {
            const Statement &s = bb.stmts[si];
            const std::optional<Id> &var = introducedVar(s);
            if (var.has_value()) {
                defs.insert({var.value().name, StmtLoc(bbi, si)});
            }
        }
    }
    return defs;
}

std::optional<Err> _checkLocalDefBeforeUse(const Function &fn) {
    if (!fn.isOpaque()) {
        std::unordered_set<Name> params;
        for (const Param &param : fn.params) { params.insert(param.id.name); }
        const std::vector<BasicBlock> &bbs = fn.body.value();

        const std::unordered_map<Name, StmtLoc> &defs = _localDefSites(bbs);
        const ControlFlowGraph &cfg = fn.cfg.value();
        const Dominance &dt = cfg.dominance(Dominance::Kind::DOM);

        for (Index bbi = 0; bbi < bbs.size(); ++bbi) {
            const BasicBlock &bb = bbs[bbi];
            for (Index si = 0; si < bb.stmts.size(); ++si) {
                const Statement &s = bb.stmts[si];
                const StmtLoc &sl = StmtLoc(bbi, si);
                const std::vector<Id> &uses = usedVars(s);

                if (!is<PhiStmt>(s)) {
                    for (const Id &u : uses) {
                        if (
                            u.isLocal() &&
                            params.find(u.name) == params.cend() &&
                            (
                                defs.find(u.name) == defs.cend() ||
                                !sl.after(dt, defs.at(u.name))
                            )
                        ) {
                            return Err(
                                "Local variable '" + u.name + "' used "
                                "before definition in '" + pretty(s) + "'.",
                                span(u)
                            );
                        }
                    }
                } else {
                    insist(is<PhiStmt>(s));
                    const PhiStmt &phi = get<PhiStmt>(s);

                    // There is one argument for each predecessor
                    // (checkPhiStmtArgs). We need their indexes to check
                    // dominance.
                    std::unordered_map<Name, Index> preds;
                    for (const Index pred : cfg.nodes[bbi].inEdges) {
                        preds[cfg.nodes[pred].name] = pred;
                    }

                    for (const PhiStmt::Arg &arg : phi.args) {
                        if (is<Id>(arg.val) && get<Id>(arg.val).isLocal()) {
                            const Id &var = get<Id>(arg.val);
                            const Index pi = preds.at(arg.pred.name);
                            // The use is in this block, not pred, so we check
                            // that we are either defined *in* pred or some
                            // dominator of pred. If it's a parameter of course,
                            // no problem.
                            if (params.find(var.name) == params.cend()) {
                                const StmtLoc &dl = defs.at(var.name);
                                if (
                                    pi != dl.block &&
                                    !dt.dominates(dl.block ,pi)
                                ) {
                                    return Err(
                                        "Local variable '" + var.name + "' in "
                                        "phi argument was not defined in or "
                                        "strictly before predecessor '" +
                                        arg.pred.name + "'.",
                                        arg.span
                                    );
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    return std::nullopt;
}

}  // Anonymous namespace

namespace SVFIR {

std::optional<Err> checkDuplicateVars(const Program &p) {
    const std::optional<Err> &gs = _checkDuplicateGlobalDecs(
        p.globalVars, p.functions
    );
    if (gs.has_value()) { return gs.value(); }

    for (const Function &fn : p.functions) {
        const std::optional<Err> &ls = _checkDuplicateLocalDecs(fn);
        if (ls.has_value()) { return ls.value(); }
    }

    return std::nullopt;
}

std::optional<Err> checkDuplicateBlocks_(const FunctionBody &body) {
    std::unordered_set<Name> names;
    for (const BasicBlock &bb : body) {
        const Name &name = bb.id.name;
        if (names.count(name)) {
            return Err(
                "Block '" + name + "' previously declared.",
                span(bb.id)
            );
        } else { names.insert(name); }
    }
    return std::nullopt;
}

std::optional<Err> checkDuplicateBlocks(const Program &p) {
    for (const Function &fn : p.functions) {
        if (!fn.isOpaque()) {
            const std::optional<Err> &e =
                checkDuplicateBlocks_(fn.body.value());
            if (e.has_value()) { return e; }
        }
    }
    return std::nullopt;
}

std::optional<Err> checkTerminatingStmts_(const FunctionBody &body) {
    for (const BasicBlock &bb : body) {
        for (auto it = bb.stmts.cbegin(); it != bb.stmts.cend(); ++it) {
            if (it + 1 != bb.stmts.cend()) {
                // Not at the end? Must not terminate.
                if (isTerminatingStmt(*it)) {
                    return Err(
                        "Terminating statement '" + pretty(*it) + "' not final "
                        "statement of basic block '" + bb.id.name + "'.",
                        span(*it)
                    );
                }
            } else {
                // At the end? Must terminate.
                if (!isTerminatingStmt(*it)) {
                    return Err(
                        "Non-terminating statement '" + pretty(*it) +
                        "' cannot be final statement of basic block '" +
                        bb.id.name + "'.",
                        span(*it)
                    );
                }
            }
        }
    }
    return std::nullopt;
}

std::optional<Err> checkTerminatingStmts(const Program &p) {
    for (const Function &fn : p.functions) {
        if (fn.body.has_value()) {
            const std::optional<Err> &e =
                checkTerminatingStmts_(fn.body.value());
            if (e.has_value()) { return e; }
        }
    }

    return std::nullopt;
}

std::optional<Err> checkEntryPredecessors(const Program &p) {
    for (const Function &fn : p.functions) {
        if (!fn.isOpaque()) {
            const Name &entry = fn.body.value().front().id.name;
            for (const BasicBlock &bb : fn.body.value()) {
                const Statement &ts = bb.stmts.back();
                insist(isTerminatingStmt(ts));
                for (const Id &target : usedBlocks(ts)) {
                    if (target.name == entry) {
                        return Err(
                            "The entry block '" + entry + "' of function '" +
                            fn.id.name + "' is targeted by '" + pretty(ts) +
                            "'. Entry blocks cannot have predecessors.",
                            span(ts)
                        );
                    }
                }
            }
        }
    }

    return std::nullopt;
}

std::optional<Err> checkVarargStmts(const Program &p) {
    for (const Function &fn : p.functions) {
        if (!fn.sig.vararg && fn.body.has_value()) {
            for (const BasicBlock &bb : fn.body.value()) {
                for (const Statement &s : bb.stmts) {
                    if (is<VarargStmt>(s)) {
                        return Err(
                            "vararg statement '" +
                            pretty(s) +
                            "' in non-vararg function '" +
                            pretty(fn.id) +
                            "'.",
                            span(s)
                        );
                    }
                }
            }
        }
    }

    return std::nullopt;
}

std::optional<Err> checkUndeclaredBlocks_(const FunctionBody &body) {
    std::unordered_set<Name> blocks;
    for (const BasicBlock &bb : body) { blocks.insert(bb.id.name); }

    for (const BasicBlock &bb : body) {
        for (const Statement &s : bb.stmts) {
            for (const Id &blk : usedBlocks(s)) {
                if (blocks.find(blk.name) == blocks.cend()) {
                    return Err(
                        "Block '" + blk.name + "' undeclared.",
                        span(blk)
                    );
                }
            }
        }
    }
    return std::nullopt;
}

std::optional<Err> checkUndeclaredBlocks(const Program &p) {
    for (const Function &fn : p.functions) {
        if (fn.body.has_value()) {
            const std::optional<Err> &e =
                checkUndeclaredBlocks_(fn.body.value());
            if (e.has_value()) { return e; }
        }
    }
    return std::nullopt;
}

std::optional<Err> checkPhiStmtArgs(const Program &p) {
    for (const Function &fn : p.functions) {
        if (fn.body.has_value()) {
            const std::optional<Err> &pe =
                // CFG okay because of pass dependencies.
                _checkPhiStmtArgs(fn.cfg.value(), fn.body.value());
            if (pe.has_value()) { return pe.value(); }
        }
    }

    return std::nullopt;
}

std::optional<Err> checkLocalDefBeforeUse(const Program &p) {
    for (const GlobalVar &gv : p.globalVars) {
        if (!gv.isOpaque()) {
            for (const Val &v : valIds(gv.val.value())) {
                if (is<Id>(v)) {
                    const Id &id = get<Id>(v);
                    if (id.isLocal()) {
                        return Err(
                            "Local variable '" + id.name + "' used in "
                            "definition of global variable.",
                            span(id)
                        );
                    }
                }
            }
        }
    }

    for (const Function &fn : p.functions) {
        const std::optional<Err> &e = _checkLocalDefBeforeUse(fn);
        if (e.has_value()) { return e.value(); }
    }

    return std::nullopt;
}

std::optional<Err> checkUndeclaredGlobals(const Program &p) {
    static const auto err = [](const Name &name, const Span &span) {
        return Err("Global '" + name + "' undeclared.", span);
    };

    std::unordered_set<Name> globals;
    for (const GlobalVar &gv : p.globalVars) { globals.insert(gv.id.name); }
    for (const Function &fn : p.functions) { globals.insert(fn.id.name); }

    for (const GlobalVar &gv : p.globalVars) {
        if (!gv.isOpaque()) {
            for (const Id &id : valIds(gv.val.value())) {
                if (!globals.count(id.name)) {
                    return err(id.name, span(id));
                }
            }
        }
    }

    for (const Function &fn : p.functions) {
        if (!fn.isOpaque()) {
            for (const BasicBlock &bb : fn.body.value()) {
                for (const Statement &s : bb.stmts) {
                    for (const Id &u : usedVars(s)) {
                        if (
                            u.isGlobal() &&
                            globals.find(u.name) == globals.cend()
                        ) {
                            return err(u.name, span(u));
                        }
                    }
                }
            }
        }
    }

    return std::nullopt;
}

std::optional<Err> analyse(
    const Program &p,
    const std::vector<CheckAnalysis> &analyses
) {
    for (const CheckAnalysis &analyse : analyses) {
        const std::optional<Err> &e = analyse(p);
        if (e.has_value()) { return e.value(); }
    }

    return std::nullopt;
}

}  // namespace SVFIR
