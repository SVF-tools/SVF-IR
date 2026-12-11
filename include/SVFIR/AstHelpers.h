#ifndef ASTHELPERS_H
#define ASTHELPERS_H

#include "Ast.h"

namespace SVFIR {

/// Return the Span associated with the given AST node.
Span span(const AnyNode &);

/// Return all identifiers, if any, held by a Val. This comes down to the
/// Val being an Id or it having a SeqConstant holding Ids.
std::vector<Id> valIds(const Val &);

}  // namespace SVFIR

#endif // ASTHELPERS_H
