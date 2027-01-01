#pragma once
#include "common/AsyncTask.h"
#include "common/Export.h"
#include "common/Value.h"


#include "ByteData.h"
#include "CompressedData.h"
#include "Compressor.h"
#include "DataCodecs.h"
#include "DataView.h"
#include "HashFunction.h"
#include "JsonDocument.h"
#include "XmlDocument.h"

#include "common/Module.h"
#include "common/Result.h"

#include <memory>

#include <string>

namespace ssq {
class Object;
}

namespace eve
{
namespace data
{

struct ScriptDataView;

/** @brief ContainerType public API. */
enum ContainerType
{
	CONTAINER_DATA,
	CONTAINER_STRING,
	CONTAINER_MAX_ENUM
};

/**
 * @brief Hash the input, producing an set of bytes as output.
 *
 * @param[in] function The selected hash function.
 * @param[in] input The input data to hash.
 * @return An std::string of bytes, representing the result of the hash
 *         function.
 **/
EVENGINE_API_FOUNDATION std::string hash(std::string function, Data *input);
/** @brief Hash. */
EVENGINE_API_FOUNDATION std::string hash(std::string function, const char *input, uint64_t size);
/** @brief Hash. */
EVENGINE_API_FOUNDATION void        hash(std::string function, Data *input, HashFunction::Value &output);
/** @brief Hash. */
EVENGINE_API_FOUNDATION void hash(std::string function, const char *input, uint64_t size, HashFunction::Value &output);


/** @brief EVENGINE_API_FOUNDATION public API. */
class EVENGINE_API_FOUNDATION DataModule : public Module {
public:
	Module_REG(DataModule);
	/** @brief Data module. */
	DataModule();
	/** @brief Data module. */
	virtual ~DataModule();

	/** @brief Creates a data view. @ownership Caller deletes unless documented otherwise. */
	DataView *newDataView(Data *data, size_t offset, size_t size);
	/** @brief Creates a byte data. @ownership Caller deletes unless documented otherwise. */
	ByteData *newByteData(size_t size);
	/** @brief Creates a byte data. @ownership Caller deletes unless documented otherwise. */
	ByteData *newByteData(const void *d, size_t size);
	/** @brief Creates a byte data. @ownership Caller deletes unless documented otherwise. */
	ByteData *newByteData(void *d, size_t size, bool own);

        /** @brief Creates a mutable JSON object document. @ownership Caller deletes. */
        [[nodiscard]] JsonDocument *newJsonDocument();
        /** @brief Parses complete JSON text into a caller-owned document.
         * @return Owning document or ParseError. @cost Linear in text size, with DOM allocation. */
        [[nodiscard]] Result<std::unique_ptr<JsonDocument>> decodeJson(const std::string &text);
        /** @brief Parses JSON from a borrowed byte buffer, read only for this call.
         * @return Owning document or a diagnostic. @cost Linear in bytes, with DOM allocation. */
        [[nodiscard]] Result<std::unique_ptr<JsonDocument>> decodeJson(const Data *data);
        /** @brief Serializes a borrowed JSON document read only for this call.
         * @return Owning text or a diagnostic. @cost Linear in serialized size. */
        [[nodiscard]] Result<std::string> encodeJson(const JsonDocument *doc, bool pretty = false);
        /** @brief Serializes a borrowed JSON document into independent bytes.
         * @return Owning bytes or a diagnostic. @cost Linear in serialized size. */
        [[nodiscard]] Result<std::unique_ptr<ByteData>> encodeJsonData(const JsonDocument *doc, bool pretty = false);

        /** @brief Creates a mutable XML document. @ownership Caller deletes. */
        [[nodiscard]] XmlDocument *newXmlDocument();
        /** @brief Parses complete XML text into a caller-owned document.
         * @return Owning document or ParseError. @cost Linear in text size, with DOM allocation. */
        [[nodiscard]] Result<std::unique_ptr<XmlDocument>> decodeXml(const std::string &text);
        /** @brief Parses XML from a borrowed byte buffer, read only for this call.
         * @return Owning document or a diagnostic. @cost Linear in bytes, with DOM allocation. */
        [[nodiscard]] Result<std::unique_ptr<XmlDocument>> decodeXml(const Data *data);
        /** @brief Serializes a borrowed XML document read only for this call.
         * @return Owning text or a diagnostic. @cost Linear in serialized size. */
        [[nodiscard]] Result<std::string> encodeXml(const XmlDocument *doc, bool pretty = false);
        /** @brief Serializes a borrowed XML document into independent bytes.
         * @return Owning bytes or a diagnostic. @cost Linear in serialized size. */
        [[nodiscard]] Result<std::unique_ptr<ByteData>> encodeXmlData(const XmlDocument *doc, bool pretty = false);

    private:
        [[nodiscard]] ByteData       *newScriptByteData(size_t size);
        [[nodiscard]] ScriptDataView *newScriptDataView(const ssq::Object &source, size_t offset, size_t size);
        [[nodiscard]] JsonDocument   *decodeScriptJson(const std::string &text);
        [[nodiscard]] XmlDocument    *decodeScriptXml(const std::string &text);


        /** @brief Submit owned JSON text on the game thread. No worker VM access or callbacks.
         * @cost Worker parses the full input. Script projection costs one traversal on consumption.
         */
        [[nodiscard]] Result<AsyncTask<Value>> decodeJsonAsync(std::string text);
        /** @brief Encode an owned value snapshot to a JSON string on a worker.
         * @thread Submit on the game thread. No VM references retained.
         * @cost Script snapshot traverses the input once on submission. Batch small values.
         */
        [[nodiscard]] Result<AsyncTask<Value>> encodeJsonAsync(Value value);
};  // DataModule

} // data
} // eve
