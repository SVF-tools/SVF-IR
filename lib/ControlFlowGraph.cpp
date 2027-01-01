#include <algorithm>
#include <unordered_map>
#include <vector>

#include "SVFIR/Ast.h"
#include "SVFIR/Contracts.h"
#include "SVFIR/ControlFlowGraph.h"
#include "SVFIR/Index.h"
#include "SVFIR/Loops.h"
#include "SVFIR/Variant.h"

namespace {

using namespace SVFIR;

using Node = ControlFlowGraph::Node;

/// Return the outgoing targets, if any, of a basic block
std::vector<Id> getTargets(const BasicBlock &bb) {
    insist(!bb.stmts.empty());
    std::vector<Id> targets;
    const Statement &lastStmt = bb.stmts[bb.stmts.size() - 1];
    if (is<BrStmt>(lastStmt)) {
        targets.push_back(get<BrStmt>(lastStmt).target);
    } else if (is<BrifStmt>(lastStmt)) {
        const BrifStmt &brif = get<BrifStmt>(lastStmt);
        targets.push_back(brif.ifTarget);
        targets.push_back(brif.elseTarget);
    } else {
        insist(is<RetStmt>(lastStmt));
        // Does not target another block in the function.
    }

    return targets;
}

/// Return full list of built out nodes for CFG of body. Respects constraints
/// on nodes in ControlFlowGraph. body must not be empty.
std::vector<Node> build(const FunctionBody &body) {
    // TODO: insist on preconditions.

    std::unordered_map<Name, Index> names;
    for (size_t i = 0; i < body.size(); ++i) { names[body[i].id.name] = i; }

    // All nodes which have an outgoing edge to the key (the dst).
    std::unordered_map<Index, std::vector<Index>> sources;
    for (size_t dst = 0; dst < body.size(); ++dst) {
        const Name &dstName = body[dst].id.name;
        for (size_t src = 0; src < body.size(); ++src) {
            for (const Id &id : getTargets(body[src])) {
                if (id.name == dstName) { sources[dst].push_back(src); }
            }
        }
    }

    std::vector<Node> nodes;
    for (size_t i = 0; i < body.size(); ++i) {
        const std::vector<Index> &inEdges = sources[i];
        std::vector<Index> outEdges;
        const std::vector<Id> &targets = getTargets(body[i]);
        for (const Id &tid : targets) {
            insist(names.count(tid.name) == 1);
            outEdges.push_back(names[tid.name]);
        }

        nodes.emplace_back(i, body[i].id.name, inEdges, outEdges);
    }

    return nodes;
}

}  // Anonymous namespace

namespace SVFIR {

Index ControlFlowGraph::entry(void) const {
    return nodes.front().id;
}

std::optional<Index> ControlFlowGraph::uniqueExit(void) const {
    std::optional<Index> exit = std::nullopt;
    for (const Node &n : nodes) {
        if (n.isExitNode()) {
            // First exit node we come across.
            if (!exit.has_value()) { exit.emplace(n.id); }
            // More than one exit node.
            else { return std::nullopt; }
        }
    }
    return exit;
}

const Dominance &ControlFlowGraph::dominance(const Dominance::Kind kind) const {
    if (kind == Dominance::Kind::DOM) {
        if (!dom.has_value()) { dom.emplace(Dominance(*this, kind)); }
        return dom.value();
    } else {
        insist(kind == Dominance::Kind::POSTDOM);
        if (!postdom.has_value()) { postdom.emplace(Dominance(*this, kind)); }
        return postdom.value();
    }
}

const LoopForest &ControlFlowGraph::loops(void) const {
    if (!loops_.has_value()) { loops_.emplace(LoopForest(*this)); }
    return loops_.value();
}

std::string ControlFlowGraph::Node::toString(void) const {
    std::string s = toAbbrString() + "\n";

    s += "in :";
    for (const Index &n : inEdges) { s += " " + std::to_string(n) + ","; }
    s.pop_back();  // The extra ",".
    s += "\n";

    s += "out:";
    for (const Index &n : outEdges) { s += " " + std::to_string(n) + ","; }
    s.pop_back();  // The extra ",".

    return s;
}

std::string ControlFlowGraph::Node::toAbbrString(void) const {
    return "[" + std::to_string(id) + " " + name + "]";
}

bool ControlFlowGraph::Node::isExitNode(void) const {
    return outEdges.empty();
}

ControlFlowGraph::ControlFlowGraph(const FunctionBody &body)
: nodes(build(body)), dom(std::nullopt), postdom(std::nullopt) {
    insist(!body.empty());
}

std::string ControlFlowGraph::toString(void) const {
    std::string s;
    for (const Node &node : nodes) {
        s += node.toAbbrString() + "\n";

        if (node.outEdges.empty()) { s += "  --\n"; }
        else {
            for (const Index &dst : node.outEdges) {
                s += "  -> " + nodes[dst].toAbbrString() + "\n";
            }
        }

        if (node.inEdges.empty()) { s += "  --\n"; }
        else {
            for (const Index &src : node.inEdges) {
                s += "  <- " + nodes[src].toAbbrString() + "\n";
            }
        }
    }

    // Drop the final newline.
    s.pop_back();

    return s;
}

}  // namespace SVFIR
