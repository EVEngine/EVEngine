#pragma once
#include <Poco/JSON/Object.h>
#include <string>
#include <string_view>
#include "common/Export.h"

namespace eve::dev {
/** @brief True for the frame snapshot MCP family. */
[[nodiscard]] EVENGINE_API_FOUNDATION bool isMcpFrameCaptureTool(std::string_view name);
/** @brief Main-thread tool dispatch; workers only access immutable CPU leases. */
[[nodiscard]] EVENGINE_API_FOUNDATION std::string callMcpFrameCaptureTool(std::string_view        name,
                                                                          Poco::JSON::Object::Ptr args);
/** @brief Main-thread dispatch for a capture owned by an accepted input batch. */
[[nodiscard]] std::string callInputBatchFrameTool(std::string_view name, Poco::JSON::Object::Ptr args);
/** @brief Revoke connection-owned captures and jobs when the client changes. */
void resetConnectionFrameCapture();
/** @brief Comma-separated schemas for tools/list. */
[[nodiscard]] EVENGINE_API_FOUNDATION std::string_view mcpFrameCaptureSchemas();
/** @brief Sample a requested Play observation immediately after presentation, on the game-loop thread. */
void samplePresentedCaptureObservation(bool presented);
/** @brief Main-thread provider reset; workers observe cancellation before publishing files. */
EVENGINE_API_FOUNDATION void resetMcpFrameCapture();
}  // namespace eve::dev
