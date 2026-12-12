#pragma once
#include "common/Export.h"
#include "common/LifetimeWitness.h"


#include "editing/EditingGraph.h"
#include "editing/EditingTaskService.h"

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace eve::material_editing {

using editing::Diagnostic;
using editing::DiagnosticSeverity;
using editing::DocumentId;
using editing::GraphConnectionDecision;
using editing::GraphDocument;
using editing::GraphDocumentData;
using editing::GraphEdgeRecord;
using editing::GraphNodeRecord;
using editing::GraphPinDirection;
using editing::GraphPinRecord;
using editing::IGraphDomainProvider;
using editing::Revision;
using editing::RuleId;
using editing::Status;
using editing::StableId;
using editing::StrongIdHash;
using editing::TaskContext;
using editing::TaskId;
using editing::TaskOutcome;
using editing::TaskService;
using editing::TaskState;
using editing::Value;
using editing::Result;
using EditorStatus = editing::Status;
using EditorValue = editing::Value;
using EditorDiagnostic = editing::Diagnostic;

/** @brief Compatibility aliases; canonical graph contracts live in editing. */
using GraphPinDirection       = editing::GraphPinDirection;
using GraphPinRecord          = editing::GraphPinRecord;
using GraphNodeRecord         = editing::GraphNodeRecord;
using GraphEdgeRecord         = editing::GraphEdgeRecord;
using GraphDocumentData       = editing::GraphDocumentData;
using GraphConnectionDecision = editing::GraphConnectionDecision;
using GraphDocument           = editing::GraphDocument;
using IGraphDomainProvider    = editing::IGraphDomainProvider;

/** @brief Material graph compilation value; artifact is published separately. */
struct MaterialCompileResult {
    EditorStatus                  status           = EditorStatus::Failed;
    Revision                      documentRevision = 0;
    std::string                   shaderArtifact;
    std::vector<EditorDiagnostic> diagnostics;
};

/** @brief Minimal material domain with typed pin validation and deterministic compile artifacts. */
class EVENGINE_API_BACKENDS MaterialGraphDomain final : public IGraphDomainProvider {
public:
    /** @brief Domain. */
    std::string             domain() const override { return "material"; }
    /** @brief Can connect. */
    GraphConnectionDecision canConnect(const GraphPinRecord& from, const GraphPinRecord& to) const override;
    /** @brief Compile a material graph without mutating preview state. */
    MaterialCompileResult compile(const GraphDocumentData& graph) const;
};

/**
 * @brief Revision-aware material compile result and preview publication service.
 *
 * Both synchronous compatibility and real background compilation share the
 * same result/publication contract.
 * @thread Call and destroy on the host thread servicing the borrowed queues.
 * @ownership Owns submitted work identities, while each queue owns its worker.
 */
class EVENGINE_API_BACKENDS MaterialEditorService {
public:
    /** @brief Create an empty compiler result service. */
    MaterialEditorService() = default;
    /** @brief Discard this service's asynchronous work in live queues. */
    ~MaterialEditorService();
    MaterialEditorService(const MaterialEditorService&)            = delete;
    MaterialEditorService& operator=(const MaterialEditorService&) = delete;

    /** @brief Compile and cache a task result. */
    [[nodiscard]] Result<TaskId> compile(const DocumentId& document, const GraphDocumentData& graph,
                                         const MaterialGraphDomain& domain);
    /**
     * @brief Queue a cancellable compile of an immutable graph snapshot.
     * @param document Material document owning the result.
     * @param graph Snapshot moved into the worker.
     * @param domain Compile rules copied into the worker.
     * @param tasks Borrowed queue, which may be destroyed before this service.
     * @return Task id for this MaterialEditorService or a rejection status.
     * @cost Moves the snapshot into one queue entry per call; graph compilation runs on the worker.
     */
    [[nodiscard]] Result<TaskId> compileAsync(const DocumentId& document, GraphDocumentData graph,
                                              const MaterialGraphDomain& domain, TaskService& tasks);
    /** @brief Request cancellation of an asynchronous compile task. */
    [[nodiscard]] Result<void> cancel(const TaskId& task);
    /** @brief Return one cached compile task result. */
    [[nodiscard]] Result<MaterialCompileResult> result(const TaskId& task) const;
    /** @brief Publish only a successful artifact compiled from the current revision. */
    Result<void> publishPreview(const DocumentId& document, Revision currentRevision, const TaskId& task);
    /** @brief Return the last successfully published artifact, if any. */
    std::string previewArtifact(const DocumentId& document) const;

private:
    struct AsyncTask {
        TaskService*    service;
        LifetimeWitness lifetime;
        TaskId          queueId;
    };
    struct Task {
        DocumentId            document;
        MaterialCompileResult result;
        std::optional<AsyncTask> async;
    };
    TaskId nextTaskId(const DocumentId& document);

    std::unordered_map<TaskId, Task, StrongIdHash<TaskId>>                tasks_;
    std::unordered_map<DocumentId, std::string, StrongIdHash<DocumentId>> previews_;
    std::uint64_t                                                               taskSequence_ = 0;
};

}  // namespace eve::material_editing
