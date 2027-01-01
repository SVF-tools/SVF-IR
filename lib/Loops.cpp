#include <functional>
#include <set>
#include <stack>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "SVFIR/Contracts.h"
#include "SVFIR/ControlFlowGraph.h"
#include "SVFIR/Dominance.h"
#include "SVFIR/Index.h"
#include "SVFIR/Loops.h"

namespace {

using namespace SVFIR;
using Block = Loop::Block;

/// Vector with header followed by remaining.
std::vector<Block> mkBlocks(
    const Block header,
    const std::vector<Block> &remaining
) {
    std::vector<Block> blocks;
    blocks.push_back(header);
    for (const Block &b : remaining) { blocks.push_back(b); }
    return blocks;
}

Block toBlock(const Index n, const ControlFlowGraph &cfg) {
    return Block(n, cfg.nodes.at(n).name);
}

std::vector<Block> toBlockVec(
    const std::vector<Index> ns,
    const ControlFlowGraph &cfg
) {
    std::vector<Block> bs;
    for (const Index n : ns) { bs.push_back(toBlock(n, cfg)); }
    return bs;
}

std::vector<Loop> findRoots(const ControlFlowGraph &cfg) {
    const Dominance &dom = cfg.dominance(Dominance::Kind::DOM);

    // h -> all n whereby there is a backedge from n to h (thus h is a header).
    std::unordered_map<Index, std::vector<Index>> backEdges;
    for (const ControlFlowGraph::Node &n : cfg.nodes) {
        for (const Index h : n.outEdges) {
            // Unreachables never dominate, just do this rather than skip them.
            if (dom.dominates(h, n.id)) { backEdges[h].push_back(n.id); }
        }
    }

    // All loops, outer or not. (header -> remaining blocks).
    std::unordered_map<Index, std::vector<Index>> loops;
    // Header -> header of smallest loop (by .size()) it is contained in (where
    // it itself is not the header of course).
    std::unordered_map<Index, Index> parent;
    // Recursively work through the predecessors of loop nodes (we know the
    // latches only for now) except for the header's non-loop predecessors
    // (i.e., non-latches).
    for (const auto &[header, latches] : backEdges) {
        std::set<Index> nonHeaders;
        std::stack<Index> worklist;

        for (const Index latch : latches) {
            // Latch can be header in a self-loop of header<->latch.
            if (latch != header) {
                nonHeaders.insert(latch);
                worklist.push(latch);
            }
        }

        while (!worklist.empty()) {
            const Index n = worklist.top();
            worklist.pop();
            for (const Index pred : cfg.nodes[n].inEdges) {
                if (pred != header && !nonHeaders.count(pred)) {
                    nonHeaders.insert(pred);
                    worklist.push(pred);
                }
            }
        }

        loops.insert(
            {header, std::vector<Index>(nonHeaders.cbegin(), nonHeaders.cend())}
        );

        // Loop containing a header makes it an ancestor, perhaps the parent.
        for (const auto &[ch, _] : backEdges) {
            if (nonHeaders.count(ch)) {
                if (
                    !parent.count(ch) ||
                    // Parent of ch must be smaller than greater ancestors as
                    // loops are supersets of their subloops.
                    nonHeaders.size() + 1 < loops.at(parent.at(ch)).size() + 1
                ) {
                    parent.insert({ch, header});
                }
            }
        }
    }

    // Inverse of parent... header -> its direct children (headers).
    std::unordered_map<Index, std::vector<Index>> children;
    // We want to give every header a children vector, even if empty.
    for (const auto &[h, _] : backEdges) { children[h]; }
    for (const auto &[h, p] : parent) { children[p].push_back(h); }

    // The outermost loops.
    std::vector<Loop> roots;
    const std::function<Loop(const Index)> mkLoop =
    [&loops, &children, &cfg, &mkLoop](const Index header) {
        std::vector<Loop> subloops;
        for (const Index c : children.at(header)) {
            subloops.push_back(mkLoop(c));
        }
        return Loop(
            toBlock(header, cfg),
            toBlockVec(loops.at(header), cfg),
            subloops
        );
    };
    for (const auto &[header, _] : loops) {
        // Those with parents are subloops which will be visited in mkLoop.
        if (!parent.count(header)) { roots.push_back(mkLoop(header)); }
    }

    return roots;
}

/// Is a block, represented by its ID only, in a list of blocks.
bool hasBlock(const std::vector<Block> &blocks, const Index block) {
    for (const Block &blk : blocks) { if (blk.id == block) { return true; } }
    return false;
}

}  // Anonymous namespace

namespace SVFIR {

Loop::Loop(
    const Block header,
    const std::vector<Block> &remainingBlocks,
    const std::vector<Loop> &subloops
) : blocks(mkBlocks(header, remainingBlocks)), subloops(subloops) {
    std::unordered_set<Index> bbis;
    for (const Block &b : remainingBlocks) { bbis.insert(b.id); }
    insist(!bbis.count(header.id));
    insist(remainingBlocks.size() == bbis.size());
}

const Block Loop::header(void) const { return blocks.front(); }

std::string Loop::Block::toString(void) const {
    std::string s;
    return "[" + std::to_string(id) + " " + name + "]";
}

std::string Loop::toString(void) const {
    std::string s;
    s += "{";

    s += "[" + header().toString() + "]";

    // We want to print blocks unique to this loop on its own, those in subloops
    // will be printed there.
    std::unordered_set<Index> innerBlocks;
    for (const Loop &sl : subloops) {
        for (const Block &b : sl.blocks) { innerBlocks.insert(b.id); }
    }

    for (const Block &b : blocks) {
        if (b.id != header().id && !innerBlocks.count(b.id)) {
            s += ", " + b.toString();
        }
    }

    for (const Loop &sl : subloops) { s += ", " + sl.toString(); }

    s += "}";
    return s;
}

LoopForest::LoopForest(const ControlFlowGraph &cfg) : roots(findRoots(cfg)) { }

std::optional<Loop> LoopForest::outermostLoop(const Index blk) const {
    for (const Loop &l : roots) { if (hasBlock(l.blocks, blk)) { return l; } }
    return std::nullopt;
}

std::optional<Loop> LoopForest::innermostLoop(const Index blk) const {
    static const std::function<Loop (const Loop &, const Index)>
    findInnermostLoop = [](const Loop &loop, const Index blk) {
        insist(hasBlock(loop.blocks, blk));
        for (const Loop &sl : loop.subloops) {
            for (const Block &b : sl.blocks) {
                if (b.id == blk) { return findInnermostLoop(sl, blk); }
            }
        }
        return loop;
    };

    const std::optional<Loop> &ol = outermostLoop(blk);
    if (ol.has_value()) { return findInnermostLoop(ol.value(), blk); }
    else { return std::nullopt; }
    unreachable();
}

std::string LoopForest::toString(void) const {
    std::string s;
    s += "<";

    bool first = true;
    for (const Loop &l : roots) {
        if (first) { first = false; }
        else { s += ", "; }
        s += l.toString();
    }

    s += ">";
    return s;
}

}  // namespace SVFIR
