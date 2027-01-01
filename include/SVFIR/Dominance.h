#ifndef DOMINATOR_H
#define DOMINATOR_H

#include <string>
#include <unordered_set>
#include <vector>

#include "SVFIR/Index.h"

namespace SVFIR {

// Cyclic-dependency with Ast.h, thus duplicated here. The compiler will
// complain if they come out of sync, so it's okay, whatever.
using Name = std::string;

struct ControlFlowGraph;

/// Dominator tree and dominance frontiers.
///
/// In the tree, a parent node is the immediate dominator of any children nodes.
/// Being a tree, thus, the root/entry dominates all other nodes in the tree
/// transitively. The root has no dominator. Nodes not reachable in the CFG
/// are not represented in the tree and are thus not deemed dominated by the
/// root (or by any node including those which can reach it) and do not
/// dominate any other node. Such nodes are saved in a separate field for
/// reference. Their frontiers are empty.
///
/// This class can represent post-domination too and the constructor
/// takes a switch on that. In that case the provided CFG must have a unique
/// exit (see unifyReturns). Everything about the previous paragraph holds
/// true for the post-dominator tree except:
/// 1) replace the term 'dominate' with 'post-dominate', and
/// 2) the root/entry is the unique exit of the CFG the tree is built from.
///
/// TODO: we may want to reconsider the representation of the tree to be a
/// vector of nodes (like the CFG) to allow for backlinks.
class Dominance {
    friend struct ControlFlowGraph;

public:
    enum class Kind { DOM, POSTDOM };

    struct Node {
        const Index id;
        // Not a key; only used for pretty printing, debugging, etc.
        const Name name;
        const std::vector<Node> children;

        Node(
            const Index id,
            const Name &name,
            const std::vector<Node> &children
        ) : id(id), name(name), children(children) { }

        /// [id name]
        std::string toAbbrString(void) const;
        /// [id name]
        /// children: ...
        std::string toString(void) const;
    };

private:
    /// On an Euler tour of the tree, entry and exit timestamps for each node
    /// (index). Every node has a timestamp. Timestamps increment upon visiting
    /// or leaving a node. The timestamps between arrival and withdrawal are
    /// mixed/continuous (thus arrival[x] < withdrawal[x] always). A negative
    /// timestamp indicates unreachability.
    struct Tour {
        using Timestamp = int;
        const std::vector<Timestamp> arrival;
        const std::vector<Timestamp> withdrawal;
        Tour(
            const std::vector<Timestamp> &arrival,
            const std::vector<Timestamp> &withdrawal
        ) : arrival(arrival), withdrawal(withdrawal) { }
    };

/// Beware traveller! The declaration order of members matters (see
/// constructor implementation and C++'s order of initialisation).
public:
    // Dominator tree vs post-dominator tree.
    const Kind kind;

private:
    /// Maps a basic block node to its immediate dominator or NO_INDEX if
    /// it does not have one. Private because of the NO_INDEX thing, better
    /// to force going through idom().
    const std::vector<Index> idoms;

public:
    /// The root node of the tree, which corresponds to the entry of the CFG
    /// it was constructed from.
    const Node tree;

    /// Nodes which are not reachable in the CFG this tree was constructed
    /// from (and are thus not dominated by root so are not part of the tree).
    /// Order is meaningless.
    const std::vector<Node> unreachables;

private:
    /// Order upon tree, for dominance queries.
    /// If we arrive at x before y and withdraw from y before x then x
    /// dominates y. The arrival at x before y means x is a sibling or
    /// parent of y but then the withdrawal from y before x means x
    /// cannot be a sibling (we would've withdrawn then visited y) and
    /// is thus a parent.
    const Tour tour;

public:
    /// Map of each node to its dominance frontier.
    const std::vector<std::unordered_set<Index>> frontiers;

public:
    /// Whether x dominates y, appropriate to kind.
    bool dominates(const Index x, const Index y) const;

    /// Immediate dominator of basic block, if it has one. Given Index must
    /// be valid.
    std::optional<Index> idom(const Index) const;

    std::string toString(void) const;

    /// The tree as a graph in the DOT language. Each node is labelled with its
    /// toAbbrString and has an edge to each of its children. Unreachable
    /// nodes are not included.
    std::string toDotGraph(void) const;

private:
    /// The control flow graph must be non-empty, i.e., must have an entry node.
    /// (Any CFG constructed from a valid function body fulfils this.)
    Dominance(const ControlFlowGraph &, const Kind kind);

    /// Performs and returns a Tour over tree. Uses tree and unreachables only.
    Tour mkTour(void) const;

    /// For initialisation. Returns dominance frontiers for all nodes. Uses all
    /// fields except frontiers.
    std::vector<std::unordered_set<Index>> mkFrontiers(
        const ControlFlowGraph &
    ) const;
};

}  // namespace SVFIR

#endif // DOMINATOR_H
