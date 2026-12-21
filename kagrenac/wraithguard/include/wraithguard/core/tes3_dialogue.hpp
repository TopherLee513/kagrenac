#pragma once

#include <keening/tes3/records.hpp>
#include <keening/tes3/world_data.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace wraithguard::tes3 {

/** Borrowed dialogue response view; source order is retained from Keening. */
struct DialogueTopicView {
    const keening::tes3::DialogueRecord* topic = nullptr;
    std::vector<const keening::tes3::DialogueInfoRecord*> responses;
};

/**
 * Index parsed TES3 DIAL/INFO data for engine-neutral dialogue consumers.
 * Returned records borrow from the indexed WorldData and remain valid until
 * that world's dialogue vectors are modified or the catalog is rebuilt.
 */
class DialogueCatalog {
public:
    void rebuild(const keening::tes3::WorldData& world);

    const keening::tes3::DialogueRecord* find_topic(std::string_view id) const;
    DialogueTopicView topic(std::string_view id) const;
    const std::vector<const keening::tes3::DialogueInfoRecord*>&
    responses(std::string_view id) const;

private:
    std::unordered_map<std::string, const keening::tes3::DialogueRecord*> m_topics;
    std::unordered_map<std::string,
        std::vector<const keening::tes3::DialogueInfoRecord*>> m_responses;
};

} // namespace wraithguard::tes3
