#pragma once

#include "dialogue/editing/DialogueEditingTypes.h"

#include <map>
#include <string>
#include <vector>

namespace eve::dialogue_editing::detail {

struct CompiledRoute {
    std::string id;
    std::string label;
    std::string target;
};

struct CompiledNode {
    std::string                        id;
    std::string                        kind;
    std::map<std::string, std::string> properties;
    std::string                        next;
    std::vector<CompiledRoute>         routes;
};

struct CompiledDefinition {
    std::string               id;
    int                       version = 1;
    std::string               entry;
    std::vector<std::string>  parameters;
    std::vector<CompiledNode> nodes;
};

/** @brief Validate the complete graph and return owned records for either consumer.
 * @ownership Borrows immutable graph data only during this call. No callbacks or retained references.
 * @cost Traverses nodes, pins, edges and properties once per compile.
 */
[[nodiscard]] Result<CompiledDefinition> compileDefinition(const GraphDocumentData& graph);

}  // namespace eve::dialogue_editing::detail
