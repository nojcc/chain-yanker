// What the port needs from the operating system that neither the C++ library nor libchainyanker has. Each supported
// system has a folder here, and nothing outside those folders may depend on the system.
#pragma once

namespace Platform {

// Name of the operating system this build is for.
const char* Name();

} // namespace Platform
