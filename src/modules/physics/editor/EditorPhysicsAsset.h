#pragma once
#include "common/Export.h"


#include "editor/EditorAssetDatabase.h"
#include "physics/editing/PhysicsColliderAsset.h"

namespace eve::editor {

using PhysicsColliderAssetGeometry  = eve::physics_editing::PhysicsColliderAssetGeometry;
using IPhysicsColliderAssetResolver = eve::physics_editing::IPhysicsColliderAssetResolver;

/** @brief High-level AssetDB adapter for the storage-neutral physics resolver. */
class EVENGINE_API_EDITORS AssetDatabasePhysicsColliderResolver final : public IPhysicsColliderAssetResolver {
public:
    /**
     * @brief Bind a resolver to the editor's asset database.
     * @param database Asset database, or null for a resolver that refuses requests.
     * @ownership The resolver borrows the database.
     * @lifetime A non-null database must outlive the resolver.
     */
    explicit AssetDatabasePhysicsColliderResolver(const MemoryAssetDatabase* database) : database_(database) {}

    /**
     * @brief Resolve and validate the geometry of one collider asset.
     * @param reference Asset GUID or logical URI.
     * @param expectedKind Authored collider shape kind.
     * @return Owning geometry, or a diagnostic if the asset cannot supply it.
     * @thread The database's owning thread.
     * @reentrancy Does not invoke callbacks.
     * @cost Linear in the asset's vertex, index or sample count.
     */
    [[nodiscard]] Result<PhysicsColliderAssetGeometry> resolve(const std::string& reference,
                                                                     const std::string& expectedKind) const override;

private:
    const MemoryAssetDatabase* database_ = nullptr;
};

}  // namespace eve::editor
