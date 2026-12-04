

#include "DataModule.h"
#include "HashFunction.h"
#include "common/Exception.h"
#include "common/SquirrelOwnership.h"
#include "common/b64.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <Poco/Exception.h>
#include <Poco/DOM/DOMParser.h>
#include <Poco/DOM/DOMWriter.h>
#include <Poco/JSON/Parser.h>
#include <Poco/JSON/Stringifier.h>
#include <Poco/XML/XMLWriter.h>

// STL
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <list>
#include <memory>
#include <sstream>

namespace eve
{
namespace data
{

Module_IMPL(DataModule, new DataModule());

struct ScriptDataView {
    ScriptDataView(ssq::Object owner, Data &data, size_t offset, size_t size)
        : source(std::move(owner)), view(&data, offset, size) {}

    size_t getSize() const { return view.getSize(); }

    ssq::Object source;
    DataView    view;
};

namespace {

template <class T>
T *scriptDataInstance(const ssq::Object &object) {
    if (object.getType() != ssq::Type::INSTANCE) return nullptr;
    const auto vm = object.getHandle();
    sq_pushobject(vm, object.getRaw());
    SQUserPointer instance = nullptr;
    const auto    tag      = reinterpret_cast<SQUserPointer>(ssq::detail::stableTypeHash<T *>());
    const auto    found    = sq_getinstanceup(vm, -1, &instance, tag);
    sq_pop(vm, 1);
    return SQ_SUCCEEDED(found) ? static_cast<T *>(instance) : nullptr;
}

template <class T>
T requireScriptResult(Result<T> result) {
    if (!result.ok()) throw Exception("%s", result.status().primaryDiagnostic()->message().c_str());
    return std::move(result).takeValue();
}

template <class T>
Result<T> documentFailure(DiagnosticCode code, std::string message) {
    return Result<T>::failure(Diagnostic(code, Severity::Error, std::move(message)));
}

template <class T, class Decode>
Result<std::unique_ptr<T>> decodeDocumentBytes(const Data *data, Decode decode) {
    if (!data) return documentFailure<std::unique_ptr<T>>(DiagnosticCode::InvalidArgument, "Missing document bytes");
    const auto *bytes = static_cast<const char *>(data->getData());
    if (!bytes && data->getSize() != 0)
        return documentFailure<std::unique_ptr<T>>(DiagnosticCode::InvalidArgument, "Missing document storage");
    return decode(std::string(bytes ? bytes : "", data->getSize()));
}

Result<std::unique_ptr<ByteData>> documentBytes(Result<std::string> encoded) {
    if (!encoded.ok()) return Result<std::unique_ptr<ByteData>>::failure(encoded.status());
    const auto &text = encoded.value();
    return Result<std::unique_ptr<ByteData>>::success(std::make_unique<ByteData>(text.data(), text.size()));
}

}  // namespace

void DataModule::expose(ssq::Table &table) {
    auto cls = table.addClass(name, DataModule::create, false);
    expose(cls);

    auto bytes = table.addClass<ByteData>(
        "ByteData", std::function<ByteData *()>([]() -> ByteData * { throw Exception("Use newByteData"); }), true);
    bytes.addFunc("getSize", &ByteData::getSize);

    auto view = table.addClass<ScriptDataView>(
        "DataView", std::function<ScriptDataView *()>([]() -> ScriptDataView * { throw Exception("Use newDataView"); }),
        true);
    view.addFunc("getSize", &ScriptDataView::getSize);

    auto json = table.addClass<JsonDocument>("JsonDocument",
                                             std::function<JsonDocument *()>([] { return new JsonDocument(); }), true);
    json.addFunc("empty", &JsonDocument::empty);
    json.addFunc("isObject", &JsonDocument::isObject);
    json.addFunc("isArray", &JsonDocument::isArray);

    auto xml = table.addClass<XmlDocument>("XmlDocument",
                                           std::function<XmlDocument *()>([] { return new XmlDocument(); }), true);
    xml.addFunc("empty", &XmlDocument::empty);
}

void DataModule::expose(ssq::Class &cls) {
    cls.addFunc("getName", &DataModule::getName);
    const auto vm = cls.getHandle();
    cls.addFunc("newByteData", script::makeOwnedSquirrelFactory(vm, &DataModule::newScriptByteData));
    cls.addFunc("newDataView", script::makeOwnedSquirrelFactory(vm, &DataModule::newScriptDataView));
    cls.addFunc("newJsonDocument", script::makeOwnedSquirrelFactory(vm, &DataModule::newJsonDocument));
    cls.addFunc("newXmlDocument", script::makeOwnedSquirrelFactory(vm, &DataModule::newXmlDocument));
    cls.addFunc("decodeJson", script::makeOwnedSquirrelFactory(vm, &DataModule::decodeScriptJson));
    cls.addFunc("decodeXml", script::makeOwnedSquirrelFactory(vm, &DataModule::decodeScriptXml));
    cls.addFunc("encodeJson", [](DataModule *self, JsonDocument *document, bool pretty) -> std::string {
        return requireScriptResult(self->encodeJson(document, pretty));
    });
    cls.addFunc("encodeXml", [](DataModule *self, XmlDocument *document, bool pretty) -> std::string {
        return requireScriptResult(self->encodeXml(document, pretty));
    });
}

ByteData *DataModule::newScriptByteData(size_t size) { return newByteData(size); }

ScriptDataView *DataModule::newScriptDataView(const ssq::Object &source, size_t offset, size_t size) {
    Data *data = scriptDataInstance<ByteData>(source);
    if (!data) {
        if (auto *parent = scriptDataInstance<ScriptDataView>(source)) data = &parent->view;
    }
    if (!data) throw Exception("DataView requires a ByteData or DataView source");
    return new ScriptDataView(source, *data, offset, size);
}

JsonDocument *DataModule::decodeScriptJson(const std::string &text) {
    return requireScriptResult(decodeJson(text)).release();
}

XmlDocument *DataModule::decodeScriptXml(const std::string &text) {
    return requireScriptResult(decodeXml(text)).release();
}

} // data
} // eve

namespace
{

static const char hexchars[] = "0123456789abcdef";

char *bytesToHex(const uint8_t *src, size_t srclen, size_t &dstlen)
{
    if (srclen > (std::numeric_limits<size_t>::max() - 1) / 2)
        throw eve::Exception("Hex output size exceeds the supported range.");
    dstlen = srclen * 2;

    if (dstlen == 0) return nullptr;

    char *dst = nullptr;
    try {
        dst = new char[dstlen + 1];
    } catch (std::exception &) {
        throw eve::Exception("Out of memory.");
    }

    for (size_t i = 0; i < srclen; i++) {
        uint8_t b      = src[i];
        dst[i * 2 + 0] = hexchars[b >> 4];
        dst[i * 2 + 1] = hexchars[b & 0xF];
    }

    dst[dstlen] = '\0';
    return dst;
}

uint8_t nibble(char c)
{
	if (c >= '0' && c <= '9')
		return (uint8_t) (c - '0');

	if (c >= 'A' && c <= 'F')
		return (uint8_t) (c - 'A' + 0x0a);

	if (c >= 'a' && c <= 'f')
		return (uint8_t) (c - 'a' + 0x0a);

        throw eve::Exception("Invalid hexadecimal character.");
}

char *hexToBytes(const char *src, size_t srclen, size_t &dstlen) {
    if (srclen >= 2 && src[0] == '0' && (src[1] == 'x' || src[1] == 'X')) {
        src += 2;
        srclen -= 2;
    }

    dstlen = srclen / 2 + srclen % 2;

    if (dstlen == 0) return nullptr;

    std::unique_ptr<char[]> dst;
    try {
        dst = std::make_unique<char[]>(dstlen);
    } catch (std::exception &) {
        throw eve::Exception("Out of memory.");
    }

    for (size_t i = 0; i < dstlen; i++) {
        auto byte = nibble(src[i * 2]) << 4;
        if (i * 2 + 1 < srclen) byte |= nibble(src[i * 2 + 1]);
        dst[i] = static_cast<char>(byte);
    }

    return dst.release();
}

} // anonymous namespace

namespace eve
{
namespace data
{

CompressedData *compress(std::string format, const char *rawbytes, size_t rawsize, int level)
{
	Compressor *compressor = Compressor::getCompressor(format);

	if (compressor == nullptr)
		throw eve::Exception("Invalid compression format.");

	size_t compressedsize = 0;
        std::unique_ptr<char[]> cbytes(compressor->compress(format, rawbytes, rawsize, level, compressedsize));
        auto *data = new CompressedData(std::move(format), cbytes.get(), compressedsize, rawsize, true);
        cbytes.release();
        return data;
}

char *decompress(CompressedData *data, size_t &decompressedsize)
{
    if (!data) throw eve::Exception("Compressed data must not be null.");
    size_t rawsize = data->getDecompressedSize();

    char *rawbytes = decompress(data->getFormat(), (const char *)data->getData(), data->getSize(), rawsize);

    decompressedsize = rawsize;
    return rawbytes;
}

char *decompress(std::string format, const char *cbytes, size_t compressedsize, size_t &rawsize)
{
	Compressor *compressor = Compressor::getCompressor(format);

	if (compressor == nullptr)
		throw eve::Exception("Invalid compression format.");

	return compressor->decompress(format, cbytes, compressedsize, rawsize);
}

char *encode(std::string format, const char *src, size_t srclen, size_t &dstlen, size_t linelen)
{
    if (!src && srclen != 0) throw eve::Exception("Encoding input must not be null.");
    if (format == "hex")
        return bytesToHex((const uint8_t *)src, srclen, dstlen);
    else if (format == "base64")
        return b64_encode(src, srclen, linelen, dstlen);
    throw eve::Exception("Invalid encoding format.");
}

char *decode(std::string format, const char *src, size_t srclen, size_t &dstlen)
{
    if (!src && srclen != 0) throw eve::Exception("Encoding input must not be null.");
    if (format == "hex")
        return hexToBytes(src, srclen, dstlen);
    else if (format == "base64")
        return b64_decode(src, srclen, dstlen);
    throw eve::Exception("Invalid encoding format.");
}

std::string hash(std::string function, Data *input)
{
    HashFunction::Value output;
    hash(std::move(function), input, output);
    return std::string(output.data, output.size);
}

std::string hash(std::string function, const char *input, uint64_t size)
{
	HashFunction::Value output;
	hash(function, input, size, output);
	return std::string(output.data, output.size);
}

void hash(std::string function, Data *input, HashFunction::Value &output)
{
    if (!input) throw eve::Exception("Hash input data must not be null.");
    hash(std::move(function), static_cast<const char *>(input->getData()), input->getSize(), output);
}

void hash(std::string function, const char *input, uint64_t size, HashFunction::Value &output)
{
    if (!input && size != 0) throw eve::Exception("Hash input bytes must not be null.");
    HashFunction *hashfunction = HashFunction::getHashFunction(function);
    if (hashfunction == nullptr) throw eve::Exception("Invalid hash function.");

    hashfunction->hash(function, input ? input : "", size, output);
}

DataModule::DataModule()
{
}

DataModule::~DataModule()
{
}

DataView *DataModule::newDataView(Data *data, size_t offset, size_t size)
{
	return new DataView(data, offset, size);
}

ByteData *DataModule::newByteData(size_t size)
{
	return new ByteData(size);
}

ByteData *DataModule::newByteData(const void *d, size_t size)
{
	return new ByteData(d, size);
}

ByteData *DataModule::newByteData(void *d, size_t size, bool own)
{
	return new ByteData(d, size, own);
}

JsonDocument *DataModule::newJsonDocument()
{
	return new JsonDocument();
}

Result<std::unique_ptr<JsonDocument>> DataModule::decodeJson(const std::string &text) {
    try {
        Poco::JSON::Parser parser;
        return Result<std::unique_ptr<JsonDocument>>::success(std::make_unique<JsonDocument>(parser.parse(text)));
    } catch (const Poco::Exception &ex) {
        return documentFailure<std::unique_ptr<JsonDocument>>(DiagnosticCode::ParseError, ex.displayText());
    }
}

Result<std::unique_ptr<JsonDocument>> DataModule::decodeJson(const Data *data) {
    return decodeDocumentBytes<JsonDocument>(data, [this](const std::string &text) { return decodeJson(text); });
}

Result<std::string> DataModule::encodeJson(const JsonDocument *doc, bool pretty) {
    if (!doc) return documentFailure<std::string>(DiagnosticCode::InvalidArgument, "Missing JSON document");
    try {
        std::ostringstream output;
        Poco::JSON::Stringifier::stringify(doc->root(), output, pretty ? 2 : 0);
        return Result<std::string>::success(output.str());
    } catch (const Poco::Exception &ex) {
        return documentFailure<std::string>(DiagnosticCode::SerializationError, ex.displayText());
    }
}

Result<std::unique_ptr<ByteData>> DataModule::encodeJsonData(const JsonDocument *doc, bool pretty) {
    return documentBytes(encodeJson(doc, pretty));
}

XmlDocument *DataModule::newXmlDocument() { return new XmlDocument(); }

Result<std::unique_ptr<XmlDocument>> DataModule::decodeXml(const std::string &text) {
    try {
        Poco::XML::DOMParser               parser;
        Poco::AutoPtr<Poco::XML::Document> document = parser.parseString(text);
        return Result<std::unique_ptr<XmlDocument>>::success(std::make_unique<XmlDocument>(document));
    } catch (const Poco::Exception &ex) {
        return documentFailure<std::unique_ptr<XmlDocument>>(DiagnosticCode::ParseError, ex.displayText());
    }
}

Result<std::unique_ptr<XmlDocument>> DataModule::decodeXml(const Data *data) {
    return decodeDocumentBytes<XmlDocument>(data, [this](const std::string &text) { return decodeXml(text); });
}

Result<std::string> DataModule::encodeXml(const XmlDocument *doc, bool pretty) {
    if (!doc || !doc->get())
        return documentFailure<std::string>(DiagnosticCode::InvalidArgument, "Missing XML document");
    try {
        Poco::XML::DOMWriter writer;
        if (pretty) writer.setOptions(Poco::XML::XMLWriter::PRETTY_PRINT);
        std::ostringstream output;
        writer.writeNode(output, doc->get());
        return Result<std::string>::success(output.str());
    } catch (const Poco::Exception &ex) {
        return documentFailure<std::string>(DiagnosticCode::SerializationError, ex.displayText());
    }
}

Result<std::unique_ptr<ByteData>> DataModule::encodeXmlData(const XmlDocument *doc, bool pretty) {
    return documentBytes(encodeXml(doc, pretty));
}

} // data
} // eve
