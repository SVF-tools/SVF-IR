#include <algorithm>
#include <optional>

#include "SVFIR/ControlFlowGraph.h"
#include "SVFIR/Dominance.h"
#include "SVFIR/Index.h"

#include "test.h"

using namespace SVFIR;

// TODO: really complex test once we have some bigger programs.

// We do not need operator== on Dominance::Nodes except for testing,
// thus we implement it here in test, not in the library.
namespace SVFIR {

bool operator==(const Dominance::Node &x, const Dominance::Node &y) {
    bool a = x.id == y.id && x.name == y.name && x.children == y.children;
    return a;
}

bool operator==(
    const std::vector<Dominance::Node> &xs,
    const std::vector<Dominance::Node> &ys
) {
    if (xs.size() != ys.size()) { return false; }
    else {
        for (size_t i = 0; i < xs.size(); ++i) {
            if (!(xs[i] == ys[i])) { return false; }
        }
        return true;
    }
    unreachable();
}

}  // namespace SVFIR

void testDominance1(void) {
    using Node = Dominance::Node;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!0 ((br !1)))
            (!1 ((br !2)))
            (!2 ((br !3)))
            (!3 ((br !1))))))
    )");

    const ControlFlowGraph &cfg = ControlFlowGraph(p.functions[0].body.value());
    const Dominance &dt = Dominance(cfg, Dominance::Kind::DOM);
    static const Node &n3 = Node(3, "!3", std::vector<Node>());
    static const Node &n2 = Node(2, "!2", {n3});
    static const Node &n1 = Node(1, "!1", {n2});
    static const Node &et = Node(0, "!0", {n1});

    TEST(dt.tree == et);
    TEST(dt.unreachables.empty());

    TEST(!dt.idom(0).has_value());
    TEST(dt.idom(1).has_value());
    TEST(dt.idom(1).value() == 0);
    TEST(dt.idom(2).has_value());
    TEST(dt.idom(2).value() == 1);
    TEST(dt.idom(3).has_value());
    TEST(dt.idom(3).value() == 2);

    std::vector<std::unordered_set<Index>> ef({
        {},   // et/0
        // 1 dominates its predecessor 3 but by definition does not strictly
        // dominate itself.
        {1},  // n1
        {1},  // n2
        {1},  // n3
    });

    TEST(dt.frontiers == ef);

    TEST(dt.dominates(0, 1));
    TEST(dt.dominates(0, 2));
    TEST(dt.dominates(0, 3));
    TEST(dt.dominates(1, 2));
    TEST(dt.dominates(1, 3));
    TEST(dt.dominates(2, 3));

    TEST(!dt.dominates(2, 2));
    TEST(!dt.dominates(1, 1));
    TEST(!dt.dominates(1, 0));
    TEST(!dt.dominates(3, 1));
}

void testDominance2(void) {
    using Node = Dominance::Node;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!0 ((brif (i8 1) !1 !2)))
            (!1 ((ret void)))
            (!2 ((brif (i8 1) !3 !4)))
            (!3 ((brif (i8 1) !2 !4)))
            (!4 ((ret void))) )))
    )");

    const ControlFlowGraph &cfg = ControlFlowGraph(p.functions[0].body.value());
    const Dominance &dt = Dominance(cfg, Dominance::Kind::DOM);

    static const Node &n4 = Node(4, "!4", std::vector<Node>());
    static const Node &n3 = Node(3, "!3", std::vector<Node>());
    static const Node &n2 = Node(2, "!2", {n3, n4});
    static const Node &n1 = Node(1, "!1", std::vector<Node>());
    static const Node &et = Node(0, "!0", {n1, n2});

    TEST(dt.tree == et);
    TEST(dt.unreachables.empty());

    std::vector<std::unordered_set<Index>> ef({
        {},      // et/0
        {},      // n1
        // n2 dominates n3 which is a predecessor of n2 and n2, by definition,
        // does not strictly dominate itself.
        {2},     // n2
        {2, 4},  // n3
        {},      // n4
    });
    TEST(dt.frontiers == ef);

    TEST(!dt.idom(0).has_value());
    TEST(dt.idom(1).has_value());
    TEST(dt.idom(1).value() == 0);
    TEST(dt.idom(2).has_value());
    TEST(dt.idom(2).value() == 0);
    TEST(dt.idom(3).has_value());
    TEST(dt.idom(3).value() == 2);
    TEST(dt.idom(4).has_value());
    TEST(dt.idom(4).value() == 2);

    TEST(dt.dominates(0, 1));
    TEST(dt.dominates(0, 2));
    TEST(dt.dominates(0, 3));
    TEST(dt.dominates(0, 4));
    TEST(dt.dominates(2, 3));
    TEST(dt.dominates(2, 4));

    TEST(!dt.dominates(0, 0));
    TEST(!dt.dominates(1, 2));
    TEST(!dt.dominates(1, 3));
    TEST(!dt.dominates(1, 4));
    TEST(!dt.dominates(3, 4));
    TEST(!dt.dominates(4, 3));
    TEST(!dt.dominates(2, 1));
    TEST(!dt.dominates(4, 0));
}

void testDominance3(void) {
    using Node = Dominance::Node;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!x ((ret void)))
            (!y ((ret void)))
            (!z ((ret void))))))
    )");

    const ControlFlowGraph &cfg = ControlFlowGraph(p.functions[0].body.value());
    const Dominance &dt = Dominance(cfg, Dominance::Kind::DOM);

    static const Node &x = Node(0, "!x", std::vector<Node>());
    static const Node &y = Node(1, "!y", std::vector<Node>());
    static const Node &z = Node(2, "!z", std::vector<Node>());

    TEST(dt.tree == x);
    static const std::vector<Node> &eu = {y, z};
    TEST(dt.unreachables == eu);

    TEST(!dt.idom(0).has_value());
    TEST(!dt.idom(1).has_value());
    TEST(!dt.idom(2).has_value());

    std::vector<std::unordered_set<Index>> ef({
        {},
        {},
        {},
    });
    TEST(dt.frontiers == ef);

    TEST(!dt.dominates(0, 0));
    TEST(!dt.dominates(0, 1));
    TEST(!dt.dominates(0, 2));
    TEST(!dt.dominates(1, 1));
    TEST(!dt.dominates(1, 2));
    TEST(!dt.dominates(2, 2));
    TEST(!dt.dominates(1, 0));
    TEST(!dt.dominates(2, 0));
    TEST(!dt.dominates(2, 1));
}

void testDominance4(void) {
    using Node = Dominance::Node;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!w ((br !y)))
            (!x ((ret void)))
            (!y ((ret void)))
            (!z ((ret void))))))
    )");

    const ControlFlowGraph &cfg = ControlFlowGraph(p.functions[0].body.value());
    const Dominance &dt = Dominance(cfg, Dominance::Kind::DOM);

    static const Node &z = Node(3, "!z", std::vector<Node>());
    static const Node &y = Node(2, "!y", std::vector<Node>());
    static const Node &x = Node(1, "!x", std::vector<Node>());
    static const Node &w = Node(0, "!w", {y});

    TEST(dt.tree == w);
    static const std::vector<Node> &eu = {x, z};
    TEST(dt.unreachables == eu);

    TEST(!dt.idom(0).has_value());
    TEST(!dt.idom(1).has_value());
    TEST(dt.idom(2).has_value());
    TEST(dt.idom(2).value() == 0);
    TEST(!dt.idom(3).has_value());

    std::vector<std::unordered_set<Index>> ef({
        {},
        {},
        {},
        {},
    });
    TEST(dt.frontiers == ef);

    TEST(dt.dominates(0, 2));

    TEST(!dt.dominates(0, 0));
    TEST(!dt.dominates(0, 1));
    TEST(!dt.dominates(0, 3));
    TEST(!dt.dominates(1, 1));
    TEST(!dt.dominates(1, 2));
    TEST(!dt.dominates(1, 3));
    TEST(!dt.dominates(2, 2));
    TEST(!dt.dominates(3, 3));
    TEST(!dt.dominates(1, 0));
    TEST(!dt.dominates(2, 0));
    TEST(!dt.dominates(2, 1));
    TEST(!dt.dominates(3, 2));
    TEST(!dt.dominates(3, 1));
    TEST(!dt.dominates(3, 0));
}

void testDominance5(void) {
    using Node = Dominance::Node;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!a ((brif (i8 0) !b !f)))
            (!b ((brif (i8 0) !c !d)))
            (!c ((brif (i8 0) !e1 !e2)))
            (!d ((brif (i8 0) !e1 !e2)))
            (!e1 ((br !f)))
            (!e2 ((br !f)))
            (!f ((ret void))))))
    )");

    const ControlFlowGraph &cfg = ControlFlowGraph(p.functions[0].body.value());
    const Dominance &dt = Dominance(cfg, Dominance::Kind::DOM);

    static const Node &f = Node(6, "!f", std::vector<Node>());
    static const Node &e2 = Node(5, "!e2", std::vector<Node>());
    static const Node &e1 = Node(4, "!e1", std::vector<Node>());
    static const Node &d = Node(3, "!d", std::vector<Node>());
    static const Node &c = Node(2, "!c", std::vector<Node>());
    static const Node &b = Node(1, "!b", {c, d, e1, e2});
    static const Node &a = Node(0, "!a", {b, f});

    TEST(dt.tree == a);
    TEST(dt.unreachables.empty());

    TEST(!dt.idom(0).has_value());
    TEST(dt.idom(1).has_value());
    TEST(dt.idom(1).value() == 0);
    TEST(dt.idom(2).has_value());
    TEST(dt.idom(2).value() == 1);
    TEST(dt.idom(3).has_value());
    TEST(dt.idom(3).value() == 1);
    TEST(dt.idom(4).has_value());
    TEST(dt.idom(4).value() == 1);
    TEST(dt.idom(5).has_value());
    TEST(dt.idom(5).value() == 1);
    TEST(dt.idom(6).has_value());
    TEST(dt.idom(6).value() == 0);

    std::vector<std::unordered_set<Index>> ef({
        {},      // a
        {6},     // b
        {4, 5},  // c
        {4, 5},  // d
        {6},     // e1
        {6},     // e2
        {},      // f
    });
    TEST(dt.frontiers == ef);
}

void testPostDominance1(void) {
    using Node = Dominance::Node;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!0 ((br !1)))
            (!1 ((br !2)))
            (!2 ((br !3)))
            (!3 ((ret void))))))
    )");

    const ControlFlowGraph &cfg = ControlFlowGraph(p.functions[0].body.value());
    const Dominance &pdt = Dominance(cfg, Dominance::Kind::POSTDOM);

    static const Node &n0 = Node(0, "!0", std::vector<Node>());
    static const Node &n1 = Node(1, "!1", {n0});
    static const Node &n2 = Node(2, "!2", {n1});
    static const Node &n3 = Node(3, "!3", {n2});

    TEST(pdt.tree == n3);
    TEST(pdt.unreachables.empty());

    TEST(pdt.dominates(3, 2));
    TEST(pdt.dominates(3, 1));
    TEST(pdt.dominates(3, 0));
    TEST(pdt.dominates(2, 1));
    TEST(pdt.dominates(2, 0));
    TEST(pdt.dominates(1, 0));

    TEST(!pdt.dominates(0, 0));
    TEST(!pdt.dominates(1, 1));
    TEST(!pdt.dominates(2, 2));
    TEST(!pdt.dominates(3, 3));
    TEST(!pdt.dominates(0, 1));
    TEST(!pdt.dominates(0, 2));
    TEST(!pdt.dominates(0, 3));
    TEST(!pdt.dominates(1, 2));
    TEST(!pdt.dominates(1, 3));
    TEST(!pdt.dominates(2, 3));
}

void testPostDominance2(void) {
    using Node = Dominance::Node;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i8 %c)) (
            (!0 ((brif %c !1 !2)))
            (!1 ((brif %c !2 !3)))
            (!2 ((brif %c !3 !2)))
            (!3 ((ret void))))))
    )");

    const ControlFlowGraph &cfg = ControlFlowGraph(p.functions[0].body.value());
    const Dominance &pdt = Dominance(cfg, Dominance::Kind::POSTDOM);

    static const Node &n0 = Node(0, "!0", std::vector<Node>());
    static const Node &n1 = Node(1, "!1", std::vector<Node>());
    static const Node &n2 = Node(2, "!2", std::vector<Node>());
    static const Node &n3 = Node(3, "!3", {n0, n1, n2});

    TEST(pdt.tree == n3);
    TEST(pdt.unreachables.empty());

    TEST(pdt.dominates(3, 2));
    TEST(pdt.dominates(3, 1));
    TEST(pdt.dominates(3, 0));

    TEST(!pdt.dominates(2, 1));
    TEST(!pdt.dominates(2, 0));
    TEST(!pdt.dominates(1, 0));
    TEST(!pdt.dominates(0, 0));
    TEST(!pdt.dominates(1, 1));
    TEST(!pdt.dominates(2, 2));
    TEST(!pdt.dominates(3, 3));
    TEST(!pdt.dominates(0, 1));
    TEST(!pdt.dominates(0, 2));
    TEST(!pdt.dominates(0, 3));
    TEST(!pdt.dominates(1, 2));
    TEST(!pdt.dominates(1, 3));
    TEST(!pdt.dominates(2, 3));
}

void testPostDominance3(void) {
    using Node = Dominance::Node;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i8 %c)) (
            (!a ((brif %c !b !c)))
            (!b ((br !z)))
            (!c ((br !z)))
            (!d ((brif %c !c !z)))
            (!e ((br !b)))
            (!f ((br !f)))
            (!z ((ret void))))))
    )");

    const ControlFlowGraph &cfg = ControlFlowGraph(p.functions[0].body.value());
    const Dominance &pdt = Dominance(cfg, Dominance::Kind::POSTDOM);

    static const Node &na = Node(0, "!a", std::vector<Node>());
    static const Node &nc = Node(2, "!c", std::vector<Node>());
    static const Node &nd = Node(3, "!d", std::vector<Node>());
    static const Node &ne = Node(4, "!e", std::vector<Node>());
    static const Node &nb = Node(1, "!b", {ne});
    static const Node &nz = Node(6, "!z", {na, nb, nc, nd});
    static const Node &nf = Node(5, "!f", std::vector<Node>());

    TEST(pdt.tree == nz);
    const std::vector<Node> &eu = {nf};
    TEST(pdt.unreachables == eu);

    TEST(pdt.dominates(6, 0));
    TEST(pdt.dominates(6, 1));
    TEST(pdt.dominates(6, 2));
    TEST(pdt.dominates(6, 3));
    TEST(pdt.dominates(6, 4));
    TEST(pdt.dominates(1, 4));

    TEST(!pdt.dominates(0, 0));
    TEST(!pdt.dominates(0, 1));
    TEST(!pdt.dominates(0, 2));
    TEST(!pdt.dominates(0, 3));
    TEST(!pdt.dominates(0, 4));
    TEST(!pdt.dominates(0, 5));
    TEST(!pdt.dominates(0, 6));
    TEST(!pdt.dominates(1, 0));
    TEST(!pdt.dominates(1, 1));
    TEST(!pdt.dominates(1, 2));
    TEST(!pdt.dominates(1, 3));
    TEST(!pdt.dominates(1, 5));
    TEST(!pdt.dominates(1, 6));
    TEST(!pdt.dominates(2, 0));
    TEST(!pdt.dominates(2, 1));
    TEST(!pdt.dominates(2, 2));
    TEST(!pdt.dominates(2, 3));
    TEST(!pdt.dominates(2, 4));
    TEST(!pdt.dominates(2, 5));
    TEST(!pdt.dominates(2, 6));
    TEST(!pdt.dominates(3, 0));
    TEST(!pdt.dominates(3, 1));
    TEST(!pdt.dominates(3, 2));
    TEST(!pdt.dominates(3, 3));
    TEST(!pdt.dominates(3, 4));
    TEST(!pdt.dominates(3, 5));
    TEST(!pdt.dominates(3, 6));
    TEST(!pdt.dominates(4, 0));
    TEST(!pdt.dominates(4, 1));
    TEST(!pdt.dominates(4, 2));
    TEST(!pdt.dominates(4, 3));
    TEST(!pdt.dominates(4, 4));
    TEST(!pdt.dominates(4, 5));
    TEST(!pdt.dominates(4, 6));
    TEST(!pdt.dominates(5, 0));
    TEST(!pdt.dominates(5, 1));
    TEST(!pdt.dominates(5, 2));
    TEST(!pdt.dominates(5, 3));
    TEST(!pdt.dominates(5, 4));
    TEST(!pdt.dominates(5, 5));
    TEST(!pdt.dominates(5, 6));
}
