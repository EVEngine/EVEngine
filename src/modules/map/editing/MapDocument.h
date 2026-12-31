#pragma once
#include "common/Export.h"


#include "map/editing/MapEditingTypes.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace eve::map_editing {

/** @brief Stable map layer descriptor used by outliner presenters. */
struct MapLayerRecord {
    StableId    id;
    std::string name;
    std::string kind    = "tile";
    bool        visible = true;
    bool        locked  = false;
    double      opacity = 1.0;
    int         order   = 0;
};

/** @brief Stable editable control point in a road or path spline. */
struct MapSplinePointRecord {
    StableId id;
    double   x     = 0.0;
    double   y     = 0.0;
    double   z     = 0.0;
    double   width = 4.0;
};

/** @brief Road spline authoring record independent from rendering/mesh generation. */
struct MapRoadRecord {
    StableId                          id;
    StableId                          layer;
    std::string                       name;
    std::string                       materialAsset;
    bool                              closed = false;
    std::vector<MapSplinePointRecord> points;
};

/** @brief Stable object placement stored on an object layer. */
struct MapPlacementRecord {
    StableId    id;
    StableId    layer;
    std::string asset;
    double      x         = 0.0;
    double      y         = 0.0;
    double      z         = 0.0;
    double      rotationX = 0.0;
    double      rotationY = 0.0;
    double      rotationZ = 0.0;
    double      scaleX    = 1.0;
    double      scaleY    = 1.0;
    double      scaleZ    = 1.0;
};

/** @brief Deterministic renderer-neutral road strip preview. */
struct MapRoadPreviewResult {
    EditorStatus                  status           = EditorStatus::Failed;
    Revision                      documentRevision = 0;
    StableId                      road;
    double                        centerlineLength = 0.0;
    EditorValue                   mesh;
    std::vector<EditorDiagnostic> diagnostics;
};

/** @brief Runtime-neutral sink receiving revision-tagged generated road meshes. */
class IMapRoadMeshSink {
public:
    /** @brief Releases IMapRoadMeshSink resources. */
    virtual ~IMapRoadMeshSink() = default;
    /** @brief Atomically publish or replace one generated road mesh tagged with its source revision.
     * @ownership Document id, road id and mesh are borrowed during the synchronous call. Copy data retained afterward.
     * @thread Call on the target owner thread.
     * @reentrancy The sink may advance the source document while publishing a revision-tagged snapshot.
     * @return The outcome of this publication. A failure leaves the previous published mesh intact.
     */
    [[nodiscard]] virtual Result<void> publishRoad(const std::string& document, const StableId& road, Revision revision,
                                                   const EditorValue& mesh) = 0;
    /** @brief Remove a previously published road mesh. */
    virtual Result<void> removeRoad(const std::string& document, const StableId& road) = 0;
};

/** @brief Imported object record before stable placement ids are assigned. */
struct MapObjectImportRecord {
    std::string sourceId;
    std::string asset;
    double      x = 0.0, y = 0.0, z = 0.0;
    double      rotationX = 0.0, rotationY = 0.0, rotationZ = 0.0;
    double      scaleX = 1.0, scaleY = 1.0, scaleZ = 1.0;
};

/** @brief Side-effect-free batch import plan for map object placements; operations is empty on failure. */
struct MapObjectImportPlan {
    EditorStatus                  status           = EditorStatus::Failed;
    Revision                      documentRevision = 0;
    std::vector<DomainOperation>  operations;
    std::vector<EditorDiagnostic> diagnostics;
};

/** @brief Layer, spline and placement editing capability for map presenters. */
class IMapStructureEditTarget {
public:
    /** @brief Releases IMapStructureEditTarget resources. */
    virtual ~IMapStructureEditTarget() = default;
    /** @brief Stable capability id for map structure operations. */
    static CapabilityId editorCapabilityId() { return CapabilityId("eve.editor.target.map-structure"); }
    /** @brief Enumerate layers in visual order. */
    virtual std::vector<MapLayerRecord> mapLayers() const = 0;
    /** @brief Enumerate roads in stable id order. */
    virtual std::vector<MapRoadRecord> mapRoads() const = 0;
    /** @brief Enumerate placements in stable id order. */
    virtual std::vector<MapPlacementRecord> mapPlacements() const = 0;
    /** @brief Plan reversible layer creation. */
    virtual Result<DomainOperation> makeCreateLayer(const MapLayerRecord& layer) const = 0;
    /** @brief Plan deletion of an empty layer. */
    virtual Result<DomainOperation> makeDeleteLayer(const StableId& layer) const = 0;
    /** @brief Plan reversible layer metadata replacement. */
    virtual Result<DomainOperation> makeSetLayer(const MapLayerRecord& layer) const = 0;
    /** @brief Plan reversible road creation or replacement. */
    virtual Result<DomainOperation> makeSetRoad(const MapRoadRecord& road) const = 0;
    /** @brief Plan reversible road deletion. */
    virtual Result<DomainOperation> makeDeleteRoad(const StableId& road) const = 0;
    /** @brief Plan reversible placement creation or replacement. */
    virtual Result<DomainOperation> makeSetPlacement(const MapPlacementRecord& placement) const = 0;
    /** @brief Plan reversible placement deletion. */
    virtual Result<DomainOperation> makeDeletePlacement(const StableId& placement) const = 0;
};

/** @brief UI-neutral map structure document with reversible domain operations. */
class EVENGINE_API_WORLD MapDocumentTarget final : public ::eve::editing::EditableTargetState,
                                                   public virtual IEditableTarget,
                                                   public IDomainOperationTarget,
                                                   public IDomainOperationTargetStaging,
                                                   public IMapStructureEditTarget {
public:
    /** @brief Map document target. */
    explicit MapDocumentTarget(std::string id);
    /** @brief Target id. */
    TargetId         targetId() const override { return TargetId(id_); }
    /** @brief Describe. */
    TargetDescriptor describe() const override;
    /** @brief Query an optional target capability. @return Borrowed pointer owned by this target, or null. @lifetime
     * Valid until this target is destroyed or mutated. */
    void*              queryCapability(const CapabilityId& capability) override;
    /** @brief Applies domain operation. */
    Result<void> applyDomainOperation(const DomainOperation& operation) override;
    /** @brief Clones domain state. */
    [[nodiscard]] std::unique_ptr<IDomainOperationTarget> cloneDomainState() const override;
    /** @brief Commits domain state. */
    [[nodiscard]] Result<void> commitDomainState(std::unique_ptr<IDomainOperationTarget> candidate) override;

    /** @brief Map layers. */
    std::vector<MapLayerRecord>     mapLayers() const override;
    /** @brief Map roads. */
    std::vector<MapRoadRecord>      mapRoads() const override;
    /** @brief Map placements. */
    std::vector<MapPlacementRecord> mapPlacements() const override;
    /** @brief Make create layer. */
    Result<DomainOperation>   makeCreateLayer(const MapLayerRecord& layer) const override;
    /** @brief Make delete layer. */
    Result<DomainOperation>   makeDeleteLayer(const StableId& layer) const override;
    /** @brief Make set layer. */
    Result<DomainOperation>   makeSetLayer(const MapLayerRecord& layer) const override;
    /** @brief Make set road. */
    Result<DomainOperation>   makeSetRoad(const MapRoadRecord& road) const override;
    /** @brief Make delete road. */
    Result<DomainOperation>   makeDeleteRoad(const StableId& road) const override;
    /** @brief Make set placement. */
    Result<DomainOperation>   makeSetPlacement(const MapPlacementRecord& placement) const override;
    /** @brief Make delete placement. */
    Result<DomainOperation>   makeDeletePlacement(const StableId& placement) const override;

    /** @brief Validate layers, spline geometry and placement references. */
    std::vector<EditorDiagnostic> validate() const;
    /** @brief Build a deterministic XZ road strip for viewport preview and budget diagnostics.
     * @cost Linear in the number of points and output triangles. Reuse a preview while its source revision matches.
     */
    MapRoadPreviewResult previewRoad(const StableId& road, int triangleBudget = 10000) const;
    /** @brief Capture deterministic map structure data. */
    EditorValue snapshotValue() const;
    /** @brief Atomically replace map structure from schema version one.
     * @note Existing content on locked layers is restored. Unknown fields are ignored.
     * @return Structured validation failure leaves the live document and revision intact.
     * @cost Parses and stages all records before replacing state; call on a document-load boundary.
     */
    [[nodiscard]] Result<void> loadSnapshot(const EditorValue& snapshot);

private:
    std::string                            id_;
    std::map<StableId, MapLayerRecord>     layers_;
    std::map<StableId, MapRoadRecord>      roads_;
    std::map<StableId, MapPlacementRecord> placements_;
};

/** @brief Publishes validated road previews while rejecting stale document revisions. */
class EVENGINE_API_WORLD MapRoadMeshPublisher {
public:
    /** @brief Generate and publish one road mesh to the supplied host sink.
     * @return A stale starting revision is rejected before invoking the sink. A submitted mesh retains its source
     * revision. The returned result describes the publication even if the sink edits the document synchronously.
     * @ownership Target, road id and sink are borrowed and remain alive throughout the call.
     * @thread Call on the target owner thread.
     * @cost Builds one bounded strip and calls its host sink. Coalesce publication by source revision.
     */
    [[nodiscard]] Result<void> publish(const MapDocumentTarget& document, const StableId& road,
                                       Revision expectedRevision, IMapRoadMeshSink& sink,
                                       int triangleBudget = 10000) const;
};

/** @brief Converts external object records into one atomic placement transaction plan. */
class EVENGINE_API_WORLD MapObjectImporter {
public:
    /** @brief Plan stable-id placement creation without mutating the map document. */
    MapObjectImportPlan plan(const MapDocumentTarget& document, const StableId& layer,
                             const std::vector<MapObjectImportRecord>& records, const std::string& idPrefix) const;
};

}  // namespace eve::map_editing
