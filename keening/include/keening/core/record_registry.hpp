/**
 * @file keening/include/keening/core/record_registry.hpp
 * @brief record registry.
 */

// keening/include/keening/core/record_registry.hpp
// Generic fourCC → handler registry for ESM record dispatch.
#pragma once

#include "keening/core/types.hpp"

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace keening {

/**
 * Generic record handler registry.
 *
 * ContextT is an opaque context the handlers understand (e.g. WorldData + parser).
 * Handlers return false only on hard failure; unknown types are simply ignored.
 */
template <typename ContextT>
class RecordRegistry {
public:
    using Handler = std::function<bool(const ESMRecord& rec, ContextT& ctx)>;

    void add(std::string type, Handler handler) {
        m_handlers[std::move(type)] = std::move(handler);
    }

    /** True if a handler is registered for this type. */
    bool has(const std::string& type) const {
        return m_handlers.find(type) != m_handlers.end();
    }

    /**
     * Dispatch one record. Returns true if:
     *  - no handler (type ignored), or
     *  - handler succeeded.
     * Returns false only when a registered handler reports failure.
     */
    bool dispatch(const ESMRecord& rec, ContextT& ctx) const {
        auto it = m_handlers.find(rec.type);
        if (it == m_handlers.end()) return true;
        return it->second(rec, ctx);
    }

    /** Single-pass over all records. */
    bool dispatch_all(const std::vector<ESMRecord>& records, ContextT& ctx) const {
        bool ok = true;
        for (const auto& rec : records)
            ok = dispatch(rec, ctx) && ok;
        return ok;
    }

    std::vector<std::string> registered_types() const {
        std::vector<std::string> out;
        out.reserve(m_handlers.size());
        for (const auto& [t, _] : m_handlers) out.push_back(t);
        return out;
    }

    std::size_t size() const { return m_handlers.size(); }

private:
    std::unordered_map<std::string, Handler> m_handlers;
};

} // namespace keening
