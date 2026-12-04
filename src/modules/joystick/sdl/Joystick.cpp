#include "joystick/sdl/Joystick.h"

#include "common/Exception.h"
#include "common/StartupTiming.h"
#include "joystick/sdl/EventSinkOwner.h"

#include <SDL2/SDL.h>

#include <algorithm>
#include <cstring>
#include <sstream>

namespace eve::joystick::sdl {

Joystick::Joystick() {
    StartupStage stage("joystick: SDL subsystem init + device enumeration");
    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) < 0)
        throw eve::Exception("Could not initialize SDL joystick subsystem (%s)", SDL_GetError());

    try {
        for (int i = 0; i < SDL_NumJoysticks(); i++) addJoystick(i);
    } catch (...) {
        joysticks_.clear();
        SDL_QuitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
        throw;
    }

    SDL_JoystickEventState(SDL_ENABLE);
    SDL_GameControllerEventState(SDL_ENABLE);
    bindJoystickEventSinkOwner(*this);
}

Joystick::~Joystick() {
    unbindJoystickEventSinkOwner(*this);
    joysticks_.clear();
    activeSticks_.clear();

    SDL_QuitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
}

Pad* Joystick::getJoystick(int joyindex) {
    if (joyindex < 0 || static_cast<size_t>(joyindex) >= activeSticks_.size()) return nullptr;
    return activeSticks_[static_cast<size_t>(joyindex)];
}

int Joystick::getIndex(const eve::joystick::Pad* pad) {
    for (int i = 0; i < static_cast<int>(activeSticks_.size()); i++) {
        if (activeSticks_[static_cast<size_t>(i)] == pad) return i;
    }
    return -1;
}

int Joystick::getJoystickCount() const {
    return static_cast<int>(activeSticks_.size());
}

Pad* Joystick::getJoystickFromID(int instanceid) {
    for (auto* stick : activeSticks_) {
        if (stick->getInstanceID() == instanceid) return stick;
    }
    return nullptr;
}

Pad* Joystick::addJoystick(int deviceindex) {
    if (deviceindex < 0 || deviceindex >= SDL_NumJoysticks()) return nullptr;

    std::string guidstr = getDeviceGUID(deviceindex);
    Pad* pad = nullptr;
    std::unique_ptr<Pad> candidate;

    for (const auto& stick : joysticks_) {
        if (!stick->isConnected() && stick->getGUID() == guidstr) {
            pad = stick.get();
            break;
        }
    }

    if (!pad) {
        candidate = std::make_unique<Pad>(static_cast<int>(joysticks_.size()));
        pad       = candidate.get();
    }

    removeJoystick(pad);

    if (!pad->open(deviceindex)) return nullptr;

    for (auto* active : activeSticks_) {
        if (pad->getHandle() == active->getHandle()) {
            pad->close();
            return active;
        }
    }

    try {
        activeSticks_.reserve(activeSticks_.size() + 1);
        if (pad->isGamepad()) recentGamepadGUIDs_[pad->getGUID()] = true;
        if (candidate) joysticks_.push_back(std::move(candidate));
        activeSticks_.push_back(pad);
    } catch (...) {
        pad->close();
        throw;
    }
    return pad;
}

void Joystick::removeJoystick(eve::joystick::Pad* pad) {
    if (!pad) return;
    auto it = std::find(activeSticks_.begin(), activeSticks_.end(), pad);
    if (it != activeSticks_.end()) {
        (*it)->close();
        activeSticks_.erase(it);
    }
}

void Joystick::checkGamepads(const std::string& guid) const {
    for (int d_index = 0; d_index < SDL_NumJoysticks(); d_index++) {
        if (!SDL_IsGameController(d_index)) continue;
        if (guid.compare(getDeviceGUID(d_index)) != 0) continue;

        for (auto* stick : activeSticks_) {
            if (guid.compare(stick->getGUID()) != 0) continue;

            SDL_GameController* controller = SDL_GameControllerOpen(d_index);
            if (!controller) continue;

            SDL_Joystick* sdlstick = SDL_GameControllerGetJoystick(controller);
            bool open_gamepad = (sdlstick == static_cast<SDL_Joystick*>(stick->getHandle()));
            SDL_GameControllerClose(controller);

            if (open_gamepad) stick->openGamepad(d_index);
        }
    }
}

std::string Joystick::getDeviceGUID(int deviceindex) const {
    if (deviceindex < 0 || deviceindex >= SDL_NumJoysticks()) return "";

    char guidstr[33] = {'\0'};
    SDL_JoystickGUID guid = SDL_JoystickGetDeviceGUID(deviceindex);
    SDL_JoystickGetGUIDString(guid, guidstr, sizeof(guidstr));
    return guidstr;
}

void Joystick::loadGamepadMappings(const std::string& mappings) {
    std::stringstream ss(mappings);
    std::string mapping;
    bool success = false;

    while (std::getline(ss, mapping)) {
        if (mapping.empty()) continue;
        if (mapping[0] == '#') continue;

        size_t pstartpos = mapping.find("platform:");
        if (pstartpos != std::string::npos) {
            pstartpos += strlen("platform:");
            size_t pendpos = mapping.find_first_of(',', pstartpos);
            std::string platform = mapping.substr(pstartpos, pendpos - pstartpos);
            if (platform.compare(SDL_GetPlatform()) != 0) {
                success = true;
                continue;
            }
            pstartpos -= strlen("platform:");
            mapping.erase(pstartpos, pendpos - pstartpos + 1);
        }

        if (SDL_GameControllerAddMapping(mapping.c_str()) != -1) {
            success = true;
            std::string guid = mapping.substr(0, mapping.find_first_of(','));
            recentGamepadGUIDs_[guid] = true;
            checkGamepads(guid);
        }
    }

    if (!success && !mappings.empty()) throw eve::Exception("Invalid gamepad mappings.");
}

std::string Joystick::getGamepadMappingString(const std::string& guid) const {
    SDL_JoystickGUID sdlguid = SDL_JoystickGetGUIDFromString(guid.c_str());
    const std::unique_ptr<char, decltype(&SDL_free)> ownedMapping(SDL_GameControllerMappingForGUID(sdlguid), SDL_free);
    if (!ownedMapping) return "";

    std::string mapping(ownedMapping.get());

    if (mapping.find_last_of(',') != mapping.length() - 1) mapping += ",";
    mapping += "platform:" + std::string(SDL_GetPlatform());
    return mapping;
}

std::string Joystick::saveGamepadMappings() {
    std::string mappings;
    for (const auto& g : recentGamepadGUIDs_) {
        const auto mapping = getGamepadMappingString(g.first);
        if (!mapping.empty()) mappings += mapping + ",\n";
    }
    return mappings;
}

}  // namespace eve::joystick::sdl
