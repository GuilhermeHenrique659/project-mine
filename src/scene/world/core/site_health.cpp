#include "scene/world/core/site_health.hpp"

#include <algorithm>
#include <cmath>

namespace world {

int site_start_health(int max) {
    return std::clamp(static_cast<int>(std::floor(static_cast<float>(max) * SiteStartHealthShare)), 1, max);
}

int site_health_gain(int max, float progress, float effort) {
    if (effort <= 0.0f || progress >= effort) {
        return max - site_start_health(max);
    }
    const float share = std::max(progress, 0.0f) / effort;
    return static_cast<int>(std::floor(static_cast<float>(max - site_start_health(max)) * share));
}

int site_health_for(const Health& health, const ConstructionSite& site) {
    return site_start_health(health.max) + site_health_gain(health.max, site.progress, site.effort);
}

void grow_site_health(core::Registry& registry, core::EntityId id, float from, float to) {
    auto* health = registry.get<Health>(id);
    const auto* site = registry.get<ConstructionSite>(id);
    if (health == nullptr || site == nullptr) {
        return;
    }
    const int gained = site_health_gain(health->max, to, site->effort) -
                       site_health_gain(health->max, from, site->effort);
    health->current = std::min(health->current + gained, health->max);
}

} // namespace world
