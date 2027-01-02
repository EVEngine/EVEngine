#pragma once
#include <string>
#include "common/AsyncTask.h"

namespace eve::filesystem {
class Filesystem;
/**
 * @brief Read a complete virtual file, including embedded NUL bytes. Empty files succeed.
 * @ownership All file tasks own inputs. Dropping a handle detaches the request.
 * @thread Submit on game thread after Filesystem and Thread initialization. FIFO across async file calls.
 * @reentrancy No script callbacks. Keep mounts stable until completion.
 * @cost One file-sized allocation per read. Consume or release handles promptly.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<AsyncTask<std::string>> readAsync(std::string path);
/** @brief Queue a binary-safe write in the configured write directory. Not crash atomic.
 * @thread Game thread. No callbacks. Owns the bytes until written.
 * @cost File-sized payload retained until execution. Batch small writes.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<AsyncTask<void>> writeAsync(std::string path, std::string bytes);
/** @brief Queue an atomic save of already serialized bytes. Captures the save root at submission.
 * @thread Game thread. Borrows fs for this call only. No callbacks.
 * @cost One temporary file and flush per save. Coalesce frequent snapshots.
 */
[[nodiscard]] EVENGINE_API_FOUNDATION Result<AsyncTask<void>> writeTextAtomicAsync(Filesystem& fs, std::string path,
                                                                                   std::string bytes);
namespace detail {
/** @brief Game-thread barrier before PhysFS teardown or switching save roots. No callbacks.
 * @cost Waits for outstanding file operations, only at lifecycle boundaries.
 */
void drainFileTasks();
}  // namespace detail
}  // namespace eve::filesystem
