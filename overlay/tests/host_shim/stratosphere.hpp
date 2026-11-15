/*
 * Minimal stand-in for <stratosphere.hpp>, used only by the host-side test
 * `tests/ldn_layout_test.cpp`.
 *
 * That test compiles the sysmodule's real ldn_types.hpp on the build machine so
 * its static_asserts (which pin every constant in ldn_layout.h against the real
 * nn::ldn struct layout) run without devkitPro. ldn_types.hpp only needs these
 * two marker bases plus the standard headers, so this shim deliberately stays
 * tiny: anything else must not be added here, or the test would stop proving
 * that ldn_types.hpp is self-contained.
 */
#pragma once

namespace ams::sf {

    struct LargeData {};

    struct PrefersPointerTransferMode {};

}
