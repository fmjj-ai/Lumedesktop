#pragma once
#include "apps/settings-shell/island/island_controller.h"
#include "apps/settings-shell/ui/settings_page.h"

namespace lume::remake {
class IslandFeaturesPage final : public SettingsPage {
public:
    using EditNumber = std::function<void(float, int, int, int, SettingsRows::Commit)>;
    IslandFeaturesPage(IslandController& island, EditNumber editNumber)
        : island_(island), editNumber_(std::move(editNumber)) {}
    void Hide();
private:
    void Build() override;
    void BuildTools(const shell::IslandFeatureState&);
    IslandController& island_;
    EditNumber editNumber_;
    void Number(labels::Text label, int value, int low, int high, SettingsRows::Commit commit);
};
}
