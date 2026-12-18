#pragma once

// Maintainer-assigned labels. Leave both unset until a release is assigned.
// FW_VERSION remains the independently generated Git identifier.
#define PHOSPHOR_RELEASE "UNSET"
#define PHOSPHOR_BUILD_INDEX "UNSET"
#ifdef PHOSPHOR_REQUIRE_PROTECTED_NVS
#define PHOSPHOR_CONFIG "PROTECTED"
#else
#define PHOSPHOR_CONFIG "DEVELOPMENT"
#endif
#define PHOSPHOR_LABEL "REL " PHOSPHOR_RELEASE "  BUILD " PHOSPHOR_BUILD_INDEX
static_assert(sizeof(PHOSPHOR_LABEL) <= 34, "Release labels must fit About");
