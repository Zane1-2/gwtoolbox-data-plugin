#pragma once

#include "DumpJob.h"

#include <string>
#include <vector>

namespace gwdd {

// All categories in the order /gwdump all writes them.
const std::vector<std::string>& Categories();
bool IsKnownCategory(const std::string& category);

// Fills the job's document (root object stays open). Returns false with an
// error message when the data is not available right now.
bool Collect(const std::string& category, DumpJob& job, std::string& error);

} // namespace gwdd
