#include "i18n/editing/LocalizationDocument.h"

#include "dialogue/DialogueVoice.h"

#include <utility>

namespace eve::localization_editing {
namespace {

Result<void> auditionError(EditorStatus status, const char* rule, std::string message) {
    return eve::editing::failed<void>(status, RuleId(rule), std::move(message));
}

}  // namespace

Result<void> LocalizationVoiceAudition::play(const LocalizationDocument& document,
                                                    const std::string& key,
                                                    const std::string& locale,
                                                    dialogue::DialogueVoice* voice,
                                                    const SourceResolver& sources) const {
    if (!voice || !sources || key.empty() || locale.empty())
        return auditionError(EditorStatus::Rejected, "editor.localization.invalid-audition-input",
                             "Voice audition requires key, locale, voice service and source resolver");
    const std::string selectedKey    = key;
    const std::string selectedLocale = locale;
    const auto        findAsset      = [&](const LocalizationRow& row) -> const std::string* {
        const auto variant = row.variants.find(selectedLocale);
        return variant == row.variants.end() || variant->second.voiceAsset.empty() ? nullptr
                                                                                               : &variant->second.voiceAsset;
    };
    const auto row = document.rows_.find(selectedKey);
    if (row == document.rows_.end())
        return auditionError(EditorStatus::NotFound, "editor.localization.key-not-found",
                             "Localization key was not found: " + selectedKey);
    const auto* selectedAsset = findAsset(row->second);
    if (!selectedAsset)
        return auditionError(EditorStatus::NotFound, "editor.localization.voice-not-found",
                             "Localized voice asset is missing: " + selectedKey + " / " + selectedLocale);
    const auto  revision     = document.revision();
    const auto  asset        = *selectedAsset;
    auto*       source       = sources(asset);
    const auto  currentRow   = document.rows_.find(selectedKey);
    const auto* currentAsset = currentRow == document.rows_.end() ? nullptr : findAsset(currentRow->second);
    if (document.revision() != revision || !currentAsset || *currentAsset != asset)
        return auditionError(EditorStatus::Conflict, "editor.localization.audition-document-changed",
                             "Localization document changed while resolving the voice asset");
    if (!source)
        return auditionError(EditorStatus::NotFound, "editor.localization.voice-asset-unresolved",
                             "Voice asset could not be resolved: " + asset);
    if (!voice->bindSource(selectedKey, selectedLocale, source) || !voice->play(selectedKey, selectedLocale))
        return auditionError(EditorStatus::Failed, "editor.localization.voice-playback-failed",
                             "Voice source could not be registered or played");
    return eve::editing::applied<void>();
}

}  // namespace eve::localization_editing
