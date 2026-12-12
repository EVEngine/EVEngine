#pragma once
#include "common/Export.h"


#include "editor/EditorDocumentService.h"

#include <filesystem>
#include <functional>
#include <string>

namespace eve::editor {

/**
 * @brief Project-rooted JSON document store with sibling-temp atomic replacement.
 *
 * `content://` resolves under Content/ and `autosave://` under Saved/Autosave/.
 * Paths escaping the configured root are rejected. The revision check and
 * replacement are serialized per document using a sibling lock file on native
 * filesystems and an in-process lock on the browser's virtual filesystem.
 * A competing save returns Conflict and can be retried with a fresh revision.
 */
class EVENGINE_API_ORCHESTRATION DiskAtomicDocumentStore final : public IAtomicDocumentStore {
public:
    /** @brief Create a store rooted at a project directory. @param projectRoot Project root containing Content/. */
    explicit DiskAtomicDocumentStore(std::filesystem::path projectRoot);

    /** @brief Read and validate the latest atomic document envelope. */
    Result<StoredDocument> read(const std::string& resourceUri) const override;
    /** @brief CAS and atomically replace one document envelope on disk. */
    Result<StoredDocument> compareAndSwap(const std::string& resourceUri, Revision expectedRevision,
                                                const std::string& expectedContentHash,
                                                const EditorValue& content) override;

    /** @brief Resolve a logical URI to a canonical project path, or an empty path when rejected. */
    std::filesystem::path resolve(const std::string& resourceUri) const;
    /** @brief Test seam invoked under the write lock after temp write and before replacement. */
    void setBeforeReplaceHook(std::function<bool(const std::filesystem::path&)> hook) {
        beforeReplace_ = std::move(hook);
    }

private:
    static Result<StoredDocument> failure(EditorStatus status, const char* rule, std::string message);
    bool replace(const std::filesystem::path& temporary, const std::filesystem::path& destination) const;

    std::filesystem::path                             root_;
    std::function<bool(const std::filesystem::path&)> beforeReplace_;
};

/** @brief Persisted draft metadata used to decide whether recovery should be offered. */
struct AutosaveDraft {
    DocumentId    document;
    std::string   baseDiskHash;
    std::uint32_t schemaVersion = 1;
    Revision      editRevision  = 0;
    EditorValue   content;
};

/** @brief Autosave coordinator that never overwrites the formal document URI. */
class EVENGINE_API_ORCHESTRATION AutosaveService {
public:
    /**
     * @brief Create an autosave namespace.
     * @param store Non-owning atomic store that outlives this service.
     * @param projectId Stable project identity used in draft URIs.
     */
    AutosaveService(IAtomicDocumentStore* store, std::string projectId)
        /** @brief Store. */
        : store_(store), projectId_(std::move(projectId)) {}

    /** @brief Write one revisioned draft under autosave://project/document.draft. */
    Result<StoredDocument> writeDraft(const DocumentSnapshot& snapshot, const EditorValue& content);
    /** @brief Read and validate a draft, falling back to the legacy URI when the current URI is absent. */
    Result<AutosaveDraft> readDraft(const DocumentId& document) const;
    /** @brief True when a newer draft was based on the current formal disk content. */
    bool shouldOfferRecovery(const AutosaveDraft& draft, const DocumentSnapshot& formal) const;
    /** @brief Return the stable draft URI for one document. */
    std::string draftUri(const DocumentId& document) const;

private:
    IAtomicDocumentStore* store_ = nullptr;
    std::string           projectId_;
};

}  // namespace eve::editor
