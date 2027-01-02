#include "animation/SpineSkeletonData.h"

#include "common/Exception.h"
#include "common/Json.h"
#include "common/Module.h"
#include "filesystem/FileData.h"
#include "filesystem/Filesystem.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

namespace eve::animation {
namespace {

// Keep the legacy loader's name-sorted indices for object-form skins and animations.
std::vector<std::string> sortedKeys(json::Value object) {
    auto names = object.keys();
    std::sort(names.begin(), names.end());
    return names;
}

bool keyStepped(json::Value obj) {
    if (!obj.has("curve")) return false;
    const std::string curve = obj.getString("curve");
    if (curve == "stepped") return true;
    if (curve == "linear") return false;
    throw Exception("SpineSkeletonData: unsupported Bezier curve in timeline key at time %g", obj.getFloat("time"));
}

}  // namespace


void SpineSkeletonData::checkBone(int index) const {
    if (index < 0 || index >= getBoneCount())
        throw Exception("SpineSkeletonData: bone index %d out of range", index);
}
void SpineSkeletonData::checkSlot(int index) const {
    if (index < 0 || index >= getSlotCount())
        throw Exception("SpineSkeletonData: slot index %d out of range", index);
}
void SpineSkeletonData::checkSkin(int index) const {
    if (index < 0 || index >= getSkinCount())
        throw Exception("SpineSkeletonData: skin index %d out of range", index);
}
void SpineSkeletonData::checkAnim(int index) const {
    if (index < 0 || index >= getAnimationCount())
        throw Exception("SpineSkeletonData: animation index %d out of range", index);
}

void SpineSkeletonData::clear() {
    spineVersion_.clear();
    bones_.clear();
    slots_.clear();
    skins_.clear();
    anims_.clear();
    boneByName_.clear();
    slotByName_.clear();
    skinByName_.clear();
    animByName_.clear();
    defaultSkin_ = -1;
}

int SpineSkeletonData::findBone(const std::string &name) const {
    auto it = boneByName_.find(name);
    return it == boneByName_.end() ? -1 : it->second;
}
int SpineSkeletonData::findSlot(const std::string &name) const {
    auto it = slotByName_.find(name);
    return it == slotByName_.end() ? -1 : it->second;
}
int SpineSkeletonData::findSkin(const std::string &name) const {
    auto it = skinByName_.find(name);
    return it == skinByName_.end() ? -1 : it->second;
}
int SpineSkeletonData::findAnimation(const std::string &name) const {
    auto it = animByName_.find(name);
    return it == animByName_.end() ? -1 : it->second;
}

std::string SpineSkeletonData::getBoneName(int index) const {
    checkBone(index);
    return bones_[static_cast<size_t>(index)].name;
}
int SpineSkeletonData::getBoneParent(int index) const {
    checkBone(index);
    return bones_[static_cast<size_t>(index)].parent;
}
float SpineSkeletonData::getBoneX(int index) const {
    checkBone(index);
    return bones_[static_cast<size_t>(index)].x;
}
float SpineSkeletonData::getBoneY(int index) const {
    checkBone(index);
    return bones_[static_cast<size_t>(index)].y;
}
float SpineSkeletonData::getBoneRotation(int index) const {
    checkBone(index);
    return bones_[static_cast<size_t>(index)].rotation;
}
float SpineSkeletonData::getBoneScaleX(int index) const {
    checkBone(index);
    return bones_[static_cast<size_t>(index)].scaleX;
}
float SpineSkeletonData::getBoneScaleY(int index) const {
    checkBone(index);
    return bones_[static_cast<size_t>(index)].scaleY;
}

std::string SpineSkeletonData::getSlotName(int index) const {
    checkSlot(index);
    return slots_[static_cast<size_t>(index)].name;
}
int SpineSkeletonData::getSlotBone(int index) const {
    checkSlot(index);
    return slots_[static_cast<size_t>(index)].bone;
}
std::string SpineSkeletonData::getSlotAttachment(int index) const {
    checkSlot(index);
    return slots_[static_cast<size_t>(index)].attachment;
}

std::string SpineSkeletonData::getSkinName(int index) const {
    checkSkin(index);
    return skins_[static_cast<size_t>(index)].name;
}
std::string SpineSkeletonData::getAnimationName(int index) const {
    checkAnim(index);
    return anims_[static_cast<size_t>(index)].name;
}
float SpineSkeletonData::getAnimationDuration(int index) const {
    checkAnim(index);
    return anims_[static_cast<size_t>(index)].duration;
}

const SpineSkeletonData::RegionAttachment *SpineSkeletonData::findAttachment(
    int skinIndex, int slotIndex, const std::string &name) const {
    if (skinIndex < 0 || skinIndex >= getSkinCount()) return nullptr;
    if (name.empty()) return nullptr;
    const SkinData &sk = skins_[static_cast<size_t>(skinIndex)];
    auto sit           = sk.attachments.find(slotIndex);
    if (sit == sk.attachments.end()) return nullptr;
    auto ait = sit->second.find(name);
    if (ait == sit->second.end()) return nullptr;
    return &ait->second;
}

bool SpineSkeletonData::loadFromFile(const std::string &path, std::string *error) {
    if (path.empty()) {
        if (error) *error = "empty path";
        return false;
    }
    auto *fs = eve::ModuleManager::getInstance<eve::filesystem::Filesystem>("Filesystem");
    if (!fs) fs = eve::filesystem::Filesystem::create();
    std::unique_ptr<eve::filesystem::FileData> data;
    try {
        data.reset(fs->read(path));
    } catch (...) {
        if (error) *error = "read failed: " + path;
        return false;
    }
    if (!data || data->getSize() == 0) {
        if (error) *error = "empty file: " + path;
        return false;
    }
    std::string text(static_cast<const char *>(data->getData()),
                     static_cast<size_t>(data->getSize()));
    return loadFromJson(text, error);
}

bool SpineSkeletonData::loadFromJson(const std::string &json, std::string *error) {
    clear();
    if (error) error->clear();
    std::string err;
    const auto  document = eve::json::Document::parse(json, &err);
    const auto  root     = document.root();
    if (!root.isObject()) {
        if (error) *error = err.empty() ? "invalid json" : err;
        return false;
    }

    try {
        auto rejectUnsupported = [](const std::string &context) {
            const std::string message = "SpineSkeletonData: unsupported " + context +
                "; region attachments and basic bone/attachment timelines only; "
                "use the official spine-cpp runtime for full support";
            // Script loaders and module factories do not expose the error out parameter.
            throw Exception("%s", message.c_str());
        };
        for (const char *feature : {"ik", "transform", "path", "physics"}) {
            if (root.get(feature).isArray() && root.get(feature).size() > 0)
                rejectUnsupported(std::string("constraint '") + feature + "'");
        }
        if (root.has("skeleton")) {
            auto skel = root.get("skeleton");
            if (skel.isObject()) spineVersion_ = skel.getString("spine");
        }

        // Bones
        if (root.has("bones")) {
            auto arr = root.get("bones");
            if (arr.isArray()) {
                for (size_t i = 0; i < arr.size(); ++i) {
                    auto obj = arr.at(i);
                    if (!obj.isObject()) continue;
                    BoneData b;
                    b.name = obj.getString("name");
                    if (b.name.empty()) continue;
                    if (obj.getFloat("shearX") != 0.f || obj.getFloat("shearY") != 0.f)
                        rejectUnsupported("shear in bone '" + b.name + "'");
                    for (const char *mode : {"transform", "inherit"})
                        if (obj.has(mode) && obj.getString(mode) != "normal")
                            rejectUnsupported(std::string(mode) + " mode in bone '" + b.name + "'");
                    if (obj.has("parent")) {
                        std::string parent = obj.getString("parent");
                        b.parent           = findBone(parent);
                        if (b.parent < 0) {
                            if (error) *error = "unknown bone parent: " + parent;
                            clear();
                            return false;
                        }
                    }
                    b.x                 = obj.getFloat("x");
                    b.y                 = obj.getFloat("y");
                    b.rotation          = obj.getFloat("rotation");
                    b.scaleX            = obj.has("scaleX") ? obj.getFloat("scaleX", 1.f) : 1.f;
                    b.scaleY            = obj.has("scaleY") ? obj.getFloat("scaleY", 1.f) : 1.f;
                    boneByName_[b.name] = static_cast<int>(bones_.size());
                    bones_.push_back(std::move(b));
                }
            }
        }
        if (bones_.empty()) {
            BoneData rootBone;
            rootBone.name = "root";
            boneByName_["root"] = 0;
            bones_.push_back(rootBone);
        }

        // Slots
        if (root.has("slots")) {
            auto arr = root.get("slots");
            if (arr.isArray()) {
                for (size_t i = 0; i < arr.size(); ++i) {
                    auto obj = arr.at(i);
                    if (!obj.isObject()) continue;
                    SlotData s;
                    s.name               = obj.getString("name");
                    std::string boneName = obj.getString("bone");
                    s.bone               = findBone(boneName);
                    if (s.bone < 0)
                        throw Exception("SpineSkeletonData: unknown bone '%s' in slot '%s'",
                                        boneName.c_str(), s.name.c_str());
                    if (obj.has("color") && obj.getString("color") != "ffffffff")
                        rejectUnsupported("color in slot '" + s.name + "'");
                    if (obj.has("dark")) rejectUnsupported("dark color in slot '" + s.name + "'");
                    if (obj.has("blend") && obj.getString("blend") != "normal")
                        rejectUnsupported("blend mode in slot '" + s.name + "'");
                    if (obj.has("attachment")) s.attachment = obj.getString("attachment");
                    slotByName_[s.name] = static_cast<int>(slots_.size());
                    slots_.push_back(std::move(s));
                }
            }
        }

        auto parseRegion = [&](const std::string& attName, json::Value att) -> RegionAttachment {
            RegionAttachment r;
            r.name     = attName;
            r.path     = att.has("path") ? att.getString("path") : attName;
            r.x        = att.getFloat("x");
            r.y        = att.getFloat("y");
            r.rotation = att.getFloat("rotation");
            r.width    = att.getFloat("width");
            r.height   = att.getFloat("height");
            r.scaleX   = att.has("scaleX") ? att.getFloat("scaleX", 1.f) : 1.f;
            r.scaleY   = att.has("scaleY") ? att.getFloat("scaleY", 1.f) : 1.f;
            return r;
        };

        auto addSkinAttachments = [&](SkinData& skin, json::Value attachmentsRoot) {
            if (!attachmentsRoot.isObject()) return;
            // Format A (3.8+): attachments: { slot: { att: {...} } }
            // Format B (older skins object): same without wrapper
            for (const auto& slotName : sortedKeys(attachmentsRoot)) {
                int slotIndex = findSlot(slotName);
                if (slotIndex < 0)
                    throw Exception("SpineSkeletonData: unknown slot '%s' in skin '%s'",
                                    slotName.c_str(), skin.name.c_str());
                auto slotObj = attachmentsRoot.get(slotName.c_str());
                if (!slotObj.isObject()) continue;
                for (const auto& attName : sortedKeys(slotObj)) {
                    auto attObj = slotObj.get(attName.c_str());
                    if (!attObj.isObject()) continue;
                    // Never report success after discarding an attachment.
                    std::string type = attObj.has("type") ? attObj.getString("type") : "region";
                    if (!type.empty() && type != "region")
                        rejectUnsupported("attachment type '" + type + "' in skin '" + skin.name +
                                          "', slot '" + slotName + "', attachment '" + attName + "'");
                    if (attObj.has("color") && attObj.getString("color") != "ffffffff")
                        rejectUnsupported("color in attachment '" + attName + "' of slot '" + slotName + "'");
                    if (attObj.has("sequence")) rejectUnsupported("sequence in attachment '" + attName + "'");
                    skin.attachments[slotIndex][attName] = parseRegion(attName, attObj);
                }
            }
        };

        // Skins — array form (3.8+) or object form
        if (root.has("skins")) {
            if (root.get("skins").isArray()) {
                auto arr = root.get("skins");
                for (size_t i = 0; i < arr.size(); ++i) {
                    auto obj = arr.at(i);
                    if (!obj.isObject()) continue;
                    SkinData skin;
                    skin.name = obj.getString("name");
                    if (skin.name.empty()) skin.name = "default";
                    if (obj.has("attachments")) addSkinAttachments(skin, obj.get("attachments"));
                    skinByName_[skin.name] = static_cast<int>(skins_.size());
                    skins_.push_back(std::move(skin));
                }
            } else {
                auto obj = root.get("skins");
                if (obj.isObject()) {
                    for (const auto& skinName : sortedKeys(obj)) {
                        SkinData skin;
                        skin.name = skinName;
                        addSkinAttachments(skin, obj.get(skinName.c_str()));
                        skinByName_[skin.name] = static_cast<int>(skins_.size());
                        skins_.push_back(std::move(skin));
                    }
                }
            }
        }
        if (skins_.empty()) {
            SkinData skin;
            skin.name = "default";
            skinByName_["default"] = 0;
            skins_.push_back(skin);
        }
        defaultSkin_ = findSkin("default");
        if (defaultSkin_ < 0) defaultSkin_ = 0;

        // Animations
        if (root.has("animations")) {
            auto animsObj = root.get("animations");
            if (animsObj.isObject()) {
                for (const auto& animName : sortedKeys(animsObj)) {
                    auto animObj = animsObj.get(animName.c_str());
                    if (!animObj.isObject()) continue;
                    for (const char *feature : {"ik", "transform", "paths", "physics", "deform", "ffd",
                                                "drawOrder", "draworder", "events", "attachments"}) {
                        if (!animObj.has(feature)) continue;
                        const bool nonempty = animObj.get(feature).size() > 0;
                        if (nonempty)
                            rejectUnsupported("timeline '" + std::string(feature) + "' in animation '" +
                                              animName + "'");
                    }
                    AnimationData anim;
                    anim.name = animName;
                    float maxT = 0.f;

                    if (animObj.has("bones")) {
                        auto bonesObj = animObj.get("bones");
                        if (bonesObj.isObject()) {
                            for (const auto& boneName : sortedKeys(bonesObj)) {
                                int bi = findBone(boneName);
                                if (bi < 0)
                                    throw Exception("SpineSkeletonData: unknown bone '%s' in animation '%s'",
                                                    boneName.c_str(), animName.c_str());
                                auto btObj = bonesObj.get(boneName.c_str());
                                if (!btObj.isObject()) continue;
                                for (const auto& timeline : sortedKeys(btObj))
                                    if (timeline != "rotate" && timeline != "translate" && timeline != "scale")
                                        rejectUnsupported("bone timeline '" + timeline + "' for bone '" +
                                                          boneName + "' in animation '" + animName + "'");
                                BoneTimeline bt;
                                bt.boneIndex = bi;

                                if (btObj.has("rotate")) {
                                    auto arr = btObj.get("rotate");
                                    if (arr.isArray()) {
                                        for (size_t i = 0; i < arr.size(); ++i) {
                                            auto k = arr.at(i);
                                            if (!k.isObject()) continue;
                                            FloatKey fk;
                                            fk.time    = k.getFloat("time");
                                            fk.value   = k.getFloat("value", k.getFloat("angle"));
                                            fk.stepped = keyStepped(k);
                                            maxT       = std::max(maxT, fk.time);
                                            bt.rotate.push_back(fk);
                                        }
                                    }
                                }
                                if (btObj.has("translate")) {
                                    auto arr = btObj.get("translate");
                                    if (arr.isArray()) {
                                        for (size_t i = 0; i < arr.size(); ++i) {
                                            auto k = arr.at(i);
                                            if (!k.isObject()) continue;
                                            TranslateKey tk;
                                            tk.time    = k.getFloat("time");
                                            tk.x       = k.getFloat("x");
                                            tk.y       = k.getFloat("y");
                                            tk.stepped = keyStepped(k);
                                            maxT       = std::max(maxT, tk.time);
                                            bt.translate.push_back(tk);
                                        }
                                    }
                                }
                                if (btObj.has("scale")) {
                                    auto arr = btObj.get("scale");
                                    if (arr.isArray()) {
                                        for (size_t i = 0; i < arr.size(); ++i) {
                                            auto k = arr.at(i);
                                            if (!k.isObject()) continue;
                                            ScaleKey sk;
                                            sk.time    = k.getFloat("time");
                                            sk.x       = k.has("x") ? k.getFloat("x", 1.f) : 1.f;
                                            sk.y       = k.has("y") ? k.getFloat("y", 1.f) : 1.f;
                                            sk.stepped = keyStepped(k);
                                            maxT       = std::max(maxT, sk.time);
                                            bt.scale.push_back(sk);
                                        }
                                    }
                                }
                                anim.bones.push_back(std::move(bt));
                            }
                        }
                    }

                    if (animObj.has("slots")) {
                        auto slotsObj = animObj.get("slots");
                        if (slotsObj.isObject()) {
                            for (const auto& slotName : sortedKeys(slotsObj)) {
                                int si = findSlot(slotName);
                                if (si < 0)
                                    throw Exception("SpineSkeletonData: unknown slot '%s' in animation '%s'",
                                                    slotName.c_str(), animName.c_str());
                                auto stObj = slotsObj.get(slotName.c_str());
                                if (!stObj.isObject()) continue;
                                for (const auto& timeline : sortedKeys(stObj))
                                    if (timeline != "attachment")
                                        rejectUnsupported("slot timeline '" + timeline + "' for slot '" +
                                                          slotName + "' in animation '" + animName + "'");
                                SlotTimeline st;
                                st.slotIndex = si;
                                if (stObj.has("attachment")) {
                                    auto arr = stObj.get("attachment");
                                    if (arr.isArray()) {
                                        for (size_t i = 0; i < arr.size(); ++i) {
                                            auto k = arr.at(i);
                                            if (!k.isObject()) continue;
                                            AttachmentKey ak;
                                            ak.time = k.getFloat("time");
                                            ak.name = k.has("name") ? k.getString("name") : "";
                                            maxT    = std::max(maxT, ak.time);
                                            st.attachment.push_back(ak);
                                        }
                                    }
                                }
                                anim.slots.push_back(std::move(st));
                            }
                        }
                    }

                    anim.duration               = maxT;
                    animByName_[anim.name]      = static_cast<int>(anims_.size());
                    anims_.push_back(std::move(anim));
                }
            }
        }
    } catch (const std::exception &ex) {
        std::fprintf(stderr, "%s\n", ex.what());
        if (error) *error = ex.what();
        clear();
        return false;
    }

    return true;
}

}  // namespace eve::animation

