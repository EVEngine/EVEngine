#pragma once

#include "map/level/editing/FieldTargets.h"
#include "map/level/editing/TileBuffer.h"

#include <memory>
#include <string>
#include <utility>

namespace eve::level_editor::detail {

// Native owners only: no VM roots survive a factory call or VM shutdown.
// These binding adapters are private to level authoring; domain APIs stay borrowed.
struct ScriptTileBuffer {
    std::shared_ptr<level_editing::TileBuffer> value;
};

struct ScriptTileTarget {
    struct Storage {
        Storage(std::string id, std::shared_ptr<level_editing::TileBuffer> owner)
            : buffer(std::move(owner)), target(std::move(id), buffer.get()) {}

        std::shared_ptr<level_editing::TileBuffer> buffer;
        level_editing::TileBufferTarget            target;
    };

    ScriptTileTarget(std::string id, std::shared_ptr<level_editing::TileBuffer> buffer) {
        auto storage = std::make_shared<Storage>(std::move(id), std::move(buffer));
        // The alias keeps the backing buffer alive until the final script/session owner releases it.
        value = std::shared_ptr<level_editing::TileBufferTarget>(storage, &storage->target);
    }

    std::shared_ptr<level_editing::TileBufferTarget> value;
};

}  // namespace eve::level_editor::detail
