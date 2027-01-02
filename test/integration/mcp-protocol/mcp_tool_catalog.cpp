// clang-format off
/* eve-test-policy:
{"schema":"evengine.test-policy","version":1,"module":"devtools"}
*/
// clang-format on
#include "common/Capability.h"
#include "common/SceneSearch.h"
#include "devtools/McpServer.hpp"
#include "devtools/McpTaskProfile.hpp"
#include "devtools/McpToolFamilies.hpp"
#include "devtools/McpToolFilter.hpp"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <Poco/JSON/Array.h>
#include <Poco/JSON/Parser.h>
#include <set>

TEST_CASE("devtools.mcp.compiledCatalogueHasExactlyOneRoutePerListedTool") {
    const auto&        catalog = eve::dev::compiledMcpToolCatalog();
    Poco::JSON::Parser parser;
    const auto tools = parser.parse("[" + std::string(catalog.schemas()) + "]").extract<Poco::JSON::Array::Ptr>();
    REQUIRE(tools);
    REQUIRE(tools->size() > 0);
    std::set<std::string> names;
    for (std::size_t i = 0; i < tools->size(); ++i) {
        const auto tool = tools->getObject(static_cast<unsigned>(i));
        REQUIRE(tool);
        const auto name = tool->getValue<std::string>("name");
        REQUIRE(names.insert(name).second);
        const auto route = catalog.find(name);
        REQUIRE(route.has_value());
        REQUIRE(static_cast<bool>(route->call));
    }
    REQUIRE(names.count("eve_status") == 1);
    REQUIRE(names.count("eve_api_search") == 1);
    REQUIRE(!catalog.find("eve_nonexistent_contract_tool"));
}

TEST_CASE("devtools.mcp.sceneSearchIsDiscoverableReadOnlyAndProviderOptional") {
    const auto& catalog = eve::dev::compiledMcpToolCatalog();
    for (const auto* name :
         {"eve_scene_search_prepare", "eve_scene_search_status", "eve_scene_search_publish", "eve_scene_search"}) {
        CHECK(catalog.find(name).has_value());
        CHECK(!eve::dev::mcpToolMutates(name));
        CHECK(eve::dev::mcpProfileAllowsTool("verify.play", name));
        CHECK(eve::dev::mcpProfileAllowsTool("content.scene", name));
    }
    auto* previous = eve::cap::query<eve::ISceneSearch>();
    struct Restore {
        eve::ISceneSearch* previous;
        ~Restore() {
            if (previous) eve::cap::provide<eve::ISceneSearch>(previous);
        }
    } restore{previous};
    if (previous) eve::cap::revoke<eve::ISceneSearch>(previous);
    const auto route = catalog.find("eve_scene_search_prepare");
    REQUIRE(route.has_value());
    Poco::JSON::Object::Ptr args = new Poco::JSON::Object;
    args->set("host", "absent-host");
    Poco::JSON::Parser parser;
    const auto response = parser.parse(route->call(eve::dev::McpServer::instance(), "eve_scene_search_prepare", args))
                              .extract<Poco::JSON::Object::Ptr>();
    CHECK(response->getValue<bool>("isError"));
    const auto payload = parser.parse(response->getArray("content")->getObject(0)->getValue<std::string>("text"))
                             .extract<Poco::JSON::Object::Ptr>();
    CHECK_EQ(payload->getValue<std::string>("error"), std::string("scene-unavailable"));
    args->set("unknown", 1);
    const auto malformed = route->call(eve::dev::McpServer::instance(), "eve_scene_search_prepare", args);
    CHECK(malformed.find("invalid_argument") != std::string::npos);
}

TEST_CASE("devtools.mcp.bindingSearchValidatesJsonLimitBeforeNarrowing") {
    auto route = eve::dev::compiledMcpToolCatalog().find("eve_api_search");
    REQUIRE(route.has_value());
    Poco::JSON::Parser parser;
    auto               search = [&](const std::string& arguments) {
        auto args = parser.parse(arguments).extract<Poco::JSON::Object::Ptr>();
        return parser.parse(route->call(eve::dev::McpServer::instance(), "eve_api_search", args))
            .extract<Poco::JSON::Object::Ptr>();
    };
    CHECK_EQ(search("{}")->getValue<int>("count"), 20);
    for (int limit : {1, 5, 20, 64})
        CHECK_EQ(search("{\"limit\":" + std::to_string(limit) + "}")->getValue<int>("count"), limit);
    for (const char* invalid : {"0", "-1", "65", "9223372036854775808", "1.5", "\"5\"", "null", "true"}) {
        auto result = search(std::string("{\"limit\":") + invalid + "}");
        CHECK(!result->getValue<bool>("ok"));
        CHECK_EQ(result->getValue<std::string>("field"), std::string("limit"));
    }
}

TEST_CASE("devtools.mcp.bindingGetReportsExactAmbiguitySeparatelyFromMisses") {
    auto route = eve::dev::compiledMcpToolCatalog().find("eve_api_get");
    REQUIRE(route.has_value());
    Poco::JSON::Parser      parser;
    Poco::JSON::Object::Ptr args   = new Poco::JSON::Object;
    auto                    lookup = [&](const char* method) {
        args->set("method", std::string(method));
        return parser.parse(route->call(eve::dev::McpServer::instance(), "eve_api_get", args))
            .extract<Poco::JSON::Object::Ptr>();
    };
    CHECK_EQ(lookup("absent_method_0123")->getValue<std::string>("code"), std::string("not_found"));
    auto response = lookup("getWidth");
    CHECK_EQ(response->getValue<std::string>("code"), std::string("ambiguous"));
    CHECK(response->getArray("candidates")->size() <= 5);
    CHECK(response->getValue<int>("total") > 1);
}

TEST_CASE("devtools.mcp.gameAuthoringProfileUsesCompiledRouteMetadata") {
    const auto&        catalog = eve::dev::compiledMcpToolCatalog();
    Poco::JSON::Parser parser;
    const auto tools   = parser.parse("[" + std::string(catalog.schemas()) + "]").extract<Poco::JSON::Array::Ptr>();
    size_t     enabled = 0;
    for (size_t i = 0; i < tools->size(); ++i) {
        const auto name  = tools->getObject(static_cast<unsigned>(i))->getValue<std::string>("name");
        auto       route = catalog.find(name);
        REQUIRE(route.has_value());
        CHECK(eve::dev::mcpProfileAllowsTool("full", name));
        CHECK_EQ(eve::dev::mcpProfileAllowsTool("game-authoring", name), route->gameAuthoring);
        if (route->gameAuthoring) ++enabled;
    }
    CHECK(enabled >= 12);
    CHECK(enabled <= 20);
    CHECK(eve::dev::mcpProfileAllowsTool("game-authoring", "eve_play"));
    CHECK(!eve::dev::mcpProfileAllowsTool("game-authoring", "eve_eval"));
}

TEST_CASE("devtools.mcp.playPublishesOperationRequirementsAndStructuredFailures") {
    auto& catalog = eve::dev::compiledMcpToolCatalog();
    auto  route   = catalog.find("eve_play");
    REQUIRE(route.has_value());
    Poco::JSON::Parser parser;
    auto tools = parser.parse("[" + std::string(catalog.schemas()) + "]").extract<Poco::JSON::Array::Ptr>();
    for (size_t i = 0; i < tools->size(); ++i) {
        auto tool = tools->getObject(static_cast<unsigned>(i));
        if (tool->getValue<std::string>("name") != "eve_play") continue;
        auto request = tool->getObject("inputSchema")->getObject("properties")->getObject("request");
        REQUIRE_EQ(request->getArray("required")->size(), 3U);
        REQUIRE_EQ(request->getArray("oneOf")->size(), 10U);
    }
    auto args = parser.parse(R"({"request":{"schemaId":"evengine.play-request","schemaVersion":1,"op":"act"}})")
                    .extract<Poco::JSON::Object::Ptr>();
    auto envelope =
        parser.parse(route->call(eve::dev::McpServer::instance(), "eve_play", args)).extract<Poco::JSON::Object::Ptr>();
    REQUIRE(envelope->getValue<bool>("isError"));
    auto error = parser.parse(envelope->getArray("content")->getObject(0)->getValue<std::string>("text"))
                     .extract<Poco::JSON::Object::Ptr>();
    CHECK_EQ(error->getValue<std::string>("path"), std::string("request.action"));
}

TEST_CASE("devtools.mcp.explicitBindingSummaryPagesPreserveFullSearchOrder") {
    auto route = eve::dev::compiledMcpToolCatalog().find("eve_api_search");
    REQUIRE(route.has_value());
    Poco::JSON::Parser      parser;
    Poco::JSON::Object::Ptr args   = new Poco::JSON::Object;
    auto                    search = [&] {
        return parser.parse(route->call(eve::dev::McpServer::instance(), "eve_api_search", args))
            .extract<Poco::JSON::Object::Ptr>();
    };
    args->set("limit", 5);
    const auto full = search()->getArray("matches");
    args->set("projection", std::string("summary-v1"));
    args->set("limit", 2);
    const auto first = search();
    REQUIRE(first->getValue<bool>("truncated"));
    REQUIRE_EQ(first->getValue<int>("next"), 2);
    args->set("offset", 2);
    const auto second = search()->getArray("matches");
    for (unsigned i = 0; i < 2; ++i) {
        CHECK_EQ(second->getObject(i)->getValue<std::string>("key"),
                 full->getObject(i + 2)->getObject("contract")->getValue<std::string>("key"));
        CHECK(second->getObject(i)->has("signature"));
        CHECK(!second->getObject(i)->has("contract"));
    }
    args->set("offset", first->getValue<int>("total"));
    const auto end = search();
    CHECK_EQ(end->getArray("matches")->size(), 0U);
    CHECK(!end->getValue<bool>("truncated"));
}
