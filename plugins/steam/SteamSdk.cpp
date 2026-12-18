#include "SteamCore.h"

#include <steam/steam_api.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <system_error>
#if defined(_WIN32)
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace eve::steam {
namespace {
// This adapter is the only owner of Valve SDK pointers, borrowed from InitEx to
// Shutdown. No pointer or Steam callback crosses into a VM or a worker thread.
class SdkBackend final : public Backend {
public:
    ~SdkBackend() override { shutdown(); }
    Result<PlatformPluginStartup> start(Configuration config, PlatformPluginLaunch launch) override;
    Signals                       pump() override {
        signals_ = {};
        SteamAPI_RunCallbacks();
        return signals_;
    }
    Result<Value> user() override {
        if (!user_->BLoggedOn())
            return Result<Value>::failure(
                diagnostic(DiagnosticCode::PreconditionViolation, "steam.user_offline", "Steam user is offline"));
        return Result<Value>::success(Value::object({{"steamId", std::to_string(user_->GetSteamID().ConvertToUint64())},
                                                     {"name", std::string(friends_->GetPersonaName())},
                                                     {"appId", static_cast<std::int64_t>(appId_)}}));
    }
    Result<Value> achievement(const std::string& name) override {
        bool   unlocked = false;
        uint32 time     = 0;
        if (!stats_->GetAchievementAndUnlockTime(name.c_str(), &unlocked, &time))
            return Result<Value>::failure(
                diagnostic(DiagnosticCode::NotFound, "steam.achievement_unreadable",
                           "Achievement is undefined or its synchronized cache is unavailable"));
        return Result<Value>::success(
            Value::object({{"id", name}, {"unlocked", unlocked}, {"unlockTime", static_cast<std::int64_t>(time)}}));
    }
    Result<void> validate(const Write& write) override {
        bool  ok       = false;
        bool  unlocked = false;
        int32 integer  = 0;
        float floating = 0;
        switch (write.kind) {
            case Write::Kind::Achievement: ok = stats_->GetAchievement(write.name.c_str(), &unlocked); break;
            case Write::Kind::Integer: ok = stats_->GetStat(write.name.c_str(), &integer); break;
            case Write::Kind::Float: ok = stats_->GetStat(write.name.c_str(), &floating); break;
        }
        if (!ok)
            return Result<void>::failure(
                diagnostic(DiagnosticCode::TypeMismatch, "steam.stat_not_readable",
                           "Unknown stat, incompatible type or synchronized cache unavailable"));
        return Result<void>::success();
    }
    Result<void> apply(const Write& write) override {
        bool ok = false;
        switch (write.kind) {
            case Write::Kind::Achievement: ok = stats_->SetAchievement(write.name.c_str()); break;
            case Write::Kind::Integer: ok = stats_->SetStat(write.name.c_str(), write.integer); break;
            case Write::Kind::Float: ok = stats_->SetStat(write.name.c_str(), write.floating); break;
        }
        if (!ok)
            return Result<void>::failure(diagnostic(DiagnosticCode::Failed, "steam.cache_write_rejected",
                                                    "Steam rejected the local cache mutation"));
        return Result<void>::success();
    }
    Result<void> store() override {
        if (!stats_->StoreStats())
            return Result<void>::failure(
                diagnostic(DiagnosticCode::Failed, "steam.store_rejected", "Steam did not accept StoreStats"));
        return Result<void>::success();
    }
    Result<void> openOverlay(const std::string& page) override {
        if (page != "Friends" && page != "Community" && page != "Players" && page != "Settings" &&
            page != "OfficialGameGroup" && page != "Stats" && page != "Achievements")
            return Result<void>::failure(
                diagnostic(DiagnosticCode::InvalidArgument, "steam.overlay_page_invalid", "Unsupported overlay page"));
        if (!utils_->IsOverlayEnabled())
            return Result<void>::failure(diagnostic(DiagnosticCode::Unsupported, "steam.overlay_unavailable",
                                                    "Steam overlay is disabled or unavailable"));
        friends_->ActivateGameOverlay(page.c_str());
        return Result<void>::success();
    }
    void shutdown() noexcept override {
        stored_.Unregister();
        overlay_.Unregister();
        disconnected_.Unregister();
        if (initialized_) SteamAPI_Shutdown();
        initialized_ = false;
        user_        = nullptr;
        friends_     = nullptr;
        stats_       = nullptr;
        utils_       = nullptr;
    }

private:
    void onStored(UserStatsStored_t* event) {
        if (CGameID(event->m_nGameID).AppID() != appId_) return;
        signals_.stored = event->m_eResult == k_EResultOK
                              ? Signals::Stored::Success
                              : (event->m_eResult == k_EResultInvalidParam ? Signals::Stored::InvalidParameter
                                                                           : Signals::Stored::Failed);
    }
    void onOverlay(GameOverlayActivated_t* event) {
        if (signals_.overlay) ++signals_.overlayCoalesced;
        signals_.overlay = event->m_bActive != 0;
    }
    void onDisconnected(SteamServersDisconnected_t*) { signals_.disconnected = true; }
    CCallbackManual<SdkBackend, UserStatsStored_t>          stored_;
    CCallbackManual<SdkBackend, GameOverlayActivated_t>     overlay_;
    CCallbackManual<SdkBackend, SteamServersDisconnected_t> disconnected_;
    Signals                                                 signals_;
    std::uint32_t                                           appId_       = 0;
    bool                                                    initialized_ = false;
    ISteamUser*                                             user_        = nullptr;
    ISteamFriends*                                          friends_     = nullptr;
    ISteamUserStats*                                        stats_       = nullptr;
    ISteamUtils*                                            utils_       = nullptr;
};
// Development-only AppID hint: never touch the game's installed directory.
// The composition root calls start on the main thread before graphics/workers.
class DevelopmentDirectory {
public:
    explicit DevelopmentDirectory(std::uint32_t appId) : previous_(std::filesystem::current_path()) {
#if defined(_WIN32)
        const auto process = GetCurrentProcessId();
#else
        const auto process = getpid();
#endif
        static unsigned serial = 0;
        for (unsigned attempts = 0; attempts < 128; ++attempts) {
            const auto path = std::filesystem::temp_directory_path() /
                              ("eve-steam-" + std::to_string(process) + "-" + std::to_string(++serial));
            if (std::filesystem::create_directory(path)) {
                directory_ = path;
                break;
            }
        }
        if (directory_.empty()) throw std::runtime_error("Cannot create isolated Steam development directory");
        try {
            std::ofstream file(directory_ / "steam_appid.txt", std::ios::binary);
            file << appId << '\n';
            file.close();
            if (!file) throw std::runtime_error("Cannot write development AppID hint");
            std::filesystem::current_path(directory_);
        } catch (...) {
            std::error_code cleanup;
            std::filesystem::remove_all(directory_, cleanup);
            throw;
        }
    }
    ~DevelopmentDirectory() {
        std::error_code error;
        std::filesystem::current_path(previous_, error);
        if (error) std::fprintf(stderr, "Steam development cwd restore failed: %s\n", error.message().c_str());
        std::filesystem::remove_all(directory_, error);
    }
    void restore() { std::filesystem::current_path(previous_); }

private:
    std::filesystem::path previous_, directory_;
};
Result<PlatformPluginStartup> SdkBackend::start(Configuration config, PlatformPluginLaunch launch) {
    using R = Result<PlatformPluginStartup>;
    if (launch == PlatformPluginLaunch::Acceptance)
        return R::success(
            PlatformPluginStartup::Unavailable,
            Status(StatusCode::NoOp, {Diagnostic::warning(DiagnosticCode::Unsupported,
                                                          "Offline package acceptance never initializes Steam", {},
                                                          {{"reason", "steam.acceptance_offline"}}, "steam")}));
    appId_ = config.appId;
    if (config.restart && SteamAPI_RestartAppIfNecessary(appId_))
        return R::success(PlatformPluginStartup::RestartRequested);
    SteamErrMsg         error{};
    ESteamAPIInitResult initialized = k_ESteamAPIInitResult_FailedGeneric;
    try {
        if (config.development) {
            DevelopmentDirectory directory(appId_);
            initialized = SteamAPI_InitEx(&error);
            directory.restore();
        } else {
            if (std::filesystem::exists("steam_appid.txt"))
                return R::failure(diagnostic(DiagnosticCode::Conflict, "steam.development_hint_in_release",
                                             "Release launch directory must not contain steam_appid.txt"));
            initialized = SteamAPI_InitEx(&error);
        }
    } catch (const std::exception& failure) {
        SteamAPI_Shutdown();
        return R::failure(diagnostic(DiagnosticCode::Failed, "steam.development_launch_failed", failure.what()));
    }
    if (initialized != k_ESteamAPIInitResult_OK) {
        const std::string reason =
            initialized == k_ESteamAPIInitResult_NoSteamClient
                ? "steam.client_unavailable"
                : (initialized == k_ESteamAPIInitResult_VersionMismatch ? "steam.client_version_mismatch"
                                                                        : "steam.initialization_failed");
        return R::success(PlatformPluginStartup::Unavailable,
                          Status(StatusCode::NoOp, {Diagnostic::warning(DiagnosticCode::PreconditionViolation, error,
                                                                        {}, {{"reason", reason}}, "steam")}));
    }
    initialized_ = true;
    user_        = SteamUser();
    friends_     = SteamFriends();
    stats_       = SteamUserStats();
    utils_       = SteamUtils();
    if (!user_ || !friends_ || !stats_ || !utils_ || utils_->GetAppID() != appId_) {
        shutdown();
        return R::failure(diagnostic(DiagnosticCode::Conflict, "steam.app_context_invalid",
                                     "Steam initialized with a missing interface or unexpected AppID"));
    }
    stored_.Register(this, &SdkBackend::onStored);
    overlay_.Register(this, &SdkBackend::onOverlay);
    disconnected_.Register(this, &SdkBackend::onDisconnected);
    return R::success(PlatformPluginStartup::Ready);
}
}  // namespace
std::unique_ptr<Backend> makeSdkBackend() { return std::make_unique<SdkBackend>(); }
}  // namespace eve::steam
