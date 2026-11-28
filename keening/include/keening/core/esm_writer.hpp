#pragma once

/** @file
 * @brief Lossless writer for plugin headers, records, and subrecords.
 */

#include "keening/core/types.hpp"
#include <string>
#include <vector>

namespace keening {

/** Lossless TES3 plugin writer. Re-emits the decoded header and records. */
class ESMWriter {
public:
    static bool write_tes3(const std::string& path,
                           const ESMRecord& header,
                           const std::vector<ESMRecord>& records,
                           std::string& error,
                           bool update_record_count = true);

    static bool write(const std::string& path,
                      EsmFormat format,
                      const ESMRecord& header,
                      const std::vector<ESMRecord>& records,
                      std::string& error,
                      bool update_record_count = true);
};

} // namespace keening
