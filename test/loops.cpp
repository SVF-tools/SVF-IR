#include <vector>

#include "SVFIR/Loops.h"

#include "test.h"

// We do not need operator== on Loop stuff except for testing,
// thus we implement it here in test, not in the library.
namespace SVFIR {

bool operator==(const Loop::Block &x, const Loop::Block &y) {
    return x.id == y.id && x.name == y.name;
}

bool operator==(const Loop &x, const Loop &y) {
    return x.blocks == y.blocks && x.subloops == y.subloops;
}

bool operator==(const LoopForest &x, const LoopForest &y) {
    return x.roots == y.roots;
}

}  // namespace SVFIR

using namespace SVFIR;

void testLoops1(void) {
    using Block = Loop::Block;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!0 ((br !1)))
            (!1 ((br !2)))
            (!2 ((ret void))))))
    )");

    const LoopForest &alf = p.functions[0].cfg.value().loops();

    TEST(alf.roots.empty());

    TEST(!alf.outermostLoop(0).has_value());
    TEST(!alf.outermostLoop(1).has_value());
    TEST(!alf.outermostLoop(2).has_value());

    TEST(!alf.innermostLoop(0).has_value());
    TEST(!alf.innermostLoop(1).has_value());
    TEST(!alf.innermostLoop(2).has_value());
}

void testLoops2(void) {
    using Block = Loop::Block;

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

    const LoopForest &alf = p.functions[0].cfg.value().loops();
    const std::vector<Loop> &er =
        {Loop(Block(1, "!1"), {Block(2, "!2"), Block(3, "!3")}, {})};

    TEST(alf.roots == er);

    TEST(!alf.outermostLoop(0).has_value());
    TEST(alf.outermostLoop(1).has_value());
    TEST(alf.outermostLoop(1).value() == er[0]);
    TEST(alf.outermostLoop(2).has_value());
    TEST(alf.outermostLoop(2).value() == er[0]);
    TEST(alf.outermostLoop(3).has_value());
    TEST(alf.outermostLoop(3).value() == er[0]);

    TEST(!alf.innermostLoop(0).has_value());
    TEST(alf.innermostLoop(1).has_value());
    TEST(alf.innermostLoop(1).value() == er[0]);
    TEST(alf.innermostLoop(2).has_value());
    TEST(alf.innermostLoop(2).value() == er[0]);
    TEST(alf.innermostLoop(3).has_value());
    TEST(alf.innermostLoop(3).value() == er[0]);
}

void testLoops3(void) {
    using Block = Loop::Block;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!0 ((brif (i8 2) !1 !3)))
            (!1 ((br !1)))
            (!2 ((br !2)))
            (!3 ((br !4)))
            (!4 ((br !3))))))
    )");

    const LoopForest &alf = p.functions[0].cfg.value().loops();
    const std::vector<Loop> &er = {
        Loop(Block(1, "!1"), {}, {}),
        Loop(Block(2, "!2"), {}, {}),
        Loop(Block(3, "!3"), {Block(4, "!4")}, {})
    };

    TEST(alf.roots == er);

    TEST(!alf.outermostLoop(0).has_value());
    TEST(alf.outermostLoop(1).has_value());
    TEST(alf.outermostLoop(1).value() == er[0]);
    TEST(alf.outermostLoop(2).has_value());
    TEST(alf.outermostLoop(2).value() == er[1]);
    TEST(alf.outermostLoop(3).has_value());
    TEST(alf.outermostLoop(3).value() == er[2]);

    TEST(!alf.innermostLoop(0).has_value());
    TEST(alf.innermostLoop(1).has_value());
    TEST(alf.innermostLoop(1).value() == er[0]);
    TEST(alf.innermostLoop(2).has_value());
    TEST(alf.innermostLoop(2).value() == er[1]);
    TEST(alf.innermostLoop(3).has_value());
    TEST(alf.innermostLoop(3).value() == er[2]);
}

void testLoops4(void) {
    using Block = Loop::Block;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!0 ((br !1)))
            (!1 ((brif (i8 1) !1 !3)))
            (!2 ((br !2)))
            (!3 ((br !4)))
            (!4 ((brif (i8 1) !3 !1))))))
    )");

    const LoopForest &alf = p.functions[0].cfg.value().loops();

    const Block &b1 = Block(1, "!1");
    const Block &b2 = Block(2, "!2");
    const Block &b3 = Block(3, "!3");
    const Block &b4 = Block(4, "!4");
    const std::vector<Loop> &er = {
        Loop(b1, {b3, b4}, {Loop(b3, {b4}, {})}),
        Loop(b2, {}, {})
    };

    TEST(alf.roots == er);

    TEST(!alf.outermostLoop(0).has_value());
    TEST(alf.outermostLoop(1).has_value());
    TEST(alf.outermostLoop(1).value() == er[0]);
    TEST(alf.outermostLoop(2).has_value());
    TEST(alf.outermostLoop(2).value() == er[1]);
    TEST(alf.outermostLoop(3).has_value());
    TEST(alf.outermostLoop(3).value() == er[0]);
    TEST(alf.outermostLoop(4).has_value());
    TEST(alf.outermostLoop(4).value() == er[0]);

    TEST(!alf.innermostLoop(0).has_value());
    TEST(alf.innermostLoop(1).has_value());
    TEST(alf.innermostLoop(1).value() == er[0]);
    TEST(alf.innermostLoop(2).has_value());
    TEST(alf.innermostLoop(2).value() == er[1]);
    TEST(alf.innermostLoop(3).has_value());
    TEST(alf.innermostLoop(3).value() == er[0].subloops[0]);
    TEST(alf.innermostLoop(4).has_value());
    TEST(alf.innermostLoop(4).value() == er[0].subloops[0]);
}

void testLoops5(void) {
    using Block = Loop::Block;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!0 ((brif (i8 1) !1 !3)))
            (!1 ((brif (i8 1) !1 !2)))
            (!2 ((brif (i8 1) !4 !6)))
            (!3 ((br !3)))
            (!4 ((brif (i8 1) !5 !x)))
            (!5 ((brif (i8 1) !4 !1)))
            (!6 ((br !7)))
            (!7 ((brif (i8 1) !8 !9)))
            (!8 ((br !9)))
            (!9 ((br !6)))
            (!x ((brif (i8 1) !x !5)))
          )))
    )");

    const LoopForest &alf = p.functions[0].cfg.value().loops();

    const Block &b1 = Block(1, "!1");
    const Block &b2 = Block(2, "!2");
    const Block &b3 = Block(3, "!3");
    const Block &b4 = Block(4, "!4");
    const Block &b5 = Block(5, "!5");
    const Block &b6 = Block(6, "!6");
    const Block &b7 = Block(7, "!7");
    const Block &b8 = Block(8, "!8");
    const Block &b9 = Block(9, "!9");
    const Block &bx = Block(10, "!x");
    const std::vector<Loop> &er = {
        Loop(b1, {b2, b4, b5, bx}, {Loop(b4, {b5, bx}, {Loop(bx, {}, {})})}),
        Loop(b3, {}, {}),
        Loop(b6, {b7, b8, b9}, {})
    };

    TEST(alf.roots == er);

    TEST(!alf.outermostLoop(0).has_value());
    TEST(alf.outermostLoop(1).has_value());
    TEST(alf.outermostLoop(1).value() == er[0]);
    TEST(alf.outermostLoop(2).has_value());
    TEST(alf.outermostLoop(2).value() == er[0]);
    TEST(alf.outermostLoop(3).has_value());
    TEST(alf.outermostLoop(3).value() == er[1]);
    TEST(alf.outermostLoop(4).has_value());
    TEST(alf.outermostLoop(4).value() == er[0]);
    TEST(alf.outermostLoop(5).has_value());
    TEST(alf.outermostLoop(5).value() == er[0]);
    TEST(alf.outermostLoop(6).has_value());
    TEST(alf.outermostLoop(6).value() == er[2]);
    TEST(alf.outermostLoop(7).has_value());
    TEST(alf.outermostLoop(7).value() == er[2]);
    TEST(alf.outermostLoop(8).has_value());
    TEST(alf.outermostLoop(8).value() == er[2]);
    TEST(alf.outermostLoop(9).has_value());
    TEST(alf.outermostLoop(9).value() == er[2]);
    TEST(alf.outermostLoop(10).has_value());
    TEST(alf.outermostLoop(10).value() == er[0]);

    TEST(!alf.innermostLoop(0).has_value());
    TEST(alf.innermostLoop(1).has_value());
    TEST(alf.innermostLoop(1).value() == er[0]);
    TEST(alf.innermostLoop(2).has_value());
    TEST(alf.innermostLoop(2).value() == er[0]);
    TEST(alf.innermostLoop(3).has_value());
    TEST(alf.innermostLoop(3).value() == er[1]);
    TEST(alf.innermostLoop(4).has_value());
    TEST(alf.innermostLoop(4).value() == er[0].subloops[0]);
    TEST(alf.innermostLoop(5).has_value());
    TEST(alf.innermostLoop(5).value() == er[0].subloops[0]);
    TEST(alf.innermostLoop(6).has_value());
    TEST(alf.innermostLoop(6).value() == er[2]);
    TEST(alf.innermostLoop(7).has_value());
    TEST(alf.innermostLoop(7).value() == er[2]);
    TEST(alf.innermostLoop(8).has_value());
    TEST(alf.innermostLoop(8).value() == er[2]);
    TEST(alf.innermostLoop(9).has_value());
    TEST(alf.innermostLoop(9).value() == er[2]);
    TEST(alf.innermostLoop(10).has_value());
    TEST(alf.innermostLoop(10).value() == er[0].subloops[0].subloops[0]);
}

void testLoops6(void) {
    using Block = Loop::Block;

    static const Program &p = INSIST_PARSE(R"(
        (preamble (version 0.0) (source hand))
        (variables)
        (functions
          (@f void ((i32 %x)) (
            (!0 ((brif (i8 1) !1 !3)))
            (!1 ((brif (i8 1) !1 !2)))
            (!2 ((brif (i8 1) !4 !6)))
            (!3 ((brif (i8 1) !3 !2)))
            (!4 ((brif (i8 1) !5 !x)))
            (!5 ((brif (i8 1) !4 !1)))
            (!6 ((br !7)))
            (!7 ((brif (i8 1) !7 !8)))
            (!8 ((brif (i8 1) !8 !9)))
            (!9 ((br !6)))
            (!x ((brif (i8 1) !x !5)))
          )))
    )");

    const LoopForest &alf = p.functions[0].cfg.value().loops();

    const Block &b1 = Block(1, "!1");
    const Block &b2 = Block(2, "!2");
    const Block &b3 = Block(3, "!3");
    const Block &b4 = Block(4, "!4");
    const Block &b5 = Block(5, "!5");
    const Block &b6 = Block(6, "!6");
    const Block &b7 = Block(7, "!7");
    const Block &b8 = Block(8, "!8");
    const Block &b9 = Block(9, "!9");
    const Block &bx = Block(10, "!x");
    const std::vector<Loop> &er = {
        Loop(b1, {}, {}),
        Loop(b3, {}, {}),
        Loop(b4, {b5, bx}, {Loop(bx, {}, {})}),
        Loop(b6, {b7, b8, b9}, {Loop(b7, {}, {}), Loop(b8, {}, {})})
    };

    TEST(alf.roots == er);

    TEST(!alf.outermostLoop(0).has_value());
    TEST(alf.outermostLoop(1).has_value());
    TEST(alf.outermostLoop(1).value() == er[0]);
    TEST(!alf.outermostLoop(2).has_value());
    TEST(alf.outermostLoop(3).has_value());
    TEST(alf.outermostLoop(3).value() == er[1]);
    TEST(alf.outermostLoop(4).has_value());
    TEST(alf.outermostLoop(4).value() == er[2]);
    TEST(alf.outermostLoop(5).has_value());
    TEST(alf.outermostLoop(5).value() == er[2]);
    TEST(alf.outermostLoop(6).has_value());
    TEST(alf.outermostLoop(6).value() == er[3]);
    TEST(alf.outermostLoop(7).has_value());
    TEST(alf.outermostLoop(7).value() == er[3]);
    TEST(alf.outermostLoop(8).has_value());
    TEST(alf.outermostLoop(8).value() == er[3]);
    TEST(alf.outermostLoop(9).has_value());
    TEST(alf.outermostLoop(9).value() == er[3]);
    TEST(alf.outermostLoop(10).has_value());
    TEST(alf.outermostLoop(10).value() == er[2]);

    TEST(!alf.innermostLoop(0).has_value());
    TEST(alf.innermostLoop(1).has_value());
    TEST(alf.innermostLoop(1).value() == er[0]);
    TEST(!alf.innermostLoop(2).has_value());
    TEST(alf.innermostLoop(3).has_value());
    TEST(alf.innermostLoop(3).value() == er[1]);
    TEST(alf.innermostLoop(4).has_value());
    TEST(alf.innermostLoop(4).value() == er[2]);
    TEST(alf.innermostLoop(5).has_value());
    TEST(alf.innermostLoop(5).value() == er[2]);
    TEST(alf.innermostLoop(6).has_value());
    TEST(alf.innermostLoop(6).value() == er[3]);
    TEST(alf.innermostLoop(7).has_value());
    TEST(alf.innermostLoop(7).value() == er[3].subloops[0]);
    TEST(alf.innermostLoop(8).has_value());
    TEST(alf.innermostLoop(8).value() == er[3].subloops[1]);
    TEST(alf.innermostLoop(9).has_value());
    TEST(alf.innermostLoop(9).value() == er[3]);
    TEST(alf.innermostLoop(10).has_value());
    TEST(alf.innermostLoop(10).value() == er[2].subloops[0]);
}
