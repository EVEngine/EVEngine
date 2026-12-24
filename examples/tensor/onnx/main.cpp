#include <charconv>
#include <chrono>
#include <cstdlib>
#include <limits>
#include <string_view>
#include "tensor/OnnxModel.h"
#ifdef EVE_ONNX_ENGINE_PROVIDER
#include "common/CrashHandler.h"
#include "graphics/Graphics.h"
#include "tensor/OnnxCompute.h"
#elif defined(EVE_ONNX_VULKAN_PROBE)
#include "VulkanProbeCompute.h"
#endif

#include <cstring>
#include <fstream>
#include <iostream>
#include <string_view>

namespace {

template <class Integer>
bool parseDecimal(std::string_view text, Integer& value) {
    constexpr std::string_view spaces = " \t\r\n\f\v";
    const auto                 first  = text.find_first_not_of(spaces);
    if (first == std::string_view::npos) return false;
    text = text.substr(first, text.find_last_not_of(spaces) - first + 1);
    if (text.front() == '+') {
        text.remove_prefix(1);
        if (text.empty() || text.front() < '0' || text.front() > '9') return false;
    }
    const auto* end    = text.data() + text.size();
    const auto  parsed = std::from_chars(text.data(), end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end;
}

bool parseTokenIds(std::string_view text, std::vector<std::int64_t>& ids) {
    for (;;) {
        const auto   separator = text.find(',');
        std::int64_t id        = 0;
        if (!parseDecimal(text.substr(0, separator), id)) return false;
        ids.push_back(id);
        if (separator == std::string_view::npos) return true;
        text.remove_prefix(separator + 1);
    }
}

}  // namespace

int main(int argc, char** argv) {
#ifdef EVE_ONNX_ENGINE_PROVIDER
    eve::installCrashHandler();
#endif
    std::cout.setf(std::ios::unitbuf);
    eve::tensor::OnnxLoadOptions loadOptions;
    if (argc > 1 && std::string_view(argv[1]) == "--max-model-mib") {
        const std::string_view value  = argc > 2 ? argv[2] : "";
        size_t                 mib    = 0;
        const auto             end    = value.data() + value.size();
        const auto             parsed = std::from_chars(value.data(), end, mib);
        constexpr size_t       unit   = 1024u * 1024u;
        if (parsed.ec != std::errc{} || parsed.ptr != end || !mib || mib > std::numeric_limits<size_t>::max() / unit) {
            std::cerr << "Expected a positive MiB count for --max-model-mib\n";
            return 2;
        }
        loadOptions.maxModelBytes = mib * unit;
        argv += 2;
        argc -= 2;
    }
    if (argc < 2) {
        std::cerr << "Usage: onnx_probe [--max-model-mib N] MODEL [OUTPUT_NAME RAW_OUTPUT_FILE "
                     "[COMMA_SEPARATED_TOKEN_IDS [STYLE_FILE]]]\n";
        return 2;
    }
    const auto* gpuSetting = std::getenv("EVE_ONNX_GPU");
    const bool  gpu        = gpuSetting && std::string_view(gpuSetting) == "1";
#ifdef EVE_ONNX_ENGINE_PROVIDER
    uint32_t compilerWorkers = 4;
    if (const auto* value = std::getenv("EVE_ONNX_COMPILER_WORKERS");
        argc >= 4 && gpu && value &&
        (!parseDecimal(value, compilerWorkers) || compilerWorkers < 1 || compilerWorkers > 8)) {
        std::cerr << "EVE_ONNX_COMPILER_WORKERS must be an integer in 1..8\n";
        return 2;
    }
#endif
    std::vector<std::int64_t> ids;
    if (argc > 4 && !parseTokenIds(argv[4], ids)) {
        std::cerr << "Token IDs must be a nonempty comma-separated list of signed 64-bit integers\n";
        return 2;
    }

    std::ifstream file(argv[1], std::ios::binary | std::ios::ate);
    const std::streamoff length = file.tellg();
    if (!file || length <= 0) return 2;
    if (static_cast<uintmax_t>(length) > loadOptions.maxModelBytes) {
        std::cerr << "Model exceeds import limit of " << loadOptions.maxModelBytes << " bytes\n";
        return 2;
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(length));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), bytes.size())) return 2;
    const auto importStart = std::chrono::steady_clock::now();
    auto       imported    = eve::tensor::OnnxModel::load(bytes, loadOptions);
    std::cout << "ONNX_IMPORT_TIME ms="
              << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - importStart).count()
              << '\n';
    if (!imported.ok()) {
        std::cerr << imported.error()->message() << '\n';
        return 1;
    }
    std::vector<uint8_t>().swap(bytes);  // The imported model now owns its weights.
    auto       model = std::move(imported.value());
    const auto info  = model->info();
    std::cout << "ONNX_IMPORT nodes=" << info.nodeCount << " packed_bytes=" << info.initializerBytes
              << " unsupported_nodes=" << info.unsupportedNodes.size() << '\n';
    if (argc < 4) {
        for (const auto& node : info.unsupportedNodes) std::cout << node << '\n';
        return 0;
    }
    std::vector<eve::tensor::OnnxNamedTensor> feeds;
    if (argc > 4) {
        eve::tensor::OnnxTensor tokens{eve::tensor::OnnxElement::Int64,
                                       {1, static_cast<int64_t>(ids.size())},
                                       std::vector<uint8_t>(ids.size() * sizeof(std::int64_t))};
        if (!ids.empty()) std::memcpy(tokens.bytes.data(), ids.data(), tokens.bytes.size());
        feeds.push_back({"tokens", std::move(tokens)});
    }
    if (argc > 5) {
        eve::tensor::OnnxTensor style{eve::tensor::OnnxElement::Float32, {1, 256}, std::vector<uint8_t>(1024)};
        std::ifstream           voice(argv[5], std::ios::binary | std::ios::ate);
        if (!voice || voice.tellg() != 1024) {
            std::cerr << "Style file must contain 256 float32 values\n";
            return 2;
        }
        voice.seekg(0);
        if (!voice.read(reinterpret_cast<char*>(style.bytes.data()), 1024)) return 2;
        feeds.push_back({"style", std::move(style)});
        eve::tensor::OnnxTensor speed{eve::tensor::OnnxElement::Float32, {1}, std::vector<uint8_t>(4)};
        const float             rate = 1;
        std::memcpy(speed.bytes.data(), &rate, 4);
        feeds.push_back({"speed", std::move(speed)});
    }
    const std::vector<std::string> outputs{argv[2]};
    size_t                         dispatches = 0;
    eve::tensor::OnnxRunOptions    options;
    options.requireFinite = std::getenv("EVE_ONNX_CHECK_FINITE") != nullptr;
    auto execute          = [&]() -> eve::Result<std::vector<eve::tensor::OnnxNamedTensor>> {
        if (!gpu) return model->run(feeds, outputs, options);
#if defined(EVE_ONNX_VULKAN_PROBE) || defined(EVE_ONNX_ENGINE_PROVIDER)
#ifdef EVE_ONNX_ENGINE_PROVIDER
        auto unavailable = eve::tensor::createOnnxGpuCompute();
        if (unavailable.ok())
            return eve::Result<std::vector<eve::tensor::OnnxNamedTensor>>::failure(eve::Diagnostic::error(
                eve::DiagnosticCode::Failed, "Unexpected device before headless initialization"));
        std::cout << "ONNX_GPU_ABSENT_PASS\n";
        auto* graphics = eve::graphics::Graphics::create();
        graphics->initHeadless(64, 64);
        auto provider = eve::tensor::createOnnxGpuCompute(compilerWorkers);
#else
        auto provider = createVulkanProbeCompute();
#endif
        if (!provider.ok()) return eve::Result<std::vector<eve::tensor::OnnxNamedTensor>>::failure(provider.status());
        auto runOnce = [&](int iteration) {
            const auto runStart = std::chrono::steady_clock::now();
            auto       result   = model->runGpu(feeds, *provider.value(), outputs, options);
            std::cout << "ONNX_ITERATION index=" << iteration << " ms="
                      << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - runStart).count();
            if (result.ok())
                std::cout << " compilations=" << result.value().transfers.shaderCompilations
                          << " compiler_peak_workers=" << result.value().transfers.compilerPeakWorkers
                          << " cache_hits=" << result.value().transfers.shaderCacheHits
                          << " upload_bytes=" << result.value().transfers.uploadedBytes;
            std::cout << '\n';
            return result;
        };
        auto result = runOnce(0);
        if (const auto* repeat = std::getenv("EVE_ONNX_REPEAT"); repeat && std::string(repeat) == "2") {
            if (!result.ok()) return eve::Result<std::vector<eve::tensor::OnnxNamedTensor>>::failure(result.status());
            auto previous = result.value().outputs;
            result        = runOnce(1);
            if (result.ok()) {
                if (previous.size() != result.value().outputs.size())
                    return eve::Result<std::vector<eve::tensor::OnnxNamedTensor>>::failure(
                        eve::Diagnostic::error(eve::DiagnosticCode::Failed, "Repeat output count mismatch"));
                for (size_t i = 0; i < previous.size(); ++i)
                    if (previous[i].tensor.bytes != result.value().outputs[i].tensor.bytes)
                        return eve::Result<std::vector<eve::tensor::OnnxNamedTensor>>::failure(
                            eve::Diagnostic::error(eve::DiagnosticCode::Failed, "Repeat output bytes differ"));
                std::cout << "ONNX_REPEAT_IDENTICAL_PASS\n";
            }
        }
        if (!result.ok()) return eve::Result<std::vector<eve::tensor::OnnxNamedTensor>>::failure(result.status());
        dispatches    = result.value().dispatches;
        const auto& t = result.value().transfers;
        std::cout << "ONNX_TRANSFERS uploads=" << t.uploads << " downloads=" << t.downloads
                  << " submissions=" << t.submissions << " upload_bytes=" << t.uploadedBytes
                  << " download_bytes=" << t.downloadedBytes << " allocations=" << t.bufferAllocations
                  << " reuses=" << t.bufferReuses << " compilations=" << t.shaderCompilations
                  << " cache_hits=" << t.shaderCacheHits << '\n';
        return eve::Result<std::vector<eve::tensor::OnnxNamedTensor>>::success(std::move(result.value().outputs));
#else
        return eve::Result<std::vector<eve::tensor::OnnxNamedTensor>>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Unsupported, "Build EVE_ONNX_VULKAN_PROBE to enable GPU parity"));
#endif
    };
    auto generated = execute();
    if (!generated.ok()) {
        std::cerr << generated.error()->path() << ": " << generated.error()->message() << '\n';
        return 1;
    }
    const auto&   output = generated.value().front().tensor;
    std::ofstream target(argv[3], std::ios::binary);
    if (!target.write(reinterpret_cast<const char*>(output.bytes.data()), output.bytes.size())) return 2;
    std::cout << "ONNX_RUN_PASS backend=" << (gpu ? "vulkan_quantized" : "engine_cpu") << " dispatches=" << dispatches
              << " bytes=" << output.bytes.size() << '\n';
}
