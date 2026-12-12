// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "origins": [
    "data.cpp"
  ]
}
*/
// clang-format on

#include "zeroerr/unittest.h"

#include "common/Exception.h"
#include "common/b64.h"
#include "data/ByteData.h"
#include "data/DataModule.h"
#include "data/DataView.h"
#include "data/JsonDocument.h"
#include "data/XmlDocument.h"

#include <cstddef>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <utility>

namespace {

template <class Action>
bool throwsDataError(Action action) {
    try {
        action();
    } catch (const eve::Exception&) {
        return true;
    }
    return false;
}

std::string hex(const eve::data::HashFunction::Value& value) {
    constexpr char digits[] = "0123456789abcdef";
    std::string    output;
    output.reserve(value.size * 2);
    for (std::size_t i = 0; i < value.size; ++i) {
        const auto byte = static_cast<unsigned char>(value.data[i]);
        output.push_back(digits[byte >> 4]);
        output.push_back(digits[byte & 15]);
    }
    return output;
}

}  // namespace

TEST_CASE("data.ByteData copies borrowed input and owns its clone") {
    char                input[] = {'a', 'b', 'c'};
    eve::data::ByteData borrowed(input, sizeof(input), false);
    input[0] = 'z';
    CHECK_EQ(borrowed.getSize(), sizeof(input));
    CHECK_EQ(static_cast<const char*>(borrowed.getData())[0], 'a');

    std::unique_ptr<eve::data::ByteData> clone(borrowed.clone());
    static_cast<char*>(borrowed.getData())[1] = 'x';
    CHECK_EQ(static_cast<const char*>(clone->getData())[1], 'b');
    REQUIRE(throwsDataError([]() { eve::data::ByteData empty(0); }));
}

TEST_CASE("data.DataModule byte factories preserve length and transferred ownership") {
    auto*                                module = eve::data::DataModule::create();
    std::unique_ptr<eve::data::ByteData> zeroed(module->newByteData(4));
    REQUIRE(zeroed != nullptr);
    CHECK_EQ(zeroed->getSize(), 4u);
    CHECK(std::memcmp(zeroed->getData(), "\0\0\0\0", 4) == 0);

    std::unique_ptr<eve::data::ByteData> copied(module->newByteData("xy", 2));
    REQUIRE(copied != nullptr);
    CHECK(std::memcmp(copied->getData(), "xy", 2) == 0);
    auto*                                transferred = new char[2]{'p', 'q'};
    std::unique_ptr<eve::data::ByteData> owned(module->newByteData(transferred, 2, true));
    REQUIRE(owned != nullptr);
    CHECK(owned->getData() == static_cast<void*>(transferred));
}

TEST_CASE("data.bufferAssignmentOwnsIndependentStorage") {
    eve::data::ByteData target("old", 3);
    {
        eve::data::ByteData source("fresh", 5);
        target = source;
        REQUIRE(target.getData() != source.getData());
        static_cast<char*>(source.getData())[0] = 'X';
        REQUIRE(std::memcmp(target.getData(), "fresh", 5) == 0);
        const auto& same = target;
        target           = same;
        REQUIRE(std::memcmp(target.getData(), "fresh", 5) == 0);
    }
    REQUIRE_EQ(target.getSize(), 5u);
    REQUIRE(std::memcmp(target.getData(), "fresh", 5) == 0);
    auto left = std::unique_ptr<eve::data::CompressedData>(eve::data::compress("lz4", "left", 4));
    {
        auto right = std::unique_ptr<eve::data::CompressedData>(eve::data::compress("zlib", "right", 5));
        *left      = *right;
        REQUIRE(left->getData() != right->getData());
        const auto& same = *left;
        *left            = same;
    }
    REQUIRE_EQ(left->getFormat(), "zlib");
    size_t                  count = 0;
    std::unique_ptr<char[]> bytes(eve::data::decompress(left.get(), count));
    REQUIRE_EQ(count, 5u);
    REQUIRE(std::memcmp(bytes.get(), "right", 5) == 0);
    REQUIRE(throwsDataError([] { eve::data::ByteData invalid(static_cast<const void*>(nullptr), 1); }));
    REQUIRE(throwsDataError([] { eve::data::CompressedData invalid("lz4", nullptr, 1, 1, false); }));
}

TEST_CASE("data.DataView exposes a bounded window of its live source") {
    auto*                                module = eve::data::DataModule::create();
    std::unique_ptr<eve::data::ByteData> bytes(module->newByteData("abcdef", 6));
    std::unique_ptr<eve::data::DataView> window(module->newDataView(bytes.get(), 2, 3));
    REQUIRE(window != nullptr);
    CHECK_EQ(window->getSize(), 3u);
    CHECK(std::memcmp(window->getData(), "cde", 3) == 0);
    static_cast<char*>(bytes->getData())[2] = 'X';
    CHECK_EQ(static_cast<const char*>(window->getData())[0], 'X');
    std::unique_ptr<eve::data::DataView> clone(window->clone());
    CHECK_EQ(static_cast<const char*>(clone->getData())[0], 'X');
    window.reset();
    static_cast<char*>(bytes->getData())[2] = 'Y';
    REQUIRE_EQ(static_cast<const char*>(clone->getData())[0], 'Y');
    REQUIRE(throwsDataError([&] { std::unique_ptr<eve::data::DataView> bad(module->newDataView(nullptr, 0, 1)); }));
    CHECK(throwsDataError([&]() { std::unique_ptr<eve::data::DataView> bad(module->newDataView(bytes.get(), 5, 2)); }));
    CHECK(throwsDataError([&]() { std::unique_ptr<eve::data::DataView> bad(module->newDataView(bytes.get(), 0, 0)); }));
}

TEST_CASE("data.JsonDocument: decode create encode and errors describe the document contract") {
    SUB_CASE("object and array roots decode with distinct structure and encode mutations") {
        auto*                                    module = eve::data::DataModule::create();
        auto                                     object = module->decodeJson(R"({"width":640,"name":"hi"})");
        REQUIRE(object.ok());

        CHECK(object.value()->isObject());
        CHECK(!object.value()->isArray());
        CHECK_EQ(object.value()->object()->getValue<int>("width"), 640);
        object.value()->object()->set("width", 1280);
        auto json = module->encodeJson(object.value().get(), true);
        REQUIRE(json.ok());
        CHECK(json.value().find("1280") != std::string::npos);

        auto array = module->decodeJson("[1,2,3]");
        REQUIRE(array.ok());
        CHECK(array.value()->isArray());
        CHECK(!array.value()->object());
        REQUIRE(array.value()->array());
        CHECK_EQ(array.value()->array()->size(), 3u);
    };

    SUB_CASE("malformed text reports an error while byte input decodes to an owning document") {
        auto*                                    module = eve::data::DataModule::create();
        auto                                     malformed = module->decodeJson("{bad");
        REQUIRE(!malformed.ok());
        CHECK(malformed.status().primaryDiagnostic()->code() == eve::DiagnosticCode::ParseError);
        auto missing = module->decodeJson(static_cast<const eve::Data*>(nullptr));
        REQUIRE(!missing.ok());
        CHECK(missing.status().primaryDiagnostic()->code() == eve::DiagnosticCode::InvalidArgument);

        const char                               source[] = "{\"a\":1}";
        eve::data::ByteData                      bytes(source, sizeof(source) - 1);
        auto                                     parsed = module->decodeJson(&bytes);
        REQUIRE(parsed.ok());
        CHECK_EQ(parsed.value()->object()->getValue<int>("a"), 1);
        auto encoded = module->encodeJsonData(parsed.value().get(), false);
        REQUIRE(encoded.ok());
        CHECK(encoded.value()->getSize() > 0);
    };

    SUB_CASE("newJsonDocument starts as a mutable object") {
        auto*                                    module = eve::data::DataModule::create();
        std::unique_ptr<eve::data::JsonDocument> document(module->newJsonDocument());
        REQUIRE(document != nullptr);
        CHECK(document->isObject());
        document->object()->set("key", "value");
        auto json = module->encodeJson(document.get());
        REQUIRE(json.ok());
        CHECK(json.value().find("value") != std::string::npos);
    };
}

TEST_CASE("data.XmlDocument: parsing encoding and errors describe the document contract") {
    SUB_CASE("valid XML preserves attributes through mutation and encoding") {
        auto*                                   module = eve::data::DataModule::create();
        auto                                    document = module->decodeXml("<root a=\"1\"><child>hi</child></root>");
        REQUIRE(document.ok());
        auto* root = document.value()->get()->documentElement();
        REQUIRE(root != nullptr);
        CHECK_EQ(std::string(root->getAttribute("a")), std::string("1"));
        root->setAttribute("a", "2");
        auto xml = module->encodeXml(document.value().get(), true);
        REQUIRE(xml.ok());
        CHECK(xml.value().find("a=\"2\"") != std::string::npos);
        auto encoded = module->encodeXmlData(document.value().get());
        REQUIRE(encoded.ok());
        CHECK(encoded.value()->getSize() > 0);
    };

    SUB_CASE("incomplete input fails and byte input creates a document") {
        auto*                                   module = eve::data::DataModule::create();
        auto                                    malformed = module->decodeXml("<root>");
        REQUIRE(!malformed.ok());
        CHECK(malformed.status().primaryDiagnostic()->code() == eve::DiagnosticCode::ParseError);

        const char                              source[] = "<r>x</r>";
        eve::data::ByteData                     bytes(source, sizeof(source) - 1);
        auto                                    parsed = module->decodeXml(&bytes);
        REQUIRE(parsed.ok());
        CHECK(parsed.value()->get()->documentElement() != nullptr);
        std::unique_ptr<eve::data::XmlDocument> empty(module->newXmlDocument());
        REQUIRE(empty != nullptr);
        CHECK(!empty->empty());
        auto missing = module->encodeXmlData(nullptr);
        REQUIRE(!missing.ok());
        CHECK(missing.status().primaryDiagnostic()->code() == eve::DiagnosticCode::InvalidArgument);
    };
}

TEST_CASE("data.compress lz4 round-trip owns independent compressed bytes") {
    const char                                 source[] = "aaaaaaaaaaaaaaaaevengine-compress";
    const auto                                 size     = sizeof(source) - 1;
    std::unique_ptr<eve::data::CompressedData> compressed(eve::data::compress("lz4", source, size));
    REQUIRE(compressed != nullptr);
    CHECK_EQ(compressed->getFormat(), std::string("lz4"));
    CHECK_EQ(compressed->getDecompressedSize(), size);
    std::unique_ptr<eve::data::CompressedData> clone(compressed->clone());
    CHECK_EQ(clone->getSize(), compressed->getSize());
    std::size_t             restoredSize = 0;
    std::unique_ptr<char[]> restored(eve::data::decompress(clone.get(), restoredSize));
    // zeroerr prints decomposed char-array pointers as C strings; this buffer is binary.
    REQUIRE(static_cast<bool>(restored));
    CHECK_EQ(restoredSize, size);
    CHECK(std::memcmp(restored.get(), source, size) == 0);
    CHECK(
        throwsDataError([]() { std::unique_ptr<eve::data::CompressedData> bad(eve::data::compress("nope", "x", 1)); }));
}

TEST_CASE("data.encode hex and base64 round-trip exact binary length") {
    const char source[] = {'H', '\0', 'i'};
    for (const auto* format : {"hex", "base64"}) {
        std::size_t             encodedSize = 0;
        std::unique_ptr<char[]> encoded(eve::data::encode(format, source, sizeof(source), encodedSize));
        REQUIRE(static_cast<bool>(encoded));
        CHECK(encodedSize > sizeof(source));
        std::size_t             decodedSize = 0;
        std::unique_ptr<char[]> decoded(eve::data::decode(format, encoded.get(), encodedSize, decodedSize));
        REQUIRE(static_cast<bool>(decoded));
        CHECK_EQ(decodedSize, sizeof(source));
        CHECK(std::memcmp(decoded.get(), source, sizeof(source)) == 0);
    }
    CHECK(throwsDataError([]() {
        std::size_t             size = 0;
        std::unique_ptr<char[]> bad(eve::data::encode("bad", "x", 1, size));
    }));
    CHECK(throwsDataError([]() {
        std::size_t             size = 0;
        std::unique_ptr<char[]> bad(eve::data::decode("bad", "eA==", 4, size));
    }));
}

TEST_CASE("data.empty transferred buffers can be copied and hashed") {
    eve::data::ByteData                  empty(nullptr, 0, true);
    std::unique_ptr<eve::data::ByteData> cloned(empty.clone());
    REQUIRE_EQ(cloned->getSize(), 0U);
    eve::data::ByteData assigned(1);
    assigned = empty;
    REQUIRE_EQ(assigned.getSize(), 0U);
    CHECK_EQ(eve::data::hash("sha256", &assigned), eve::data::hash("sha256", "", 0));
    REQUIRE(throwsDataError([] { eve::data::hash("sha256", static_cast<eve::Data*>(nullptr)); }));
    REQUIRE(throwsDataError([] { eve::data::hash("sha256", nullptr, 1); }));
    REQUIRE(throwsDataError([] {
        size_t                  length = 0;
        std::unique_ptr<char[]> output(eve::data::decompress(nullptr, length));
    }));
}

TEST_CASE("data.hash uses known digests for empty and nonempty inputs") {
    struct Case {
        const char* algorithm;
        const char* input;
        std::size_t size;
        const char* expected;
    };
    const Case cases[] = {
        {"md5", "abc", 3, "900150983cd24fb0d6963f7d28e17f72"},
        {"sha1", "", 0, "da39a3ee5e6b4b0d3255bfef95601890afd80709"},
        {"sha256", "abc", 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
        {"sha512", "", 0,
         "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce"
         "47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e"},
    };
    for (const auto& example : cases) {
        eve::data::HashFunction::Value digest{};
        eve::data::hash(example.algorithm, example.input, example.size, digest);
        CHECK_EQ(hex(digest), std::string(example.expected));
    }
    eve::data::ByteData bytes("abc", 3);
    CHECK_EQ(eve::data::hash("md5", &bytes), eve::data::hash("md5", "abc", 3));
    REQUIRE(throwsDataError([]() { (void)eve::data::hash("unknown", "abc", 3); }));
}

TEST_CASE("data.compressionValidatesSizesAndPreservesFailureOutputs") {
    const std::string input(8192, 'x');
    for (const std::string format : {"lz4", "zlib", "gzip", "deflate"}) {
        std::unique_ptr<eve::data::CompressedData> packed(eve::data::compress(format, input.data(), input.size()));
        for (size_t hint : {size_t(0), size_t(1), input.size()}) {
            size_t                  count = hint;
            std::unique_ptr<char[]> restored(
                eve::data::decompress(format, static_cast<const char*>(packed->getData()), packed->getSize(), count));
            REQUIRE_EQ(count, input.size());
            REQUIRE(std::memcmp(restored.get(), input.data(), count) == 0);
        }
        size_t unchanged = input.size();
        REQUIRE(throwsDataError([&] {
            std::unique_ptr<char[]> invalid(eve::data::decompress(format, static_cast<const char*>(packed->getData()),
                                                                  packed->getSize() - 1, unchanged));
        }));
        REQUIRE_EQ(unchanged, input.size());
        std::unique_ptr<eve::data::CompressedData> empty(eve::data::compress(format, "", 0));
        size_t                                     count = 0;
        std::unique_ptr<char[]>                    restored(eve::data::decompress(empty.get(), count));
        REQUIRE_EQ(count, 0u);
    }
    for (const std::string format : {"zlib", "gzip"}) {
        std::unique_ptr<eve::data::CompressedData> packed(eve::data::compress(format, "abc", 3));
        std::string withTail(static_cast<const char*>(packed->getData()), packed->getSize());
        withTail += "tail";
        size_t                  count = 0;
        std::unique_ptr<char[]> restored(
            eve::data::decompress(format == "zlib" ? "gzip" : "zlib", withTail.data(), withTail.size(), count));
        REQUIRE_EQ(count, 3u);
        REQUIRE(std::memcmp(restored.get(), "abc", 3) == 0);
    }
    std::unique_ptr<eve::data::CompressedData> packed(eve::data::compress("lz4", "hello", 5));
    std::string                                unaligned(packed->getSize() + 1, '\0');
    std::memcpy(unaligned.data() + 1, packed->getData(), packed->getSize());
    size_t                  count = 5;
    std::unique_ptr<char[]> restored(eve::data::decompress("lz4", unaligned.data() + 1, packed->getSize(), count));
    REQUIRE_EQ(count, 5u);
    REQUIRE(std::memcmp(restored.get(), "hello", 5) == 0);
    unaligned[1] = 6;  // Header claims more bytes than the compressed block produces.
    REQUIRE(throwsDataError([&] {
        std::unique_ptr<char[]> invalid(eve::data::decompress("lz4", unaligned.data() + 1, packed->getSize(), count));
    }));
    REQUIRE_EQ(count, 5u);
    const char oversized[] = {'\xff', '\xff', '\xff', '\xff', 0};
    REQUIRE(throwsDataError(
        [&] { std::unique_ptr<char[]> invalid(eve::data::decompress("lz4", oversized, sizeof(oversized), count)); }));
    if (std::numeric_limits<size_t>::max() > std::numeric_limits<unsigned int>::max()) {
        const auto oversizedCount = static_cast<size_t>(std::numeric_limits<unsigned int>::max()) + size_t(1);
        REQUIRE(throwsDataError([&] {
            std::unique_ptr<eve::data::CompressedData> invalid(eve::data::compress("zlib", "x", oversizedCount));
        }));
        count = oversizedCount;
        REQUIRE(
            throwsDataError([&] { std::unique_ptr<char[]> invalid(eve::data::decompress("zlib", "x", 1, count)); }));
        REQUIRE_EQ(count, oversizedCount);
    }
}

TEST_CASE("data.encodingAndHashRejectMalformedBounds") {
    size_t count = 0;
    REQUIRE(throwsDataError([&] { std::unique_ptr<char[]> invalid(eve::data::decode("hex", "01xz", 4, count)); }));
    REQUIRE(throwsDataError([&] {
        std::unique_ptr<char[]> invalid(eve::data::encode("hex", "x", std::numeric_limits<size_t>::max(), count));
    }));
    for (const std::string algorithm : {"md5", "sha1", "sha224", "sha256", "sha384", "sha512"}) {
        REQUIRE(throwsDataError([&] { eve::data::hash(algorithm, "x", std::numeric_limits<uint64_t>::max()); }));
        REQUIRE(throwsDataError([&] { eve::data::hash(algorithm, nullptr, 1); }));
    }
}

TEST_CASE("data.base64ExactBoundsAndLegacyDecoding") {
    const char pair[]    = {'Z', 'g'};
    const char triple[]  = {'Z', 'm', '8'};
    const char quartet[] = {'Z', 'm', '9', 'v'};
    for (const auto& sample :
         {std::pair{std::string(pair, sizeof(pair)), std::string("f")},
          std::pair{std::string(triple, sizeof(triple)), std::string("fo")},
          std::pair{std::string(quartet, sizeof(quartet)), std::string("foo")},
          std::pair{std::string(" Z!g==\r\n"), std::string("f")}, std::pair{std::string("Z"), std::string()},
          std::pair{std::string("===="), std::string()}}) {
        // Allocate exactly the input bytes: no trailing terminator is part of this buffer.
        auto source = std::make_unique<char[]>(sample.first.size());
        std::memcpy(source.get(), sample.first.data(), sample.first.size());
        size_t                  length = 99;
        std::unique_ptr<char[]> decoded(eve::b64_decode(source.get(), sample.first.size(), length));
        REQUIRE_EQ(length, sample.second.size());
        REQUIRE(std::string(decoded.get(), length) == sample.second);
    }
    size_t                  length = 99;
    std::unique_ptr<char[]> empty(eve::b64_decode(nullptr, 0, length));
    REQUIRE_EQ(length, 0u);
}

TEST_CASE("data.base64WrappingUsesCompleteGroupsWithoutTruncation") {
    for (const auto& sample :
         {std::pair{size_t(0), std::string("Zm9vYmFyYmF6")}, std::pair{size_t(1), std::string("Zm9v\nYmFy\nYmF6\n")},
          std::pair{size_t(4), std::string("Zm9v\nYmFy\nYmF6\n")},
          std::pair{size_t(5), std::string("Zm9v\nYmFy\nYmF6\n")},
          std::pair{size_t(7), std::string("Zm9v\nYmFy\nYmF6\n")}, std::pair{size_t(8), std::string("Zm9vYmFy\nYmF6")},
          std::pair{size_t(12), std::string("Zm9vYmFyYmF6\n")}}) {
        size_t                  length = 99;
        std::unique_ptr<char[]> encoded(eve::b64_encode("foobarbaz", 9, sample.first, length));
        REQUIRE_EQ(length, sample.second.size());
        REQUIRE(std::string(encoded.get(), length) == sample.second);
        REQUIRE_EQ(encoded[length], '\0');
    }
    for (size_t size = 0; size <= 64; ++size) {
        std::string source(size, '\0');
        for (size_t i = 0; i < size; ++i) source[i] = static_cast<char>(i * 19);
        for (size_t width = 0; width <= 20; ++width) {
            size_t                  encodedLength = 99;
            std::unique_ptr<char[]> encoded(eve::b64_encode(source.data(), source.size(), width, encodedLength));
            size_t                  decodedLength = 99;
            std::unique_ptr<char[]> decoded(eve::b64_decode(encoded.get(), encodedLength, decodedLength));
            REQUIRE_EQ(decodedLength, source.size());
            REQUIRE(std::string(decoded.get(), decodedLength) == source);
        }
    }
}

TEST_CASE("data.base64RejectsUnrepresentableLengthsBeforeReadingInput") {
    const auto limit  = static_cast<size_t>(std::numeric_limits<std::ptrdiff_t>::max());
    size_t     length = 77;
    for (const size_t size : {std::numeric_limits<size_t>::max(), limit / 4 * 3 + 1}) {
        REQUIRE(throwsDataError([&] { std::unique_ptr<char[]> invalid(eve::b64_encode("x", size, 0, length)); }));
        REQUIRE_EQ(length, 77u);
    }
    REQUIRE(throwsDataError([&] { std::unique_ptr<char[]> invalid(eve::b64_encode("x", limit / 4 * 3, 4, length)); }));
    REQUIRE_EQ(length, 77u);
    REQUIRE(throwsDataError(
        [&] { std::unique_ptr<char[]> invalid(eve::b64_decode("x", std::numeric_limits<size_t>::max(), length)); }));
    REQUIRE_EQ(length, 77u);
    REQUIRE(throwsDataError([&] { std::unique_ptr<char[]> invalid(eve::b64_encode(nullptr, 1, 0, length)); }));
    REQUIRE_EQ(length, 77u);
    REQUIRE(throwsDataError([&] { std::unique_ptr<char[]> invalid(eve::b64_decode(nullptr, 1, length)); }));
    REQUIRE_EQ(length, 77u);
}
