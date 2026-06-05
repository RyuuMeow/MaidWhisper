#pragma once

#ifndef MAIDWHISPER_VERSION
#error "MAIDWHISPER_VERSION must be provided by CMake."
#endif

namespace MaidWhisper::BuildConfig
{
inline constexpr char VERSION[] = MAIDWHISPER_VERSION;

#ifdef MAIDWHISPER_SHIPPING
inline constexpr bool IS_SHIPPING = true;
#else
inline constexpr bool IS_SHIPPING = false;
#endif
}
