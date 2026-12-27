#ifndef LOOPS_H
#define LOOPS_H

#include <vector>

#include "SVFIR/Index.h"

namespace SVFIR {

struct ControlFlowGraph;

using Name = std::string;

/// A natural loop. Every loop is made up of basic blocks. We use Block
/// objects to represent a block where the ID is an index into the list
/// of basic blocks (and the name is for pretty printing, etc.). One of
/// these blocks is the so-called header. These blocks are strongly
/// connected and the header dominates every block in the loop; a loop is
/// maximal as it pertains to these two properties.
/// A loop may have subloops, thus a Loop is a tree of Loops where the
/// children of a Loop are its directly nested subloops (i.e., outermost
/// subloops).
struct Loop {
    struct Block {
        const Index id;
        const Name name;
        Block(const Index id, const Name &name) : id(id), name(name) { }
        std::string toString(void) const;
    };

    /// All blocks in this loop, including those in subloops.
    /// The first block is the header.
    const std::vector<Block> blocks;

    /// Outermost loops contained within this loop, that is, subloops of sub
    /// loops are excluded. Order is irrelevant.
    const std::vector<Loop> subloops;

    Loop(
        // That this is a separate field guarantees blocks will be non-empty and
        // that the header (the caller chooses, alas) will be the first element.
        const Block header,
        // All non-header blocks in this loop.
        const std::vector<Block> &remainingBlocks,
        const std::vector<Loop> &subloops
    );

    const Block header(void) const;

    std::string toString(void) const;
};

/// Collection of outermost disjoint natural loops in a control flow graph.
struct LoopForest {
    /// Disjoint outermost loops.
    const std::vector<Loop> roots;

    LoopForest(const ControlFlowGraph &);

    std::string toString(void) const;
};

}  // namespace SVFIR

#endif  // LOOPS_H
