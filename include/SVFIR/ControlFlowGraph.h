#ifndef CONTROLFLOWFGRAPH_H
#define CONTROLFLOWFGRAPH_H

#include <optional>
#include <vector>

#include "SVFIR/Dominance.h"
#include "SVFIR/Loops.h"
#include "SVFIR/Index.h"

namespace SVFIR {

// Cyclic-dependency with Ast.h, thus duplicated here. The compiler will
// complain if they come out of sync, so it's okay, whatever.
using Name = std::string;

// This will be made into a struct someday.
using FunctionBody = std::vector<struct BasicBlock>;

/// Intra-procedural control flow graph. A CFG is an ordered vector of nodes.
/// Node IDs correspond to their index in this vector which correspond to the
/// position of the basic block in the function they are constructed from (i.e.,
/// the 0th (first) node has ID 0 and correspond to the 0th (first) basic block,
/// repeat for n). That a node n has an incoming edge from node m means node m
/// has an outgoing edge to node n. A node with no outgoing edges is an exit
/// node. The first node is the unique entry node. A CFG can only be constructed
/// from a non-empty function body. Thus there is no CFG for an opaque function.
///
/// The CFG also carries dominance information (dominator tree, dominance
/// frontier). This isn't computed at construction time but once it is
/// requested. It is subsequently stored in a member and never changed.
///
/// ControlFlowGraphs cannot be constructed directly and are constructed from/
/// stored in Functions.
struct ControlFlowGraph {
    friend struct Function;

    struct Node;

    /// Described in class comment.
    std::vector<Node> nodes;

    /// Note specifically that inEdges/outEdges are Indexes, not Nodes.
    /// They can be accessed through the containing CFG's nodes. Unideal...
    /// but it avoids the need for pointers.
    struct Node {
        const Index id;
        // Not a key; only used for pretty printing, debugging, etc.
        const Name name;
        const std::vector<Index> inEdges;
        const std::vector<Index> outEdges;

        Node(
            const Index &id,
            const Name &name,
            const std::vector<Index> &inEdges,
            const std::vector<Index> &outEdges
        ) : id(id), name(name), inEdges(inEdges), outEdges(outEdges)  { }

        /// Does this node only lead out of the function?
        bool isExitNode(void) const;

        /// [id name]
        /// in : ...
        /// out: ...
        std::string toString(void) const;
        /// [id name]
        std::string toAbbrString(void) const;
    };

    /// The unique entry node.
    Index entry(void) const;

    /// Return this CFG's only exit node, if it has an only exit node.
    std::optional<Index> uniqueExit(void) const;

    /// Dominance information. On the first call (per Kind), the Dominance
    /// object is constructed and cached.
    const Dominance &dominance(const Dominance::Kind) const;

    /// Natural loops. On the first call, the LoopForest object is computed
    /// and cached permanently.
    const LoopForest &loops(void) const;

    std::string toString(void) const;

private:
    /// The given FunctionBody must be non-empty (an empty body is never part
    /// of a parseable program anyway). This function body must have no
    /// duplicate basic blocks, not refer to any undeclared basic blocks, and
    /// have terminating statement, and only have terminating statements, as
    /// the final instruction in a basic block. This can be satisfied via
    /// checkDuplicateBlocks, checkUndeclaredBlocks, and checkTerminatingStmts,
    /// or more simply, via typeProgram.
    ControlFlowGraph(const FunctionBody &);

private:
    /// Cached dominance.
    mutable std::optional<Dominance> dom;
    /// Cached post-dominance.
    mutable std::optional<Dominance> postdom;
    /// Cached loop information.
    mutable std::optional<LoopForest> loops_;
};

}  // namespace SVFIR

#endif  // CONTROLFLOWGRAPH_H
