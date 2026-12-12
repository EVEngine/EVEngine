#pragma once
#include "common/Export.h"


#include "CompressedData.h"
#include "Compressor.h"
#include "HashFunction.h"
#include "DataView.h"
#include "ByteData.h"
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
 * @brief Compresses a block of memory using the given compression format.
 *
 * @param format The compression format to use.
 * @param rawbytes The data to compress.
 * @param rawsize The size in bytes of the data to compress.
 * @param level The amount of compression to apply (between 0 and 9.)
 *              A value of -1 indicates the default amount of compression.
 *              Specific formats may not use every level.
 * @return The newly compressed data.
 * @ownership Caller owns the returned CompressedData and releases it through its documented destroy path.
 * @lifetime The returned data is independent of rawbytes and remains valid until released.
 **/
EVENGINE_API_FOUNDATION CompressedData *compress(std::string format, const char *rawbytes, size_t rawsize,
                                                 int level = -1);

/**
 * @brief Decompresses existing compressed data into raw bytes.
 *
 * @param[in] data The compressed data to decompress.
 * @param[out] decompressedsize The size in bytes of the decompressed data.
 * @return The newly decompressed data (allocated with new[]).
 * @ownership Caller owns the returned buffer and releases it with delete[].
 * @lifetime The returned buffer is independent of the compressed input and remains valid until freed.
 **/
EVENGINE_API_FOUNDATION char *decompress(CompressedData *data, size_t &decompressedsize);

/**
 * @brief Decompresses existing compressed data into raw bytes.
 *
 * @param[in] format The compression format the data is in.
 * @param[in] cbytes The compressed data to decompress.
 * @param[in] compressedsize The size in bytes of the compressed data.
 * @param[in,out] rawsize On input, the size in bytes of the original
 *               uncompressed data, or 0 if unknown. On return, the size in
 *               bytes of the newly decompressed data.
 * @return The newly decompressed data (allocated with new[]).
 **/
EVENGINE_API_FOUNDATION char *decompress(std::string format, const char *cbytes, size_t compressedsize,
                                         size_t &rawsize);

/**
 * @brief Encodes raw bytes (e.g. hex / base64) into a text buffer.
 * @param format The encoding format ("hex" or "base64").
 * @param src The raw bytes to encode.
 * @param srclen Size in bytes of src.
 * @param[out] dstlen Receives the encoded length in bytes.
 * @param linelen Line width for the encoded output (0 = single line).
 * @return The newly allocated encoded buffer (allocated with new[]; caller frees).
 * @ownership Caller owns the returned buffer and releases it with delete[].
 * @lifetime The returned buffer is independent of src and remains valid until freed.
 * @throws eve::Exception on an unsupported format.
 **/
EVENGINE_API_FOUNDATION char *encode(std::string format, const char *src, size_t srclen, size_t &dstlen,
                                     size_t linelen = 0);

/**
 * @brief Decodes a text buffer (hex / base64) back into raw bytes.
 * @param format The encoding format ("hex" or "base64").
 * @param src The encoded text.
 * @param srclen Size in bytes of src.
 * @param[out] dstlen Receives the decoded length in bytes.
 * @return The newly allocated decoded buffer (allocated with new[]; caller frees).
 * @ownership Caller owns the returned buffer and releases it with delete[].
 * @lifetime The returned buffer is independent of src and remains valid until freed.
 * @throws eve::Exception on an unsupported format or malformed input.
 **/
EVENGINE_API_FOUNDATION char *decode(std::string format, const char *src, size_t srclen, size_t &dstlen);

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

};  // DataModule

} // data
} // eve
