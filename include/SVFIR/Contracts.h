#ifndef CONTRACTS_H
#define CONTRACTS_H

#include <cstdlib>
#include <iostream>
#include <string>
#include <stdexcept>

// std::logic_errors appear to get shown by both modern Clang and modern GCC.
struct ContractError : public std::logic_error
{
    ContractError(const std::string &msg) : std::logic_error(msg) { }
};

/// Throws a ContractError When expr evaluates to false.
#define insist(expr)\
    if (!(expr)) {\
        throw(ContractError(\
            "Insisted '" #expr "'"\
            " at " __FILE__ ":" + std::to_string(__LINE__) + ". "\
        ));\
    }

/// Throws a ContractError when reached.
#define unreachable()\
    throw(ContractError(\
        "Reached unreachable at " __FILE__ ":" + std::to_string(__LINE__)\
    ));

#endif  // CONTRACTS_H
