#include "map/editing/TileLayerTarget.h"

#include "map/TileLayer.h"

#include <utility>

namespace eve::map_editing {
namespace {
bool contains(map::TileLayer& layer, int x, int y) {
    return x >= 0 && y >= 0 && x < layer.getMapWidth() && y < layer.getMapHeight();
}
}  // namespace

TileLayerTarget::TileLayerTarget(std::string id, map::TileLayer* layer)
    : id_(std::move(id)), layer_(ecs::handle_of(layer)) {}

map::TileLayer* TileLayerTarget::layer() const {
    return layer_.table == ecs::current() ? static_cast<map::TileLayer*>(ecs::try_get(layer_)) : nullptr;
}
std::uint64_t TileLayerTarget::revision() const {
    auto* live = layer();
    return live ? live->tiles()->revision : 0;
}
int TileLayerTarget::width() const {
    auto* live = layer();
    return live ? live->getMapWidth() : 0;
}
int TileLayerTarget::height() const {
    auto* live = layer();
    return live ? live->getMapHeight() : 0;
}
bool TileLayerTarget::containsCell(int x, int y) const {
    auto* live = layer();
    return live && contains(*live, x, y);
}
int TileLayerTarget::readInt(int x, int y) const {
    auto* live = layer();
    return live && contains(*live, x, y) ? live->getTile(x, y) : 0;
}
editing::FieldWriteStatus TileLayerTarget::writeInt(int x, int y, int value) {
    auto* live = layer();
    if (!live || !contains(*live, x, y)) return editing::FieldWriteStatus::Rejected;
    if (live->getTile(x, y) == value) return editing::FieldWriteStatus::Unchanged;
    live->setTile(x, y, value);
    dirty_.include(x, y);
    return editing::FieldWriteStatus::Applied;
}

std::unique_ptr<TileLayerTarget> createTileLayerTarget(std::string id, map::TileLayer* layer) {
    return std::make_unique<TileLayerTarget>(std::move(id), layer);
}

}  // namespace eve::map_editing
