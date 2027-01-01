#include <cstdlib>
#include <iostream>
#include <iomanip>

#include "test.h"

#include "cfg.cpp"
#include "dominance.cpp"
#include "linker.cpp"
#include "loops.cpp"
#include "validation.cpp"
#include "svfir.cpp"
#include "unify-returns.cpp"

/// Runs all of the tests in tests, in order, printing a message at the end.
/// Note, testFunctions using TEST do short-circuit but runTests going through
/// the vector tests will not. Similarly with printing messages in the middle.
/// Returns true if all tests passed, otherwise false.
bool runTests(const std::string &title, const std::vector<TestFunction> &tests) {
    unsigned int successes = 0;
    unsigned int failures = 0;
    for (size_t i = 0; i < tests.size(); ++i) {
        const TestFunction &tf = tests[i];
        try {
            tf();
            ++successes;
        } catch (ContractError &ce) {
            std::cerr
                << "[" << title << ":" << i << "] "
                << "Contract violated: " << ce.what() << std::endl;
            ++failures;
        } catch (TestError &te) {
            std::cerr
                << "[" << title << ":" << i << "] "
                << "Test failed: " << te.what() << std::endl;
            ++failures;
        }
    }

    std::cout
        << std::setw(25) << title << std::setw(0) << " | "
        << successes << " passed, " << failures << " failed."
        << std::endl;

    return failures == 0;
}

int main(void) {
    bool success = true;

    // svfir.cpp ///////////////////////////////////////////////////////////////
    success &= runTests("roundtrip", {roundtrip});
    success &= runTests("DOT graph", {dominatorTreeDotGraph});

    // linker.cpp //////////////////////////////////////////////////////////////
    success &= runTests("Linker", {testLinkErrs, testLinker});

    // validation.cpp //////////////////////////////////////////////////////////
    success &= runTests(
        "Validation",
        {
            testCheckConstantTypes,
            testCheckTerminatingStmts,
            testCheckDuplicateVars,
            testCheckDuplicateBlocks,
            testCheckVarargStmts,
            testCheckUndeclaredBlocks,
            testCheckUndeclaredGlobals,
            testCheckEntryPredecessors,
            testCheckPhiStmtArgs,
            testCheckLocalDefBeforeUse
        });

    // cfg.cpp /////////////////////////////////////////////////////////////////
    success &= runTests("CFG", {testCfg1, testCfg2, testCfg3, testCfg4});

    // dominance.cpp ///////////////////////////////////////////////////////////
    success &= runTests(
        "Dominance",
        {
            testDominance1,
            testDominance2,
            testDominance3,
            testDominance4,
            testDominance5,
            testPostDominance1,
            testPostDominance2,
            testPostDominance3
        }
    );

    // dominance.cpp ///////////////////////////////////////////////////////////
    success &= runTests(
        "Return unification",
        {
            testUnifyReturns1,
            testUnifyReturns2,
            testUnifyReturns3,
            testUnifyReturns4
        }
    );

    // loops.cpp ///////////////////////////////////////////////////////////////
    success &= runTests(
        "Loops",
        {
            testLoops1,
            testLoops2,
            testLoops3,
            testLoops4,
            testLoops5,
            testLoops6
        }
    );

    return success ? EXIT_SUCCESS : EXIT_FAILURE;
}
